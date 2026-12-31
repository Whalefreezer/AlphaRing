// THROWAWAY EXPERIMENT (branch lab/games): as a game starts, puts another map and mode in what it's started with.
// Reads swap.txt: line 1 a .mvar, line 2 a .bin ("-" keeps the lobby's). Test builds only.
#ifdef ALPHARING_TEST
#include "mcc/CGameGlobal.h"
#include "mcc/CGameEngine.h"
#include "mcc/module/entry/entry.h"
#include "halo2/halo2.h"
#include "halo3/halo3.h"
#include "halo3odst/halo3odst.h"
#include "haloreach/haloreach.h"
#include "halo4/halo4.h"
#include "groundhog/groundhog.h"

#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace LabGames {
    static std::vector<char> Read(const std::string& path) {
        std::ifstream f(path, std::ios::binary);
        return {std::istreambuf_iterator<char>(f), {}};
    }
    template <class R, class... A> static R V(void* self, int slot, A... a) {
        return (*(R(***)(void*, A...))self)[slot](self, a...);
    }
    static void Swap(HMODULE module, char* data) {
        std::ifstream f("Z:\\home\\robert\\dev\\alpharing-fork\\build\\lab\\swap.txt");
        std::string map, mode;
        if (!std::getline(f, map) || !std::getline(f, mode)) return;
        LOG_INFO("lab: start: flags {:x} mode {} map {} | team byte dump at +8: {} {}", *(int*)data, *(int*)(data + 4), *(int*)(data + 0x10), *(int*)(data + 8), *(int*)(data + 0xC));
        auto create = (int (*)(void**))GetProcAddress(module, "CreateDataAccess");
        void* access = nullptr;
        if (!create) { LOG_INFO("lab: no CreateDataAccess"); return; }
        create(&access);
        if (!access) { LOG_INFO("lab: no access"); return; }
        if (map[0] == '#') { // a built-in map by its number: Halo CE and Halo 2 have no map files
            int id[4] = {atoi(map.c_str() + 1), (int)0x88880000};
            memcpy(data + 0x14, id, 16);
            *(int*)(data + 0x10) = id[0];
        } else if (map != "-") {
            auto bytes = Read(map);
            void* v = bytes.empty() ? nullptr : V<void*>(access, 1, (const void*)bytes.data(), (int)bytes.size());
            LOG_INFO("lab: map {} bytes -> {}", bytes.size(), v);
            if (v) {
                V<void*>(v, 7, data);
                auto id = V<const char*>(v, 13);
                memcpy(data + 0x14, id, 16);
                *(int*)(data + 0x10) = *(const int*)id;
                LOG_INFO("lab: map id {}", *(const int*)id);
            }
        }
        if (mode != "-") {
            auto bytes = Read(mode);
            void* v = bytes.empty() ? nullptr : V<void*>(access, 4, (const void*)bytes.data(), (int)bytes.size());
            LOG_INFO("lab: mode {} bytes -> {}", bytes.size(), v);
            if (v) V<void*>(v, 7, data);
        }
    }
}
// Launching without a lobby: MCC's own launch function (0x1EF2B8) with a block of ours, from its main tick.
// go.txt: the game's number (CGameGlobal::eGame; H2A is 8 here) and its dll
#include "hook/Hook.h"
#include <cstdio>
namespace LabGames {
    static const char* kLab = "Z:\\home\\robert\\dev\\alpharing-fork\\build\\lab\\";
    static __int64 Exe() { static __int64 b = (__int64)GetModuleHandleA(nullptr); return b; }
    static void Save(const char* name, const void* p, size_t n) {
        std::ofstream(std::string(kLab) + name, std::ios::binary).write((const char*)p, n);
    }
    static char (*launch_original)(void*, char*);
    static char Launch(void* self, char* params) {
        LOG_INFO("lab: launch: game {} mode {} map {} thread {}", *(int*)params, *(int*)(params + 0x14), *(int*)(params + 0x28), GetCurrentThreadId());
        Save("params_mcc.bin", params, 0x2BF58);
        auto r = launch_original(self, params);
        LOG_INFO("lab: launch -> {}", (int)r);
        return r;
    }
    static void Go() {
        static int wait = 0;
        if (++wait % 30) return;
        std::string path = std::string(kLab) + "go.txt";
        std::ifstream f(path);
        int game; std::string dll;
        if (!(f >> game >> dll)) return;
        f.close();
        // in a game: that one ends first, as its own "leave" does, and this waits until MCC is done with it
        static bool leaving = false;
        static int quiet = 0;
        bool playing = *(bool*)(Exe() + 0x4000B9F) || *(void**)(Exe() + 0x4000BA0);
        if (playing) {
            quiet = 0;
            if (!leaving && *(void**)(Exe() + 0x4000BA0)) { leaving = true; LOG_INFO("lab: leaving the game first"); GameEngine()->exit(); }
            return;
        }
        if (!GetModuleHandleA(dll.c_str()) || !GetModuleHandleA("haloreach.dll")) { quiet = 0; return; } // MCC loads them all again at the menu, Reach last
        if (leaving && ++quiet < 6) return;
        leaving = false;
        remove(path.c_str());
        static std::vector<char> block; block.assign(0x2BF58, 0);
        char* p = block.data();
        ((void* (*)(void*))(Exe() + 0x1E6330))(p);
        auto ok = ((char (*)(void*, char))(Exe() + 0x46BCC4))(p, 0);
        LOG_INFO("lab: go: filled from the session: {} game {} mode {} map {} thread {}", (int)ok, *(int*)p, *(int*)(p + 0x14), *(int*)(p + 0x28), GetCurrentThreadId());
        Save("params_menu.bin", p, 0x2BF58);
        std::ifstream use(std::string(kLab) + "params_use.bin", std::ios::binary);
        if (use) { use.read(p, 0x2BF58); LOG_INFO("lab: using params_use.bin"); }
        *(int*)p = game;
        *(int*)(p + 0x14) = 2;
        *(int*)(p + 0x1C) = 3;
        *(int*)(p + 0x24) = 3;
        p[0x19] |= 2;
        *(__int64*)(p + 0x68) = 0x215fe64100000000ll + GetTickCount();
        *(short*)(p + 0x2BF2E) = 9;
        if (std::ifstream over(std::string(kLab) + "over.txt"); over) {
            for (std::string at, value; over >> at >> value;)
                *(int*)(p + std::stoul(at, nullptr, 16)) = (int)std::stoul(value, nullptr, 16);
        }
        auto module = GetModuleHandleA(dll.c_str());
        LOG_INFO("lab: {} loaded at {}", dll, (void*)module);
        if (module) Swap(module, p + 0x18);
        Launch(*(void**)(Exe() + 0x4000BC8), p);
    }
    static __int64 (*tick_original)(void*, void*, void*, void*);
    static __int64 Tick(void* a, void* b, void* c, void* d) {
        static bool said = false;
        if (!said) { said = true; LOG_INFO("lab: tick on thread {}", GetCurrentThreadId()); }
        Go();
        return tick_original(a, b, c, d);
    }
    void Initialize() {
        bool r = AlphaRing::Hook::Detour({{(void*)(Exe() + 0x1EF2B8), (void*)Launch, (void**)&launch_original},
                                          {(void*)(Exe() + 0x1F95F8), (void*)Tick, (void**)&tick_original}});
        LOG_INFO("lab: hooks {}", r);
    }
}
#define LAB_START(ns, macro, dll, rva)                                                                    \
    namespace LabGames::ns {                                                                              \
        DefOffset(OFFSET_LAB_START_##ns, rva)                                                             \
        macro(entry, OFFSET_LAB_START_##ns, __int64, detour, void* self, void* manager, char* data) {     \
            Swap(GetModuleHandleA(dll), data);                                                            \
            return ((detour_t)entry.m_pOriginal)(self, manager, data);                                    \
        }                                                                                                 \
    }
LAB_START(halo2, Halo2Entry, "halo2.dll", 0x545C0)
LAB_START(halo3, Halo3Entry, "halo3.dll", 0xB340)
LAB_START(odst, Halo3ODSTEntry, "halo3odst.dll", 0xB950)
LAB_START(reach, HaloReachEntry, "haloreach.dll", 0xF118)
LAB_START(halo4, Halo4Entry, "halo4.dll", 0x3F92C)
LAB_START(h2a, GroundHogEntry, "groundhog.dll", 0x3F6A4)
#endif
