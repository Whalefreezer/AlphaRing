#include "Games.h"

#include <offset_mcc.h>

#include "common.h"
#include "filesystem/Filesystem.h"
#include "hook/Hook.h"
#include "mcc/Startup.h"
#include "mcc/CGameEngine.h"
#include "mcc/CGameGlobal.h"
#include "mcc/CGameManager.h"
#include "mcc/mcc.h"

#include <atomic>
#include <cstring>
#include <fstream>
#include <iterator>
#include <mutex>

namespace MCC::Games {
    void WatchFolder(); // Catalog.cpp

    // What MCC starts a game with: the game's number first, the match (CGameGlobal::GameData) at kData.
    static constexpr size_t kBlock = 0x2BF58, kKind = 0x14, kData = 0x18, kOthers = 0x100, kMachines = 0x308;
    static constexpr int kCustomGame = 2;

    static void* (*s_empty)(void* block);
    static char (*s_fill)(void* block, char); // who is playing, from MCC's session
    static char (*s_launch)(void* game_global, void* block);
    static bool (*s_loading)(void* games);
    static void** s_games = nullptr;
    static __int64 (*s_tick)(void*, void*, void*, void*);
    static bool s_available = false;

    static std::mutex s_mutex;
    static Game s_game;
    static std::string s_problem;
    static std::atomic<Stage> s_stage{Stage::Idle};
    static std::atomic<ULONGLONG> s_since{0};

    static void Enter(Stage stage) {
        s_since = GetTickCount64();
        s_stage = stage;
    }

    static void Fail(std::string why) {
        LOG_WARNING("[Games] not started: {}", why);
        std::lock_guard lock(s_mutex);
        s_problem = std::move(why);
        Enter(Stage::Failed);
    }

    bool Available() { return s_available; }
    Stage Now() { return s_stage; }

    std::string Problem() {
        std::lock_guard lock(s_mutex);
        return s_problem;
    }

    Game Current() {
        std::lock_guard lock(s_mutex);
        return s_game;
    }

    static bool InGame() { return MCC::IsInGame() || GameEngine() != nullptr; }

    void Start(const Game& game) {
        if (!s_available) return;
        std::lock_guard lock(s_mutex);
        LOG_INFO("[Games] {} ({})", game.name, game.file);
        s_game = game;
        s_problem.clear();
        ForgetResults();
        Enter(InGame() ? Stage::Leaving : Stage::Waiting);
    }

    void Cancel() {
        for (auto stage : {Stage::Leaving, Stage::Waiting, Stage::Failed})
            if (s_stage.compare_exchange_strong(stage, Stage::Idle)) return;
    }

    // A game's own reader of map and mode files, the same class in every one: it unpacks a file, and what comes of that
    // writes itself into the match data. MCC keeps such objects for as long as it runs; so do these stay.
    template <class R, class... A> static R Call(void* self, int slot, A... a) {
        return (*(R(***)(void*, A...))self)[slot](self, a...);
    }
    enum { kReadMap = 1, kReadMode = 4 };
    enum { kWrite = 7, kMapId = 13 };

    static void* Unpack(void* access, int reader, const std::wstring& path) {
        std::ifstream f(path.c_str(), std::ios::binary);
        std::vector<char> bytes{std::istreambuf_iterator<char>(f), {}};
        return bytes.empty() ? nullptr : Call<void*>(access, reader, (const void*)bytes.data(), (int)bytes.size());
    }

    static void SetMap(char* data, const int id[4]) {
        *(int*)(data + 0x10) = id[0];
        memcpy(data + 0x14, id, 16);
    }

    // Puts the map and mode into the match data; what went wrong, or null.
    static const char* Fill(const Game& game, HMODULE module, char* data) {
        auto create = (__int64 (*)(void**))GetProcAddress(module, "CreateDataAccess");
        void* access = nullptr;
        if (create) create(&access);
        if (!access) return "The game doesn't read map and mode files";
        if (game.map_number >= 0) {
            const int id[4] = {game.map_number, (int)0x88880000};
            SetMap(data, id);
        } else {
            void* map = Unpack(access, kReadMap, game.map_file);
            if (!map) return "This Halo can't read the map file";
            Call<void*>(map, kWrite, data);
            SetMap(data, Call<const int*>(map, kMapId));
        }
        void* mode = Unpack(access, kReadMode, game.mode_file);
        if (!mode) return "This Halo can't read the mode file";
        Call<void*>(mode, kWrite, data);
        return nullptr;
    }

