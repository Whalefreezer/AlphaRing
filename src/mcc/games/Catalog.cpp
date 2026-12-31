#include "Games.h"

#include "common.h"
#include "filesystem/Filesystem.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <thread>

namespace fs = std::filesystem;

namespace MCC::Games {
    static const TitleInfo kTitles[] = {
        {"Halo: CE", "halo1", 0, false, {"halo1", "haloce", "ce", "halocombatevolved"}},
        {"Halo 2", "halo2", 1, false, {"halo2", "h2"}},
        {"Halo 3", "halo3", 2, true, {"halo3", "h3"}},
        {"Halo 4", "halo4", 3, true, {"halo4", "h4"}},
        {"Halo 2: Anniversary", "groundhog", 8, true, {"halo2a", "h2a", "halo2anniversary", "groundhog"}},
        {"Halo: Reach", "haloreach", 6, true, {"haloreach", "reach", "hr"}},
    };
    const TitleInfo& Title(int title) { return kTitles[std::clamp(title, 0, (int)std::size(kTitles) - 1)]; }

    // MCC's numbers for the maps of the two games without map files.
    struct MapName { const char* name; int number; };
    static constexpr MapName kHalo1Maps[] = {
        {"battlecreek", 10}, {"sidewinder", 11}, {"damnation", 12}, {"ratrace", 13}, {"prisoner", 14}, {"hangemhigh", 15},
        {"chillout", 16}, {"derelict", 17}, {"boardingaction", 18}, {"chiron", 19}, {"chirontl34", 19}, {"bloodgulch", 20},
        {"wizard", 21}, {"longest", 22}, {"deathisland", 23}, {"dangercanyon", 24}, {"infinity", 25}, {"timberland", 26},
        {"icefields", 27}, {"gephyrophobia", 28}};
    static constexpr MapName kHalo2Maps[] = {
        {"lockout", 44}, {"ascension", 45}, {"midship", 46}, {"ivorytower", 47}, {"beavercreek", 48}, {"burialmounds", 49},
        {"colossus", 50}, {"zanzibar", 51}, {"coagulation", 52}, {"headlong", 53}, {"waterworks", 54}, {"foundation", 55},
        {"containment", 56}, {"warlock", 57}, {"sanctuary", 58}, {"turf", 59}, {"backwash", 60}, {"elongation", 61},
        {"gemini", 62}, {"relic", 63}, {"terminal", 64}, {"desolation", 65}, {"tombstone", 66}, {"district", 67}, {"uplift", 68}};

    // "Hang 'Em High" -> "hangemhigh"
    static std::string Plain(const std::string& text) {
        std::string out;
        for (unsigned char c : text)
            if (isalnum(c)) out += (char)tolower(c);
        return out;
    }

    static int MapNumber(int title, const std::string& name) {
        const auto find = [&](const MapName* begin, const MapName* end) {
            auto it = std::find_if(begin, end, [plain = Plain(name)](auto& map) { return plain == map.name; });
            return it == end ? -1 : it->number;
        };
        return title == 0 ? find(std::begin(kHalo1Maps), std::end(kHalo1Maps))
                          : find(std::begin(kHalo2Maps), std::end(kHalo2Maps));
    }

    static fs::path Root() { // MCC's folder, from MCC/Binaries/Win64
        static const fs::path root = fs::weakly_canonical(fs::u8path(AlphaRing::Filesystem::ModuleFile("")) / ".." / ".." / "..");
        return root;
    }

    // Beside the .json, else among the ones that come with that Halo.
    static fs::path Find(const fs::path& folder, const TitleInfo& title, const std::string& name, const char* kind) {
        auto file = fs::u8path(name);
        std::error_code e;
        for (auto& dir : {folder, Root() / title.folder / (std::string("hopper_") + kind), Root() / title.folder / kind})
            if (fs::is_regular_file(dir / file, e)) return dir / file;
        return {};
    }

    // What's wrong with a map's or mode's file, or null. (The game itself says no to more, as it starts.)
    static const char* Look(const fs::path& path, bool map) {
        std::ifstream f(path, std::ios::binary);
        std::string head(0x3000, 0);
        f.read(head.data(), (std::streamsize)head.size());
        head.resize((size_t)f.gcount());
        if (head.size() < 0x40) return "is empty or can't be read";
        if (head.compare(0, 4, "_blf") != 0) return "isn't a Halo map or mode file";
        bool is_map = head.find("mvar") != head.npos, is_mode = head.find("mpvr") != head.npos || head.find("gvar") != head.npos;
        if (map && !is_map) return is_mode ? "is a mode, not a map" : "isn't a map";
        if (!map && !is_mode) return is_map ? "is a map, not a mode" : "isn't a mode";
        return nullptr;
    }

    static std::string Text(const nlohmann::json& json, const char* key, size_t longest) {
        auto it = json.find(key);
        if (it == json.end() || !it->is_string()) return {};
        auto text = it->get<std::string>();
        std::replace_if(text.begin(), text.end(), [](unsigned char c) { return c < 32; }, ' ');
        if (text.size() > longest) {
            while (longest && ((unsigned char)text[longest] & 0xC0) == 0x80) --longest; // not inside a character
            text.resize(longest);
        }
        return text;
    }

