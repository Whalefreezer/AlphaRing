// The profiles (docs/PROFILES.md): people who keep their settings, each in <MCC>/alpha_ring/profiles/<name>.json, and
// who sits where.
#define NOMINMAX
#include "MenuSettings.h"

#include "common.h"

#include "filesystem/Filesystem.h"
#include "input/MenuConfig.h"
#include "mcc/CGamepadMapping.h"
#include "mcc/mcc.h"
#include "render/imgui/game/xbox/assets/colors.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>

namespace fs = std::filesystem;

namespace AlphaRing::MenuSettings {
    using MCC::Splitscreen::kMaxSeats;
    using Json = nlohmann::ordered_json;

    static ProfileList s_people;

    static fs::path Folder() { return AlphaRing::Filesystem::SharedFolder() / "profiles"; }
    static fs::path FileOf(const std::string& name) { return Folder() / fs::u8path(name + ".json"); }

    static std::string Lower(std::string text) {
        for (char& c : text) c = (char)tolower((unsigned char)c);
        return text;
    }

    // ---------------------------------------------------------------- as text

    static constexpr const char* kTeams[] = {"red", "blue"};
    static constexpr const char* kSpecies[] = {"spartan", "elite"};
    static constexpr const char* kElements[MCC::Hud::kElementCount] = {"motion sensor", "shield", "weapon", "grenades",
                                                                      "crosshair", "equipment", "messages"};
    static constexpr int kColors = (int)std::size(k_colorNames);

    static double Rounded(float value) { return std::round(value * 10000.0) / 10000.0; } // 0.1, not 0.10000000149

    static std::string ToText(const Profile& profile) {
        auto& person = profile.person;
        Json json;
        json["name"] = person.name;
        json["tag"] = person.tag;
        json["used"] = profile.used;
        if (person.usual_team >= 0) json["usual team"] = kTeams[person.usual_team];
        json["look speed"] = person.look_speed;
        json["inverted"] = person.inverted;

        auto& layouts = Layouts();
        auto& layout = layouts[std::clamp(person.layout, 0, (int)layouts.size() - 1)];
        auto& names = *CGamepadMapping::ButtonNames();
        Json buttons = Json::object();
        for (int a = 0; a < k_layoutActionCount; ++a) {
            int button = LayoutButton(layout.buttons, a);
            buttons[LayoutActionName(a)] = button < 0 || button >= (int)names.size() ? "None" : names[button];
        }
        json["layout"] = {{"name", layout.name}, {"buttons", buttons}};

        json["colours"] = Json::array();
        for (int color : person.colors) json["colours"].push_back(k_colorNames[std::clamp(color, 0, kColors - 1)]);
        if (person.species >= 0) json["plays as"] = kSpecies[person.species];

        Json armor = Json::object();
        for (int game = 0; game < ArmorGameCount; ++game) {
            auto& values = person.armor[game];
            Json pieces = Json::object();
            for (int v = 0; v < (int)values.size(); ++v)
                if (auto name = ArmorValueName(v); name && values[v] >= 0) pieces[name] = values[v];
            std::string tag;
            for (int i = ArmorServiceTagIndex(); i < (int)values.size() && values[i] > 0 && values[i] < 128; ++i) tag += (char)values[i];
            if (!tag.empty()) pieces["tag"] = tag;
            if (!pieces.empty()) armor[ArmorGameName(game)] = pieces;
        }
        if (!armor.empty()) json["armour"] = armor;

        auto& hud = person.hud;
        json["hud"] = {{"size", Rounded(hud.scale)}, {"area", MCC::Hud::kAreaNames[hud.area]}};
        if (hud.recolor) json["hud"]["hue"] = Rounded(hud.hue);
        if (hud.strength != 1.0f) json["hud"]["strength"] = Rounded(hud.strength);
        const MCC::Hud::ElementLayout plain;
        for (int e = 0; e < MCC::Hud::kElementCount; ++e) {
            auto& at = hud.elements[e];
            if (at.x == plain.x && at.y == plain.y && at.scale == plain.scale && at.hidden == plain.hidden) continue;
            json["hud"][kElements[e]] = {{"x", Rounded(at.x)}, {"y", Rounded(at.y)}, {"size", Rounded(at.scale)}, {"hidden", at.hidden}};
        }
        return json.dump(2, ' ', false, Json::error_handler_t::replace) + "\n";
    }