    // After a match MCC loads all its games again, one after the other. A game started before the last of them is ready
    // runs with a black picture: a DLL that's there may still be getting ready, which MCC's own list knows, and that list
    // has nothing to do yet right after the match. (A game that isn't installed has no file.)
    static bool GamesLoaded() {
        static constexpr const char* kFolders[] = {"halo1", "halo2", "halo3", "halo3odst", "haloreach", "halo4", "groundhog"};
        static const std::vector<std::string> s_installed = [] {
            std::vector<std::string> names;
            for (std::string name : kFolders) {
                auto path = AlphaRing::Filesystem::ModuleFile(("..\\..\\..\\" + name + "\\" + name + ".dll").c_str());
                if (GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES) names.push_back(name + ".dll");
            }
            return names;
        }();
        for (auto& name : s_installed)
            if (!GetModuleHandleA(name.c_str())) return false;
        return *s_games && !s_loading(*s_games);
    }

    static void Launch() {
        auto game = Current();
        auto& title = Title(game.title);
        auto module = GetModuleHandleA((std::string(title.folder) + ".dll").c_str());
        if (!module) return Fail(std::string(title.name) + " isn't installed");

        static std::vector<char> s_block;
        s_block.assign(kBlock, 0);
        char* block = s_block.data();
        char* data = block + kData;
        s_empty(block);
        s_fill(block, 0);
        if (*(int*)(block + kOthers) > 1 || *(int*)(block + kMachines) > 1)
            return Fail("Someone else is in your party, and this is for one screen");

        // the fields a lobby fills in, as seen in a custom game's
        *(int*)block = title.number;
        *(int*)(block + kKind) = kCustomGame;
        *(int*)(data + 0x4) = 3; // multiplayer
        *(int*)(data + 0xC) = 3;
        data[0x1] |= 2;
        LARGE_INTEGER clock;
        QueryPerformanceCounter(&clock);
        *(__int64*)(data + 0x50) = clock.QuadPart; // the match's id: any
        *(short*)(data + 0x2BF16) = 9;
        if (auto wrong = Fill(game, module, data)) {
            Refused(game, wrong);
            return Fail(wrong);
        }

        Enter(Stage::Loading);
        bool ok = s_launch(GameGlobal(), block) != 0;
        LOG_INFO("[Games] started {}: map {} -> {}", title.name, *(int*)(data + 0x10), ok);
        if (!ok) Fail("Halo said no");
    }

    // On MCC's own thread, where a lobby's start also comes from.
    static void Step() {
        static ULONGLONG s_ready = 0; // since when the games have been loaded
        auto now = GetTickCount64();
        auto stage = s_stage.load();
        auto time = now - s_since;
        switch (stage) {
            case Stage::Leaving: {
                s_ready = 0;
                static ULONGLONG s_left = 0; // which request has already asked the game to end
                if (!InGame()) {
                    if (s_stage.compare_exchange_strong(stage, Stage::Waiting)) s_since = now;
                } else if (s_left != s_since && CGameManager::running() && GameEngine()) {
                    s_left = s_since;
                    GameEngine()->exit();
                } else if (time > 45000) {
                    Fail("The game before it didn't end");
                }
                break;
            }
            case Stage::Waiting:
                if (InGame() || !GamesLoaded()) s_ready = 0;
                else if (!s_ready) s_ready = now;
                else if (now - s_ready > 1000) {
                    s_ready = 0;
                    Launch();
                    break;
                }
                if (time > 90000) Fail("Halo's menu didn't get ready");
                break;
            case Stage::Loading:
                if (CGameManager::running()) Enter(Stage::Playing);
                else if (time > 8000 && !InGame()) Fail("Halo didn't load it");
                break;
            case Stage::Playing:
                if (!InGame()) Enter(Stage::Idle);
                break;
            default: break;
        }
    }

    static __int64 Tick(void* a, void* b, void* c, void* d) {
        Startup::Tick();
        Step();
        return s_tick(a, b, c, d);
    }

    void Initialize() {
        if (AlphaRing::Hook::IsWS()) return; // known in the Steam build only
        AlphaRing::Hook::Offset({
            {OFFSET_MCC_PF_LAUNCH, OFFSET_MCC_PF_LAUNCH, (void**)&s_launch},
            {OFFSET_MCC_PF_LAUNCH_EMPTY, OFFSET_MCC_PF_LAUNCH_EMPTY, (void**)&s_empty},
            {OFFSET_MCC_PF_LAUNCH_FILL, OFFSET_MCC_PF_LAUNCH_FILL, (void**)&s_fill},
            {OFFSET_MCC_PF_GAMES_LOADING, OFFSET_MCC_PF_GAMES_LOADING, (void**)&s_loading},
            {OFFSET_MCC_PV_GAMES, OFFSET_MCC_PV_GAMES, (void**)&s_games},
        });
        if (!s_launch || !s_empty || !s_fill || !s_loading || !s_games || !OFFSET_MCC_PF_TICK.found()) {
            LOG_WARNING("[Games] this MCC build isn't known well enough to start games");
            return;
        }
        s_available = AlphaRing::Hook::Detour({{OFFSET_MCC_PF_TICK, OFFSET_MCC_PF_TICK, (void*)Tick, (void**)&s_tick}});
        WatchFolder();
    }
}