    static Game Read(const fs::path& path) {
        Game game;
        game.file = path.lexically_relative(Root() / "alpha_ring" / "games").generic_u8string();
        game.name = path.stem().u8string();
        std::ifstream f(path, std::ios::binary);
        auto json = nlohmann::json::parse(f, nullptr, false, true);
        if (!json.is_object()) {
            game.problem = "This isn't valid JSON";
            return game;
        }
        if (auto name = Text(json, "name", 60); !name.empty()) game.name = name;
        game.by = Text(json, "by", 60);
        game.how = Text(json, "how", 400);
        game.map = Text(json, "map", 200);
        game.mode = Text(json, "mode", 200);
        if (auto it = json.find("players"); it != json.end()) {
            const auto number = [](const nlohmann::json& j) {
                return j.is_number() ? (int)std::clamp(j.get<double>(), 0.0, 99.0) : 0;
            };
            if (it->is_array() && it->size() == 2) game.least = number((*it)[0]), game.most = number((*it)[1]);
            else if (it->is_number()) game.least = number(*it);
        }

        auto wanted = Plain(Text(json, "game", 40));
        for (int i = 0; i < (int)std::size(kTitles); ++i)
            for (auto alias : kTitles[i].aliases)
                if (wanted == alias) game.title = i;
        if (game.title < 0) {
            game.problem = "\"game\" has to be halo1, halo2, halo2a, halo3, halo4 or reach";
            return game;
        }
        if (game.map.empty() || game.mode.empty()) {
            game.problem = game.map.empty() ? "\"map\" is missing" : "\"mode\" is missing";
            return game;
        }
        auto& title = Title(game.title);
        if (title.map_files) {
            auto map = Find(path.parent_path(), title, game.map, "map_variants");
            auto wrong = map.empty() ? "isn't there" : Look(map, true);
            if (wrong) game.problem = "The map file " + game.map + " " + wrong;
            game.map_file = map.wstring();
        } else {
            game.map_number = MapNumber(game.title, game.map);
            if (game.map_number < 0) game.problem = std::string("There's no map \"") + game.map + "\" in " + title.name;
        }
        auto mode = Find(path.parent_path(), title, game.mode, "game_variants");
        auto wrong = mode.empty() ? "isn't there" : title.map_files ? Look(mode, false) : nullptr;
        if (wrong && game.problem.empty()) game.problem = "The mode file " + game.mode + " " + wrong;
        game.mode_file = mode.wstring();
        return game;
    }

    static std::mutex s_mutex;
    static List s_list = std::make_shared<std::vector<Game>>();
    static std::map<std::string, std::string> s_refused; // by .json, with why
    static bool s_again = false; // the list is to be made again though no file changed

    List Games() {
        std::lock_guard lock(s_mutex);
        return s_list;
    }

    void Refused(const Game& game, const std::string& why) {
        std::lock_guard lock(s_mutex);
        s_refused[game.file] = why;
        s_again = true;
    }

    // Written beside itself first, so a reader never sees half of it.
    static void WriteStatus(const fs::path& folder, const std::vector<Game>& games) {
        auto list = nlohmann::ordered_json::array();
        for (auto& game : games) {
            nlohmann::ordered_json entry{{"file", game.file}, {"name", game.name}, {"ok", game.problem.empty()}};
            if (!game.problem.empty()) entry["problem"] = game.problem;
            list.push_back(std::move(entry));
        }
        std::error_code e;
        auto path = folder / "_status.json", part = folder / "_status.tmp";
        {
            std::ofstream f(part, std::ios::binary);
            f << nlohmann::ordered_json{{"games", list}}.dump(2, ' ', false, nlohmann::ordered_json::error_handler_t::replace) << "\n";
        }
        fs::rename(part, path, e);
    }

    static void Scan() {
        auto folder = Root() / "alpha_ring" / "games";
        std::error_code e;
        std::vector<fs::path> found;
        std::string state; // every file's name, size and time
        for (fs::recursive_directory_iterator it(folder, fs::directory_options::skip_permission_denied, e), end; !e && it != end;
             it.increment(e)) {
            auto& path = it->path();
            std::error_code gone; // between listing and looking
            if (!it->is_regular_file(gone) || path.filename().wstring()[0] == L'_') continue;
            auto size = it->file_size(gone);
            auto time = it->last_write_time(gone).time_since_epoch().count();
            state += path.u8string() + "|" + std::to_string(size) + "|" + std::to_string(time) + "\n";
            if (Plain(path.extension().u8string()) == "json") found.push_back(path);
        }
        static std::string s_state = "?";
        std::map<std::string, std::string> refused;
        {
            std::lock_guard lock(s_mutex);
            if (state != s_state) s_refused.clear();
            else if (!s_again) return;
            s_again = false;
            refused = s_refused;
        }
        s_state = state;

        auto games = std::make_shared<std::vector<Game>>();
        for (auto& path : found) games->push_back(Read(path));
        std::sort(games->begin(), games->end(), [](const Game& a, const Game& b) {
            auto x = Plain(a.name), y = Plain(b.name);
            return x != y ? x < y : a.file < b.file;
        });
        for (auto& game : *games)
            if (auto it = refused.find(game.file); it != refused.end() && game.problem.empty()) game.problem = it->second;
        for (auto& game : *games)
            if (!game.problem.empty()) LOG_WARNING("[Games] {}: {}", game.file, game.problem);
        LOG_INFO("[Games] {} in {}", games->size(), folder.u8string());
        if (fs::is_directory(folder, e)) WriteStatus(folder, *games);
        std::lock_guard lock(s_mutex);
        s_list = games;
    }

    void WatchFolder() {
        std::thread([] {
            for (;; Sleep(1000)) {
                try {
                    Scan();
                } catch (const std::exception& e) { // a file name or a disk with a surprise: again in a second
                    LOG_ERROR("[Games] reading the list: {}", e.what());
                    Sleep(10000);
                }
            }
        }).detach();
    }
}