    // Anything missing or strange in a file leaves what's there.
    static std::string Text(const Json& json, const char* key) {
        auto it = json.is_object() ? json.find(key) : json.end();
        return it != json.end() && it->is_string() ? it->get<std::string>() : std::string();
    }
    template <typename T> static void Number(const Json& json, const char* key, T& out, double low, double high) {
        auto it = json.is_object() ? json.find(key) : json.end();
        if (it == json.end() || !it->is_number()) return;
        double value = it->get<double>();
        if (value >= low && value <= high) out = (T)value;
    }
    static void Flag(const Json& json, const char* key, bool& out) {
        auto it = json.is_object() ? json.find(key) : json.end();
        if (it != json.end() && it->is_boolean()) out = it->get<bool>();
    }
    static const Json& Part(const Json& json, const char* key) {
        static const Json none = Json::object();
        auto it = json.is_object() ? json.find(key) : json.end();
        return it != json.end() && it->is_object() ? *it : none;
    }
    template <typename Names> static int Find(const Names& names, const std::string& name, int otherwise) {
        for (int i = 0; i < (int)std::size(names); ++i)
            if (!name.empty() && Lower(names[i]) == Lower(name)) return i;
        return otherwise;
    }

    static std::string CleanName(std::string name) {
        name.erase(std::remove_if(name.begin(), name.end(), [](unsigned char c) { return c < 32; }), name.end());
        if (name.size() > 40) { // a hand-made file's: whole characters
            size_t end = 40;
            while (end && ((unsigned char)name[end] & 0xC0) == 0x80) --end;
            name.resize(end);
        }
        return name;
    }
    static std::string CleanTag(const std::string& tag) {
        std::string out;
        for (unsigned char c : tag)
            if (c < 128 && isalnum(c) && (int)out.size() < kLongestTag) out += (char)toupper(c);
        return out;
    }

    // The layout a file names: ours by that name, and if its buttons were changed here since, ours wins. One nobody
    // here has comes with the file.
    static int LayoutFrom(const Json& json) {
        auto name = Text(json, "name");
        auto& layouts = Layouts();
        for (int i = 0; i < (int)layouts.size(); ++i)
            if (layouts[i].name == name) return i;
        auto& buttons = Part(json, "buttons");
        if (name.empty() || name.size() > 100 || buttons.empty()) return 0;
        auto mapping = g_menuConfig.controllerProfiles[0];
        auto& names = *CGamepadMapping::ButtonNames();
        for (int a = 0; a < k_layoutActionCount; ++a) {
            int button = Find(names, Text(buttons, LayoutActionName(a)), -2);
            if (button == -2) continue;
            LayoutButton(mapping, a) = button > CGamepadMapping::Y ? CGamepadMapping::None : (CGamepadMapping::eButton)button;
        }
        return AddLayout(name, mapping);
    }

    static bool FromText(const std::string& text, Profile& profile) {
        auto json = Json::parse(text, nullptr, false, true);
        if (!json.is_object()) return false;
        auto& person = profile.person;
        person.name = CleanName(Text(json, "name"));
        if (person.name.empty()) person.name = profile.file;
        person.tag = CleanTag(Text(json, "tag"));
        Number(json, "used", profile.used, 0, 1e12);
        person.usual_team = Find(kTeams, Text(json, "usual team"), -1);
        Number(json, "look speed", person.look_speed, 1, 10);
        Flag(json, "inverted", person.inverted);
        person.layout = LayoutFrom(Part(json, "layout"));
        if (auto it = json.find("colours"); it != json.end() && it->is_array())
            for (int c = 0; c < 3 && c < (int)it->size(); ++c)
                if ((*it)[c].is_string()) person.colors[c] = Find(k_colorNames, (*it)[c].get<std::string>(), 0);
        person.species = Find(kSpecies, Text(json, "plays as"), -1);

        for (int game = 0; game < ArmorGameCount; ++game) {
            auto& pieces = Part(Part(json, "armour"), ArmorGameName(game));
            if (pieces.empty()) continue;
            auto& values = person.armor[game];
            values = EmptyArmor();
            for (int v = 0; v < (int)values.size(); ++v)
                if (auto name = ArmorValueName(v)) Number(pieces, name, values[v], 0, 1e6);
            auto tag = CleanTag(Text(pieces, "tag"));
            for (int i = 0; i < (int)tag.size(); ++i) values[ArmorServiceTagIndex() + i] = tag[i];
        }

        auto& hud = Part(json, "hud");
        Number(hud, "size", person.hud.scale, 0.1, 5);
        person.hud.area = Find(MCC::Hud::kAreaNames, Text(hud, "area"), 0);
        person.hud.recolor = hud.contains("hue");
        Number(hud, "hue", person.hud.hue, 0, 360);
        Number(hud, "strength", person.hud.strength, 0, 1);
        for (int e = 0; e < MCC::Hud::kElementCount; ++e) {
            auto& element = Part(hud, kElements[e]);
            auto& at = person.hud.elements[e];
            Number(element, "x", at.x, -2, 2);
            Number(element, "y", at.y, -2, 2);
            Number(element, "size", at.scale, 0, 10);
            Flag(element, "hidden", at.hidden);
        }
        return true;
    }

    // ---------------------------------------------------------------- the files

    static void Sort() {
        std::stable_sort(s_people.begin(), s_people.end(), [](auto& a, auto& b) { return a->used > b->used; });
    }

    void LoadProfiles() {
        s_people.clear();
        try {
            std::error_code e;
            for (fs::directory_iterator it(Folder(), e), end; !e && it != end; it.increment(e)) {
                auto& path = it->path();
                if (Lower(path.extension().u8string()) != ".json" || path.filename().wstring()[0] == L'_') continue;
                std::ifstream f(path, std::ios::binary);
                std::string text((std::istreambuf_iterator<char>(f)), {});
                auto profile = std::make_unique<Profile>();
                profile->file = path.stem().u8string();
                if (!f || !FromText(text, *profile)) {
                    LOG_WARNING("[Profiles] {}.json can't be read, and is left alone", profile->file);
                    continue;
                }
                profile->written = std::move(text);
                s_people.push_back(std::move(profile));
            }
        } catch (const std::exception& e) { // a file name with a surprise
            LOG_ERROR("[Profiles] {}", e.what());
        }
        Sort();
        LOG_INFO("[Profiles] {} found", s_people.size());
    }

    static void Write(Profile& profile) {
        auto text = ToText(profile);
        if (text == profile.written) return;
        std::error_code e;
        fs::create_directories(Folder(), e);
        auto path = FileOf(profile.file), part = path;
        part += ".tmp";
        {
            std::ofstream f(part, std::ios::binary | std::ios::trunc);
            f << text;
            f.close();
            if (!f) {
                LOG_WARNING("[Profiles] can't write {}.json", profile.file);
                return;
            }
        }
        fs::rename(part, path, e);
        if (e) LOG_WARNING("[Profiles] can't replace {}.json: {}", profile.file, e.message());
        else profile.written = std::move(text);
    }

    void SaveProfiles() {
        for (auto& profile : s_people) {
            try {
                Write(*profile);
            } catch (const std::exception& e) {
                LOG_ERROR("[Profiles] {}.json: {}", profile->file, e.what());
            }
        }
    }

    // "Anna B" -> "anna-b", or the next one no file has.
    static std::string NewFile(const std::string& name) {
        std::string plain;
        for (unsigned char c : name) {
            if (c < 128 && isalnum(c)) plain += (char)tolower(c);
            else if (!plain.empty() && plain.back() != '-') plain += '-';
        }
        while (!plain.empty() && plain.back() == '-') plain.pop_back();
        static const std::set<std::string> kDevices{"", "con", "prn", "aux", "nul"}; // not file names in Windows
        bool device = kDevices.count(plain) ||
                      (plain.size() == 4 && (plain.compare(0, 3, "com") == 0 || plain.compare(0, 3, "lpt") == 0));
        if (device) plain = "player-" + plain;
        std::error_code e;
        for (int i = 1;; ++i) {
            auto file = i == 1 && plain.back() != '-' ? plain : plain + (plain.back() == '-' ? "" : "-") + std::to_string(i);
            if (!fs::exists(FileOf(file), e)) return file;
        }
    }

    // ---------------------------------------------------------------- who sits where

    const ProfileList& People() {
        State(); // read by now
        return s_people;
    }

    int SeatOfProfile(const Profile& profile) {
        auto& seats = State().seats;
        for (int i = 0; i < kMaxSeats; ++i)
            if (seats[i].profile == &profile) return i;
        return -1;
    }

    void Choose(int player, Profile* profile) {
        std::lock_guard lock(Mutex());
        if (player < 0 || player >= kMaxSeats) return;
        auto& seats = State().seats;
        if (seats[player].profile == profile) return;
        int other = profile ? SeatOfProfile(*profile) : -1;
        if (other >= 0) {
            std::swap(seats[player].guest, seats[other].guest);
            std::swap(seats[player].profile, seats[other].profile);
            seats[other].team_due = seats[other].profile != nullptr;
        } else {
            seats[player].profile = profile;
        }
        seats[player].team_due = profile != nullptr;
        if (profile) {
            profile->used = (long long)std::time(nullptr);
            Sort();
        }
        SeatChanged(player);
        if (other >= 0) SeatChanged(other);
        LOG_INFO("[Profiles] player {}: {}", player + 1, profile ? profile->file : "guest");
    }

    void Create(int player, const std::string& name, const std::string& tag) {
        std::lock_guard lock(Mutex());
        if (player < 0 || player >= kMaxSeats || name.empty()) return;
        auto profile = std::make_unique<Profile>();
        profile->file = NewFile(name);
        profile->person = State().seats[player].person();
        profile->person.name = CleanName(name);
        SetTag(profile->person, tag);
        s_people.push_back(std::move(profile));
        Choose(player, s_people.back().get());
    }

    void Delete(Profile& profile) {
        std::lock_guard lock(Mutex());
        if (int seat = SeatOfProfile(profile); seat >= 0) Choose(seat, nullptr);
        std::error_code e;
        fs::remove(FileOf(profile.file), e);
        LOG_INFO("[Profiles] {} deleted{}", profile.file, e ? ", but not its file" : "");
        s_people.erase(std::remove_if(s_people.begin(), s_people.end(), [&](auto& p) { return p.get() == &profile; }),
                       s_people.end());
    }

    void SetTag(Person& person, const std::string& tag) {
        person.tag = CleanTag(tag);
        for (auto& values : person.armor) // one tag for all games again
            for (int i = ArmorServiceTagIndex(); i < (int)values.size(); ++i) values[i] = 0;
    }

    bool NameTaken(const std::string& name, const Profile* but) {
        return std::any_of(s_people.begin(), s_people.end(),
                           [&](auto& p) { return p.get() != but && Lower(p->person.name) == Lower(name); });
    }

    std::string SuggestTag(const std::string& name) { return CleanTag(name); }

    std::string SeatName(int player) {
        if (player >= 0 && player < kMaxSeats)
            if (auto& name = State().seats[player].person().name; !name.empty()) return name;
        return "Player " + std::to_string(player + 1);
    }

    std::string SeatTag(int player) {
        if (player >= 0 && player < kMaxSeats)
            if (auto& tag = State().seats[player].person().tag; !tag.empty()) return tag;
        return std::to_string(player + 1);
    }
}
