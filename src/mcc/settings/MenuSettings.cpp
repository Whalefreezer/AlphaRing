#include "MenuSettings.h"

#include "log/Log.h"
#include "log/MatchLog.h"
#include "global/Global.h"
#include "filesystem/Filesystem.h"
#include "input/Input.h"
#include "mcc/CGameManager.h"
#include "mcc/CGameGlobal.h"
#include "mcc/games/Games.h"
#include "mcc/module/CModule.h"
#include "mcc/module/patch/PatchConfig.h"
#include "mcc/hud/Hud.h"
#include "mcc/mcc.h"
#include "mcc/Startup.h"
#include "mcc/splitscreen/Splitscreen.h"
#include "mcc/splitscreen/Seats.h"
#include "render/imgui/game/xbox/CXboxColorMapping.h"

#include <Windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <fstream>
#include <iterator>

namespace AlphaRing::MenuSettings {
    using MCC::Splitscreen::kGameSeats;
    using MCC::Splitscreen::kMaxPads;
    using MCC::Splitscreen::kMaxSeats;
    using MCC::Splitscreen::kNoPad;

    static const std::string& FilePath() {
        static std::string path = AlphaRing::Filesystem::ModuleFile("alpha_ring_menu.bin");
        return path;
    }

    // "ARMS" - files from before the menus were united start with playerCount
    // (1-4) instead and hold the menu state alone.
    static constexpr uint32_t k_magic = 0x534D5241;
    // 3 added guestsAsPlayer1 to the menu state block, 4 the per-player armor,
    // 5 the characters' player names, 6 the players' names, 7 the profiles'
    // built-in index, 8 the per-game armor and the characters' game, 9
    // useBlackBars to the menu state block
    static constexpr uint32_t k_version = 9;

    // After everything above, this fork's own settings, told apart by their own magic: AlphaRing builds without them
    // stop reading before it, so either can open the other's file. "ARSP"; append fields only, and raise the version.
    static constexpr uint32_t k_extraMagic = 0x50535241;
    // 1: hot join, then each of the first four players' species and HUD; 2 added the seats beyond the first four, which
    // every block before this one has no room for, and the controllers beyond XInput's four; 3 the vote after a game;
    // 4 the profiles sitting in the first four seats, and the guests' tags; 5 starting at the main menu. The settings by seat in all of this are the guests'.
    static constexpr uint32_t k_extraVersion = 5;

    // In the file, "no controller" for one of the first four players: other builds know controllers 0 to 3 only.
    static constexpr int k_fileNoPad = 4;

    // Caps on counts read from the file, so a corrupt one can't ask for a huge allocation.
    static constexpr uint32_t k_maxEntries = 1024;
    static constexpr uint32_t k_maxString = 1024;

    static const char* const k_builtinLayoutNames[MenuConfig::k_profileCount] = {
        "Default", "Southpaw", "Boxer", "Green Thumb", "Bumper Jumper", "Recon",
    };

    // In file order; append only, so older files keep reading.
    static const struct { const char* name; CGamepadMapping::eButton ControllerProfileMapping::* field; } k_layoutActions[k_layoutActionCount] = {
        {"Jump",                     &ControllerProfileMapping::jump},
        {"Switch Grenades",          &ControllerProfileMapping::switchGrenades},
        {"Use Equipment",            &ControllerProfileMapping::useEquipment},
        {"Action / Interact",        &ControllerProfileMapping::actionInteract},
        {"Reload Right Weapon",      &ControllerProfileMapping::reloadRightWeapon},
        {"Swap/Reload Left Weapon",  &ControllerProfileMapping::swapReloadLeftWeapon},
        {"Change Weapon",            &ControllerProfileMapping::changeWeapon},
        {"Melee",                    &ControllerProfileMapping::melee},
        {"Toggle Flashlight",        &ControllerProfileMapping::toggleFlashlight},
        {"Throw Grenade",            &ControllerProfileMapping::throwGrenade},
        {"Shoot",                    &ControllerProfileMapping::shoot},
        {"Crouch",                   &ControllerProfileMapping::crouch},
        {"Player Zoom",              &ControllerProfileMapping::playerZoom},
        {"Multiplayer Scoreboard",   &ControllerProfileMapping::multiplayerScoreboard},
    };

    // The CGamepadMapping actions a layout sets, mirrors included.
    static const struct { int action; CGamepadMapping::eButton ControllerProfileMapping::* field; } k_layoutBindings[] = {
        {0,  &ControllerProfileMapping::jump},
        {1,  &ControllerProfileMapping::switchGrenades},
        {2,  &ControllerProfileMapping::actionInteract},
        {3,  &ControllerProfileMapping::reloadRightWeapon},
        {4,  &ControllerProfileMapping::changeWeapon},
        {13, &ControllerProfileMapping::swapReloadLeftWeapon},
        {5,  &ControllerProfileMapping::melee},
        {6,  &ControllerProfileMapping::toggleFlashlight},
        {7,  &ControllerProfileMapping::throwGrenade},
        {49, &ControllerProfileMapping::throwGrenade},  // Use Left Weapon mirrors Throw Grenade
        {28, &ControllerProfileMapping::throwGrenade},  // Thrust mirrors Throw Grenade
        {24, &ControllerProfileMapping::throwGrenade},  // Vehicle Function 1 mirrors Throw Grenade
        {8,  &ControllerProfileMapping::shoot},
        {9,  &ControllerProfileMapping::crouch},
        {21, &ControllerProfileMapping::crouch},        // Vehicle Function 2 mirrors Crouch
        {10, &ControllerProfileMapping::playerZoom},
        {20, &ControllerProfileMapping::multiplayerScoreboard},
        {23, &ControllerProfileMapping::useEquipment},
        {22, &ControllerProfileMapping::jump},          // Vehicle Function 3 mirrors Jump
    };

    // In file order; append only. Colors are left out: the menu state's
    // per-player colors own them and are reapplied at every game start.
    static const struct { const char* name; int CUserProfile::* field; } k_characterFields[] = {
        {"PlayerModelPermutation",  &CUserProfile::PlayerModelPermutation},
        {"HelmetIndex",             &CUserProfile::HelmetIndex},
        {"LeftShoulderIndex",       &CUserProfile::LeftShoulderIndex},
        {"RightShoulderIndex",      &CUserProfile::RightShoulderIndex},
        {"ChestIndex",              &CUserProfile::ChestIndex},
        {"WristIndex",              &CUserProfile::WristIndex},
        {"UtilityIndex",            &CUserProfile::UtilityIndex},
        {"ArmsIndex",               &CUserProfile::ArmsIndex},
        {"LegsIndex",               &CUserProfile::LegsIndex},
        {"BackpackIndex",           &CUserProfile::BackpackIndex},
        {"SpartanBodyIndex",        &CUserProfile::SpartanBodyIndex},
        {"SpartanArmorEffectIndex", &CUserProfile::SpartanArmorEffectIndex},
        {"KneesIndex",              &CUserProfile::KneesIndex},
        {"VisorColorIndex",         &CUserProfile::VisorColorIndex},
        {"EliteHelmetIndex",        &CUserProfile::EliteHelmetIndex},
        {"EliteLeftShoulderIndex",  &CUserProfile::EliteLeftShoulderIndex},
        {"EliteRightShoulderIndex", &CUserProfile::EliteRightShoulderIndex},
        {"EliteChestIndex",         &CUserProfile::EliteChestIndex},
        {"EliteArmsIndex",          &CUserProfile::EliteArmsIndex},
        {"EliteLegsIndex",          &CUserProfile::EliteLegsIndex},
        {"EliteArmorIndex",         &CUserProfile::EliteArmorIndex},
        {"EliteArmorEffectIndex",   &CUserProfile::EliteArmorEffectIndex},
        {"VoiceIndex",              &CUserProfile::VoiceIndex},
        {"SpartanPose",             &CUserProfile::SpartanPose},
        {"ElitePose",               &CUserProfile::ElitePose},
    };
    // Value 0 of a record is UseEliteModel, the fields above follow it.
    static constexpr int k_characterFieldCount = 1 + (int)std::size(k_characterFields);

    // ---------------------------------------------------------------- armor layout

    // Character::values / Armor() layout: [0] UseEliteModel (no longer set),
    // then k_characterFields, then the four ServiceTag characters.
    static constexpr int k_serviceTagValue = k_characterFieldCount;
    static constexpr int k_serviceTagLength = (int)std::size(CUserProfile{}.ServiceTag);
    static constexpr int k_armorValueCount = k_serviceTagValue + k_serviceTagLength;

    static const char* const k_armorGameNames[ArmorGameCount] = {"Halo 2A", "Halo 3", "Halo Reach", "Halo 4"};
    static const int k_armorItemGames[ArmorGameCount] = {
        CUserProfile::ItemHalo2A, CUserProfile::ItemHalo3, CUserProfile::ItemReach, CUserProfile::ItemHalo4,
    };

    // The ArmorGame an item belongs to, or -1.
    static int ArmorGameOfItem(int item) {
        int game = CUserProfile::CustomizationItemGame(item);
        for (int g = 0; g < ArmorGameCount; ++g)
            if (k_armorItemGames[g] == game) return g;
        return -1;
    }

    // An item field holds an item; the others (UseEliteModel,
    // PlayerModelPermutation) are plain numbers.
    static bool IsItemValue(int v) {
        return v > 0 && v < k_characterFieldCount && k_characterFields[v - 1].field != &CUserProfile::PlayerModelPermutation;
    }

    std::vector<int> EmptyArmor() {
        std::vector<int> values(k_armorValueCount, -1);
        for (int i = 0; i < k_serviceTagLength; ++i) values[k_serviceTagValue + i] = 0;
        return values;
    }

    static bool HasValues(const std::vector<int>& values) {
        for (int v = 0; v < (int)values.size() && v < k_serviceTagValue; ++v)
            if (values[v] >= 0) return true;
        return (int)values.size() > k_serviceTagValue && values[k_serviceTagValue] != 0;
    }

    // A set from before armor was kept per game, split by the game each item
    // is from. The ServiceTag goes to every game's; the plain numbers to none.
    static std::array<std::vector<int>, ArmorGameCount> SplitByGame(const std::vector<int>& values) {
        std::array<std::vector<int>, ArmorGameCount> split;
        for (auto& armor : split) armor = EmptyArmor();
        for (int v = 0; v < (int)values.size() && v < k_serviceTagValue; ++v) {
            if (!IsItemValue(v) || values[v] < 0) continue;
            int game = ArmorGameOfItem(values[v]);
            if (game >= 0) split[game][v] = values[v];
        }
        if ((int)values.size() >= k_armorValueCount && values[k_serviceTagValue] != 0)
            for (auto& armor : split)
                for (int i = 0; i < k_serviceTagLength; ++i)
                    armor[k_serviceTagValue + i] = values[k_serviceTagValue + i];
        return split;
    }

    static void PublishSeats();

    static std::recursive_mutex s_mutex;
    static bool s_loaded = false;
    // The file is there but couldn't be opened: saving would replace the
    // player's settings with the defaults loaded instead, so saves are refused.
    static bool s_unreadable = false;
    static MenuState s_state;
    static std::vector<ButtonLayout> s_layouts;
    static std::vector<Character> s_characters;
    static std::atomic<unsigned> s_with_profile{0}; // seats, as bits: for the game's threads

    static MenuState DefaultState() {
        MenuState ms;
        for (int i = 0; i < kMaxSeats; ++i) {
            auto& seat = ms.seats[i];
            seat.pad = i;
            seat.team = i % 2;
            // the first four have always started out alike; the others can be told apart
            seat.guest.colors[0] = i < kGameSeats ? 0 : i;
        }
        return ms;
    }

    static void SeedLayouts() {
        s_layouts.clear();
        for (int i = 0; i < MenuConfig::k_profileCount; ++i)
            s_layouts.push_back({k_builtinLayoutNames[i], g_menuConfig.controllerProfiles[i], i});
    }

    // ---------------------------------------------------------------- file

    template <typename T> static void Write(std::ostream& os, const T& v) {
        os.write(reinterpret_cast<const char*>(&v), sizeof(T));
    }

    template <typename T> static bool Read(std::istream& is, T& v) {
        return (bool)is.read(reinterpret_cast<char*>(&v), sizeof(T));
    }

    static void WriteString(std::ostream& os, const std::string& s) {
        Write(os, (uint32_t)s.size());
        os.write(s.data(), (std::streamsize)s.size());
    }

    static bool ReadString(std::istream& is, std::string& s) {
        uint32_t len;
        if (!Read(is, len) || len > k_maxString) return false;
        s.resize(len);
        return len == 0 || (bool)is.read(s.data(), len);
    }

    static bool ReadValues(std::istream& is, std::vector<int>& out) {
        uint32_t count;
        if (!Read(is, count) || count > k_maxEntries) return false;
        out.resize(count);
        for (uint32_t v = 0; v < count; ++v) {
            int32_t value;
            if (!Read(is, value)) return false;
            out[v] = value;
        }
        return true;
    }

    // The layout the Xbox menu has always written, kept as the file's first block: field by field, each for four players.
    static void WriteMenuState(std::ostream& os, const MenuState& ms) {
        const auto each = [&](auto value) { for (int i = 0; i < kGameSeats; ++i) Write(os, value(ms.seats[i])); };
        Write(os, (std::min)(ms.playerCount, kGameSeats));
        Write(os, (uint8_t)(ms.useKM ? 1 : 0));
        each([](const Seat& seat) { return seat.pad >= 0 && seat.pad < k_fileNoPad ? seat.pad : k_fileNoPad; });
        each([](const Seat& seat) { return seat.guest.layout; });
        each([](const Seat& seat) { return seat.guest.look_speed; });
        each([](const Seat& seat) { return (uint8_t)(seat.guest.inverted ? 1 : 0); });
        each([](const Seat& seat) { return seat.team; });
        for (int i = 0; i < kGameSeats; ++i) Write(os, ms.seats[i].guest.colors);
        Write(os, (uint8_t)(ms.guestsAsPlayer1 ? 1 : 0));
        Write(os, (uint8_t)(ms.useBlackBars ? 1 : 0));
    }

    // Files before 9 had the black bars chosen per game in Dev Tools (alpha_ring_patches.cfg): removed if any
    // game had them removed, kept if every game saved them kept, and removed (the default) if none saved a choice.
    // Read before Module::Initialize loads that file, so it's loaded here.
    static bool BlackBarsFromPatchConfig() {
        AlphaRing::PatchConfig::Load();
        bool saved = false;
        for (int i = MCC::Module::MODULE_HALO1; i < MCC::Module::MODULE_MCC; ++i) {
            bool removed = false;
            if (!AlphaRing::PatchConfig::Get(MCC::Module::cModuleName[i], "Remove Black Bar1", removed)) continue;
            if (removed) return true;
            saved = true;
        }
        return !saved;
    }

    // A guest without a name goes by their seat, and by that in the file: AlphaRing always wrote one.
    static std::string DefaultName(int seat) { return "Player " + std::to_string(seat + 1); }
    static std::string GuestName(int seat) {
        auto& name = s_state.seats[seat].guest.name;
        return name.empty() ? DefaultName(seat) : name;
    }
    static bool ReadGuestName(std::istream& is, int seat) {
        auto& name = s_state.seats[seat].guest.name;
        if (!ReadString(is, name)) return false;
        for (int i = 0; i < kMaxSeats; ++i)
            if (name == DefaultName(i)) name.clear();
        return true;
    }

    static void WriteSpeciesAndHud(std::ostream& os, const Person& person) {
        Write(os, (int8_t)person.species);
        auto& hud = person.hud;
        Write(os, hud.scale);
        Write(os, (int32_t)hud.area);
        Write(os, (uint8_t)hud.recolor);
        Write(os, hud.hue);
        Write(os, hud.strength);
        Write(os, (uint32_t)MCC::Hud::kElementCount);
        for (auto& element : hud.elements) {
            Write(os, element.x);
            Write(os, element.y);
            Write(os, element.scale);
            Write(os, (uint8_t)element.hidden);
        }
    }

    static void WriteArmor(std::ostream& os, const std::vector<int>& armor) {
        Write(os, (uint32_t)armor.size());
        for (int value : armor) Write(os, (int32_t)value);
    }

    static void WriteExtra(std::ostream& os) {
        Write(os, k_extraMagic);
        Write(os, k_extraVersion);
        Write(os, (uint8_t)MCC::Splitscreen::HotJoinChosen());
        Write(os, (uint32_t)kGameSeats);
        for (int i = 0; i < kGameSeats; ++i) WriteSpeciesAndHud(os, s_state.seats[i].guest);

        // The seats beyond them, and the first ones' controllers as they are. Not that they were taken: the next launch
        // starts with four at most, and the others join again.
        Write(os, (uint32_t)kMaxSeats);
        Write(os, (uint32_t)ArmorGameCount);
        for (int i = 0; i < kMaxSeats; ++i) {
            auto& seat = s_state.seats[i];
            auto& guest = seat.guest;
            Write(os, (int32_t)seat.pad);
            if (i < kGameSeats) continue;
            Write(os, (int32_t)guest.layout);
            Write(os, (int32_t)guest.look_speed);
            Write(os, (uint8_t)guest.inverted);
            Write(os, (int32_t)seat.team);
            Write(os, guest.colors);
            for (auto& armor : guest.armor) WriteArmor(os, armor);
            WriteString(os, GuestName(i));
            WriteSpeciesAndHud(os, guest);
        }
        Write(os, (uint8_t)MCC::Games::VoteAfter());
        for (int i = 0; i < kGameSeats; ++i)
            WriteString(os, s_state.seats[i].profile ? s_state.seats[i].profile->file : std::string());
        for (auto& seat : s_state.seats) WriteString(os, seat.guest.tag);
        Write(os, (uint8_t)MCC::Startup::SkipChosen());
    }

    // A finite number in range, else what it was.
    static bool ReadFloat(std::istream& is, float& out, float low, float high) {
        float v;
        if (!Read(is, v)) return false;
        if (v >= low && v <= high) out = v;
        return true;
    }

    static bool ReadSpeciesAndHud(std::istream& is, Person& person) {
        uint32_t elements;
        int32_t area;
        int8_t species;
        uint8_t recolor, hidden;
        MCC::Hud::PlayerHud hud;
        if (!Read(is, species) || !ReadFloat(is, hud.scale, 0.1f, 5.0f) || !Read(is, area) || !Read(is, recolor) ||
            !ReadFloat(is, hud.hue, 0.0f, 360.0f) || !ReadFloat(is, hud.strength, 0.0f, 1.0f) ||
            !Read(is, elements) || elements > (uint32_t)MCC::Hud::kElementCount) return false;
        hud.area = area >= 0 && area < MCC::Hud::kAreaCount ? area : 0;
        hud.recolor = recolor != 0;
        for (uint32_t e = 0; e < elements; ++e) {
            auto& element = hud.elements[e];
            if (!ReadFloat(is, element.x, -2.0f, 2.0f) || !ReadFloat(is, element.y, -2.0f, 2.0f) ||
                !ReadFloat(is, element.scale, 0.0f, 10.0f) || !Read(is, hidden)) return false;
            element.hidden = hidden != 0;
        }
        person.species = species < 0 ? -1 : species != 0;
        person.hud = hud;
        return true;
    }

    // Unchecked file data, made safe to index with.
    static void MakeSafe(Seat& seat) {
        if (seat.pad < 0 || seat.pad >= kMaxPads) seat.pad = kNoPad;
        seat.team = seat.team ? 1 : 0;
        for (int& color : seat.guest.colors) color = std::clamp(color, 0, CXboxColorMapping::kColorCount - 1);
    }

    static void ReadExtra(std::istream& is, std::string (&sitting)[kGameSeats]) {
        uint32_t magic, version, players, games;
        uint8_t flag;
        if (!Read(is, magic) || magic != k_extraMagic || !Read(is, version) || !Read(is, flag)) return;
        MCC::Splitscreen::RestoreHotJoin(flag != 0);
        if (!Read(is, players) || players > (uint32_t)kGameSeats) return;
        for (uint32_t i = 0; i < players; ++i)
            if (!ReadSpeciesAndHud(is, s_state.seats[i].guest)) return;

        if (version < 2 || !Read(is, players) || players > (uint32_t)kMaxSeats || !Read(is, games) ||
            games > 64) return;
        for (int i = 0; i < (int)players; ++i) {
            auto& seat = s_state.seats[i];
            auto& guest = seat.guest;
            if (!Read(is, seat.pad)) return;
            if (i >= kGameSeats) {
                if (!Read(is, guest.layout) || !Read(is, guest.look_speed) || !Read(is, flag) || !Read(is, seat.team) ||
                    !Read(is, guest.colors)) return;
                guest.inverted = flag != 0;
                MakeSafe(seat);
                for (uint32_t g = 0; g < games; ++g) {
                    std::vector<int> armor;
                    if (!ReadValues(is, armor)) return;
                    if (g < (uint32_t)ArmorGameCount) guest.armor[g] = std::move(armor);
                }
                if (!ReadGuestName(is, i) || !ReadSpeciesAndHud(is, guest)) return;
            }
            MakeSafe(seat);
        }
        if (version >= 3 && Read(is, flag)) MCC::Games::SetVoteAfter(flag != 0);
        if (version < 4) return;
        for (auto& file : sitting)
            if (!ReadString(is, file)) return;
        for (int i = 0; i < (int)players; ++i) {
            if (!ReadString(is, s_state.seats[i].guest.tag)) return;
            if (s_state.seats[i].guest.tag.size() > kLongestTag) s_state.seats[i].guest.tag.clear();
        }
        if (version >= 5 && Read(is, flag)) MCC::Startup::ChooseSkip(flag != 0);
    }

    // `version` 0 is a file from before the menus were united.
    static bool ReadMenuState(std::istream& is, MenuState& ms, uint32_t version) {
        uint8_t useKM = 0;
        const auto each = [&](auto read) {
            return std::all_of(ms.seats, ms.seats + kGameSeats, [&](Seat& seat) { return read(seat); });
        };
        uint8_t flag = 0;
        bool ok = Read(is, ms.playerCount) && Read(is, useKM) &&
                  each([&](Seat& seat) { return Read(is, seat.pad); }) &&
                  each([&](Seat& seat) { return Read(is, seat.guest.layout); }) &&
                  each([&](Seat& seat) { return Read(is, seat.guest.look_speed); }) &&
                  each([&](Seat& seat) { return Read(is, flag) && (seat.guest.inverted = flag != 0, true); }) &&
                  each([&](Seat& seat) { return Read(is, seat.team); }) &&
                  each([&](Seat& seat) { return Read(is, seat.guest.colors); });
        uint8_t guestsAsPlayer1 = 0;
        if (ok && version >= 3)
            ok = Read(is, guestsAsPlayer1);
        ms.guestsAsPlayer1 = guestsAsPlayer1 != 0;
        uint8_t useBlackBars = 0;
        if (ok && version >= 9)
            ok = Read(is, useBlackBars);
        ms.useBlackBars = version >= 9 ? useBlackBars != 0 : BlackBarsFromPatchConfig();
        // The count indexes the player profiles and per-player settings: kept in range even for a corrupt file.
        ms.playerCount = std::clamp(ms.playerCount, 1, kGameSeats);
        ms.useKM = useKM != 0;
        for (int i = 0; i < kGameSeats; ++i) {
            if (ms.seats[i].pad >= k_fileNoPad) ms.seats[i].pad = kNoPad;
            MakeSafe(ms.seats[i]);
        }
        return ok;
    }

    static void Load() {
        s_state = DefaultState();
        s_layouts.clear();
        s_characters.clear();
        std::string sitting[kGameSeats];

        std::ifstream ifs(FilePath(), std::ios::binary);
        if (!ifs && GetFileAttributesA(FilePath().c_str()) != INVALID_FILE_ATTRIBUTES) {
            s_unreadable = true;
            LOG_ERROR("MenuSettings: can't open {}, so menu settings won't be saved this session", FilePath());
        } else if (ifs) {
            LOG_INFO("MenuSettings: loading {}", FilePath());
        }
        uint32_t magic = 0, version = 0;
        if (ifs && Read(ifs, magic)) {
            if (magic != k_magic) {
                ifs.seekg(0);
                ReadMenuState(ifs, s_state, 0);
            } else if (Read(ifs, version) && ReadMenuState(ifs, s_state, version)) {
                uint32_t count, buttons;
                bool profilesRead = false;
                if (Read(ifs, count) && count <= k_maxEntries) {
                    uint32_t i = 0;
                    for (; i < count; ++i) {
                        ButtonLayout profile{{}, g_menuConfig.controllerProfiles[0]};
                        if (!ReadString(ifs, profile.name) || !Read(ifs, buttons) || buttons > k_maxEntries) break;
                        bool ok = true;
                        for (uint32_t b = 0; b < buttons && ok; ++b) {
                            int8_t button;
                            ok = Read(ifs, button);
                            if (ok && b < (uint32_t)k_layoutActionCount && button >= CGamepadMapping::None && button <= CGamepadMapping::Y)
                                LayoutButton(profile.buttons, (int)b) = (CGamepadMapping::eButton)button;
                        }
                        if (!ok) break;
                        if (version >= 7) {
                            int8_t builtin;
                            if (!Read(ifs, builtin)) break;
                            if (builtin >= 0 && builtin < MenuConfig::k_profileCount) profile.builtin = builtin;
                        } else {
                            // older files: a profile still under a built-in name is that profile
                            for (int b = 0; b < MenuConfig::k_profileCount; ++b)
                                if (profile.name == k_builtinLayoutNames[b]) profile.builtin = b;
                        }
                        s_layouts.push_back(std::move(profile));
                    }
                    profilesRead = i == count;
                }
                bool charactersRead = false;
                if (profilesRead && Read(ifs, count) && count <= k_maxEntries) {
                    uint32_t i = 0;
                    for (; i < count; ++i) {
                        Character character;
                        if (!ReadString(ifs, character.name) || !ReadValues(ifs, character.values) ||
                            (version >= 5 && !ReadString(ifs, character.playerName))) break;
                        if (version >= 8) {
                            int8_t game;
                            if (!Read(ifs, game)) break;
                            character.game = (game >= 0 && game < ArmorGameCount) ? game : ArmorReach;
                        } else {
                            // one armor set for every game: keep the game most of its items are from
                            auto split = SplitByGame(character.values);
                            int best = ArmorReach, best_count = -1;
                            for (int g = 0; g < ArmorGameCount; ++g) {
                                int count = 0;
                                for (int v = 0; v < k_serviceTagValue && v < (int)split[g].size(); ++v)
                                    count += split[g][v] >= 0;
                                if (count > best_count) { best = g; best_count = count; }
                            }
                            character.game = best;
                            character.values = split[best];
                        }
                        s_characters.push_back(std::move(character));
                    }
                    charactersRead = i == count;
                }
                bool armorRead = false;
                if (version >= 8 && charactersRead && Read(ifs, count) && count <= (uint32_t)kGameSeats) {
                    uint32_t games = 0;
                    bool ok = Read(ifs, games) && games <= 64;
                    for (uint32_t p = 0; p < count && ok; ++p)
                        for (uint32_t g = 0; g < games && ok; ++g) {
                            std::vector<int> armor;
                            ok = ReadValues(ifs, armor);
                            if (ok && g < (uint32_t)ArmorGameCount) s_state.seats[p].guest.armor[g] = std::move(armor);
                        }
                    armorRead = ok;
                } else if (version >= 4 && charactersRead && Read(ifs, count) && count <= (uint32_t)kGameSeats) {
                    // one armor set per player for every game: split it by the game each item is from
                    uint32_t p = 0;
                    for (; p < count; ++p) {
                        std::vector<int> armor;
                        if (!ReadValues(ifs, armor)) break;
                        auto split = SplitByGame(armor);
                        for (int g = 0; g < ArmorGameCount; ++g)
                            if (HasValues(split[g])) s_state.seats[p].guest.armor[g] = std::move(split[g]);
                    }
                    armorRead = p == count;
                }
                if (version >= 6 && armorRead && Read(ifs, count) && count <= (uint32_t)kGameSeats) {
                    uint32_t p = 0;
                    while (p < count && ReadGuestName(ifs, (int)p)) ++p;
                    if (p == count) ReadExtra(ifs, sitting);
                }
            }
        }

        // First run, or a file from before the menus were united: the six
        // built-in profiles (with any overrides from alpha_ring_menu.cfg)
        // become the starting custom profiles.
        if (s_layouts.empty())
            SeedLayouts();
        for (auto& seat : s_state.seats)
            if (seat.guest.layout < 0 || seat.guest.layout >= (int)s_layouts.size()) seat.guest.layout = 0;

        LoadProfiles(); // may add layouts
        for (int i = 0; i < s_state.playerCount && i < kGameSeats; ++i)
            for (auto& profile : People())
                if (!sitting[i].empty() && profile->file == sitting[i] && SeatOfProfile(*profile) < 0) {
                    s_state.seats[i].profile = profile.get();
                    s_state.seats[i].team_due = true;
                }
    }

    // Into a buffer of `size` characters; a name too long keeps what fit.
    static void FromUtf8(const std::string& text, wchar_t* out, int size) {
        if (MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, out, size) == 0)
            out[size - 1] = L'\0';
    }

    static void EnsureLoaded() {
        std::lock_guard lock(s_mutex);
        if (s_loaded) return;
        s_loaded = true;
        Load();
        PublishSeats();
    }

    void Initialize() {
        std::lock_guard lock(s_mutex);
        EnsureLoaded();

        // The saved player count, override and per-player controls have to be in
        // place before the first match is set up: H2A and Halo 4 take their player
        // list then, and a second player added once the match is running never
        // joins it (it ends at once, the player placing "-1th"). Only memory writes
        // here - teams and colors need the game engine, which doesn't exist yet,
        // and wait for game_setup.
        ApplySplitscreen(true);
        for (int i = 0; i < kMaxSeats; ++i) {
            ApplyController(i);
            ApplyPlayer(i);
        }
    }

    std::recursive_mutex& Mutex() { return s_mutex; }

    MenuState& State() {
        EnsureLoaded();
        return s_state;
    }

    std::vector<ButtonLayout>& Layouts() {
        EnsureLoaded();
        return s_layouts;
    }

    std::vector<Character>& Characters() {
        EnsureLoaded();
        return s_characters;
    }

    bool Save() {
        std::lock_guard lock(s_mutex);
        EnsureLoaded();
        SaveProfiles();
        if (s_unreadable)
            return false;

        // Written next to the file and moved over it, so a crash mid-write
        // can't leave a truncated file behind.
        const std::string& path = FilePath();
        std::string tmp = path + ".tmp";
        {
            std::ofstream ofs(tmp, std::ios::binary | std::ios::trunc);
            if (!ofs) {
                LOG_WARNING("MenuSettings: can't write {}", tmp);
                return false;
            }
            Write(ofs, k_magic);
            Write(ofs, k_version);
            WriteMenuState(ofs, s_state);

            Write(ofs, (uint32_t)s_layouts.size());
            for (auto& profile : s_layouts) {
                WriteString(ofs, profile.name);
                Write(ofs, (uint32_t)k_layoutActionCount);
                for (int b = 0; b < k_layoutActionCount; ++b)
                    Write(ofs, (int8_t)LayoutButton(profile.buttons, b));
                Write(ofs, (int8_t)profile.builtin);
            }

            Write(ofs, (uint32_t)s_characters.size());
            for (auto& character : s_characters) {
                WriteString(ofs, character.name);
                Write(ofs, (uint32_t)character.values.size());
                for (int value : character.values)
                    Write(ofs, (int32_t)value);
                WriteString(ofs, character.playerName);
                Write(ofs, (int8_t)character.game);
            }

            Write(ofs, (uint32_t)kGameSeats);
            Write(ofs, (uint32_t)ArmorGameCount);
            for (int i = 0; i < kGameSeats; ++i)
                for (auto& armor : s_state.seats[i].guest.armor) WriteArmor(ofs, armor);

            Write(ofs, (uint32_t)kGameSeats);
            for (int i = 0; i < kGameSeats; ++i)
                WriteString(ofs, GuestName(i));

            WriteExtra(ofs);

            if (!ofs.good()) return false;
        }
        if (!MoveFileExA(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            LOG_WARNING("MenuSettings: can't replace {} ({})", path, GetLastError());
            return false;
        }
        return true;
    }

    // ---------------------------------------------------------------- apply

    void ApplyLayout(int profileIndex, CGamepadMapping& mapping) {
        std::lock_guard lock(s_mutex);
        auto& profiles = Layouts();
        if (profileIndex < 0 || profileIndex >= (int)profiles.size())
            profileIndex = 0;

        // Also leaves Player Move Forward/Backward/Left/Right (H1A, actions 16-19)
        // unbound — movement is handled by the analog stick, not the D-Pad.
        for (auto& action : mapping.actions)
            action = CGamepadMapping::None;

        const ControllerProfileMapping& p = profiles[profileIndex].buttons;
        for (auto& binding : k_layoutBindings)
            mapping.actions[binding.action] = p.*binding.field;
    }

    bool IsLayoutAction(int action) {
        return std::any_of(std::begin(k_layoutBindings), std::end(k_layoutBindings),
                           [action](const auto& binding) { return binding.action == action; });
    }

    void ApplyController(int player) {
        std::lock_guard lock(s_mutex);
        if (auto profile = CGameManager::get_profile(player)) profile->controller_index = State().seats[player].pad;
    }

    void ApplyPlayer(int player) {
        std::lock_guard lock(s_mutex);
        auto profile = CGameManager::get_profile(player);
        if (!profile) return;
        auto& person = State().seats[player].person();
        Dress(player, profile->profile);
        ApplyLayout(person.layout, profile->mapping);
        FromUtf8(person.name.empty() ? DefaultName(player) : person.name, profile->name, (int)std::size(profile->name));
        MCC::Hud::SetSettings(player, person.hud);
    }

    void ApplyPlayers() {
        for (int i = 0; i < kMaxSeats; ++i) ApplyPlayer(i);
    }

    void SeatChanged(int player) {
        std::lock_guard lock(s_mutex);
        PublishSeats();
        // nothing left of who sat there before: MCC's own again, or at the menus empty, as before the first game
        if (MCC::IsInGame()) CGameManager::apply_profile(player);
        else if (auto profile = CGameManager::get_profile(player)) memset(&profile->profile, 0, sizeof(profile->profile));
        ApplyPlayer(player);
    }

    static void PublishSeats() {
        unsigned seats = 0;
        for (int i = 0; i < kMaxSeats; ++i)
            if (s_state.seats[i].profile) seats |= 1u << i;
        s_with_profile = seats;
    }

    bool HasProfile(int player) { return player >= 0 && player < kMaxSeats && (s_with_profile & (1u << player)); }

    bool SharesPlayerOne(int player) {
        auto setting = AlphaRing::Global::MCC::Splitscreen();
        return player > 0 && setting && setting->b_use_player0_profile && !HasProfile(player);
    }

    void ShareGuests(bool on) {
        State().guestsAsPlayer1 = on;
        AlphaRing::Global::MCC::Splitscreen()->b_use_player0_profile = on;
    }

    void SetHud(int player, const MCC::Hud::PlayerHud& hud) {
        std::lock_guard lock(s_mutex);
        if (player < 0 || player >= kMaxSeats) return;
        State().seats[player].person().hud = hud;
        MCC::Hud::SetSettings(player, hud);
    }

    void ApplyPlayerTeam(int player) {
        std::lock_guard lock(s_mutex);
        if (player >= kGameSeats) return; // the game doesn't know them: their module takes it from the settings (Extra.h)
        if (player >= State().playerCount) {
            MATCH_LOG("change_team player={} skipped: not in the match (player_count={})", player, State().playerCount);
            return;
        }
        auto engine = GameEngine();
        auto xuid = CGameManager::get_xuid(player);
        MATCH_LOG("change_team player={} xuid={:#x} team={}{}", player, (unsigned long long)xuid,
                  State().seats[player].team, (xuid && engine) ? "" : " (skipped: no xuid/engine)");
        if (xuid && engine)
            engine->change_team(xuid, State().seats[player].team);
    }

    void Dress(int player, CUserProfile& profile) {
        std::lock_guard lock(s_mutex);
        if (player < 0 || player >= kMaxSeats) return;
        auto& person = State().seats[player].person();
        profile.LookControlsInverted = profile.MouseLookControlsInverted = person.inverted;
        profile.VerticalLookSensitivity = profile.HorizontalLookSensitivity = (unsigned char)person.look_speed;

        auto* gg = GameGlobal();
        int game = gg ? static_cast<int>(gg->current_game) : static_cast<int>(CGameGlobal::Halo3);
        profile.PlayerModelPrimaryColorIndex   = CXboxColorMapping::GetColorIndex(person.colors[0], game);
        profile.PlayerModelSecondaryColorIndex = CXboxColorMapping::GetColorIndex(person.colors[1], game);
        profile.PlayerModelTertiaryColorIndex  = CXboxColorMapping::GetColorIndex(person.colors[2], game);
        profile.PlayerModelPrimaryColor        = CXboxColorMapping::GetColorItemIndex(person.colors[0], game);
        profile.PlayerModelSecondaryColor      = CXboxColorMapping::GetColorItemIndex(person.colors[1], game);
        profile.PlayerModelTertiaryColor       = CXboxColorMapping::GetColorItemIndex(person.colors[2], game);

        if (person.species >= 0) profile.UseEliteModel = person.species != 0;
        if (!person.tag.empty()) {
            // Halo CE has tags of three letters, and shows none at all for a longer one; Halo 2 and 3 cut it themselves
            int room = game == CGameGlobal::Halo1 ? 3 : k_serviceTagLength;
            for (int i = 0; i < k_serviceTagLength; ++i)
                profile.ServiceTag[i] = i < room && i < (int)person.tag.size() ? (wchar_t)person.tag[i] : L'\0';
        }
        ApplyArmor(player, profile); // a tag picked for one game's armor goes before theirs
    }

    void ApplySplitscreen(bool atGameStart) {
        std::lock_guard lock(s_mutex);
        auto p_setting = AlphaRing::Global::MCC::Splitscreen();
        if (!p_setting) return;
        auto& ms = State();
        // hot join brings players in through AlphaRing's split screen, a lone player 1 as the first of several
        // - unless they've no controller, when only MCC's own input has their keyboard and mouse
        bool controller = ms.useKM;
        for (int pad = 0; pad < kMaxPads && !controller; ++pad) {
            XINPUT_STATE state;
            controller = AlphaRing::Input::GetXInputGetState(pad, &state);
        }
        if (atGameStart)
            p_setting->b_override = ms.playerCount > 1 || (MCC::Splitscreen::HotJoinChosen() && controller);
        else if (ms.playerCount > 1)
            p_setting->b_override = true;
        for (int i = ms.playerCount; i < kMaxSeats; ++i) ms.seats[i].profile = nullptr; // the count was turned down
        PublishSeats();
        p_setting->player_count = (std::min)(ms.playerCount, kGameSeats);
        p_setting->b_player0_use_km = ms.useKM;
        p_setting->b_use_player0_profile = ms.guestsAsPlayer1;
        MCC::Splitscreen::ApplyBlackBars();
        MATCH_LOG("ApplySplitscreen(atGameStart={}): override={} player_count={} p1_km={} use_p1_profile={} "
                  "no_black_bars={}", atGameStart, p_setting->b_override, p_setting->player_count,
                  p_setting->b_player0_use_km, p_setting->b_use_player0_profile, ms.useBlackBars);
    }

    bool TeamChangeLeavesMatch() {
        auto* gg = GameGlobal();
        return gg && (gg->current_game == CGameGlobal::Halo4 || gg->current_game == CGameGlobal::GroundHog);
    }

    void ApplyAll(bool atGameStart) {
        std::lock_guard lock(s_mutex);
        for (int i = 0; i < kMaxSeats; ++i) ApplyController(i);
        ApplySplitscreen(atGameStart);
        ApplyPlayers();
        bool late = TeamChangeLeavesMatch();
        for (int i = 0; i < kMaxSeats; ++i) {
            if (!late) ApplyPlayerTeam(i);
            else MATCH_LOG("change_team player={} held back: Halo 4/H2A take it once the match is running", i);
        }
    }

    void TakeUsualTeams() {
        std::lock_guard lock(s_mutex);
        for (auto& seat : State().seats) {
            if (seat.team_due && seat.profile && seat.profile->person.usual_team >= 0) seat.team = seat.profile->person.usual_team;
            seat.team_due = false;
        }
    }

    // ---------------------------------------------------------------- button layouts

    const char* LayoutActionName(int action) {
        return (action >= 0 && action < k_layoutActionCount) ? k_layoutActions[action].name : "";
    }

    CGamepadMapping::eButton& LayoutButton(ControllerProfileMapping& buttons, int action) {
        return buttons.*(k_layoutActions[std::clamp(action, 0, k_layoutActionCount - 1)].field);
    }

    int AddLayout(const std::string& name, const ControllerProfileMapping& buttons) {
        std::lock_guard lock(s_mutex);
        auto& profiles = Layouts();
        profiles.push_back({name, buttons});
        return (int)profiles.size() - 1;
    }

    void DeleteLayout(int index) {
        std::lock_guard lock(s_mutex);
        auto& profiles = Layouts();
        if (index < 0 || index >= (int)profiles.size() || profiles.size() <= 1)
            return;
        profiles.erase(profiles.begin() + index);
        const auto move = [index](Person& person) {
            if (person.layout == index) person.layout = 0;
            else if (person.layout > index) --person.layout;
        };
        for (auto& seat : State().seats) move(seat.guest);
        for (auto& profile : People()) move(profile->person);
        ApplyPlayers();
    }

    void ResetLayout(int index) {
        std::lock_guard lock(s_mutex);
        auto& profiles = Layouts();
        if (index < 0 || index >= (int)profiles.size()) return;
        int builtin = profiles[index].builtin;
        profiles[index].buttons = g_menuConfig.controllerProfiles[builtin >= 0 ? builtin : 0];
        ReapplyLayout(index);
    }

    void ReapplyLayout(int index) {
        std::lock_guard lock(s_mutex);
        for (int i = 0; i < kMaxSeats; ++i)
            if (State().seats[i].person().layout == index) ApplyPlayer(i);
    }

    // ---------------------------------------------------------------- characters

    std::string CharacterName(std::string name) {
        if (name.size() > k_maxString - 16) name.resize(k_maxString - 16);
        return name + "'s Character";
    }

    const char* ArmorGameName(int game) {
        return (game >= 0 && game < ArmorGameCount) ? k_armorGameNames[game] : "";
    }

    int ArmorItemGame(int game) {
        return (game >= 0 && game < ArmorGameCount) ? k_armorItemGames[game] : CUserProfile::ItemOther;
    }

    int CurrentArmorGame() {
        auto* gg = GameGlobal();
        if (!gg) return -1;
        switch (gg->current_game) {
            case CGameGlobal::GroundHog: return ArmorHalo2A;
            case CGameGlobal::Halo3:     return ArmorHalo3;
            case CGameGlobal::HaloReach: return ArmorReach;
            case CGameGlobal::Halo4:     return ArmorHalo4;
            default:                     return -1;
        }
    }

    std::vector<int>& Armor(int player, int game) {
        std::lock_guard lock(s_mutex);
        EnsureLoaded();
        auto& armor = State().seats[std::clamp(player, 0, kMaxSeats - 1)].person().armor[std::clamp(game, 0, ArmorGameCount - 1)];
        if ((int)armor.size() < k_armorValueCount) {
            auto full = EmptyArmor();
            std::copy(armor.begin(), armor.end(), full.begin());
            armor = std::move(full);
        }
        return armor;
    }

    int ArmorValueIndex(int CUserProfile::* field) {
        for (int i = 0; i < (int)std::size(k_characterFields); ++i)
            if (k_characterFields[i].field == field) return i + 1;
        return -1;
    }

    int ArmorServiceTagIndex() { return k_serviceTagValue; }

    const char* ArmorValueName(int index) {
        return index > 0 && index < k_characterFieldCount ? k_characterFields[index - 1].name : nullptr;
    }

    bool HasArmor(int player, int game) {
        std::lock_guard lock(s_mutex);
        EnsureLoaded();
        return player >= 0 && player < kMaxSeats && game >= 0 && game < ArmorGameCount && HasValues(s_state.seats[player].person().armor[game]);
    }

    bool HasArmor(int player) {
        return HasArmor(player, CurrentArmorGame());
    }

    void ClearArmor(int player, int game) {
        std::lock_guard lock(s_mutex);
        EnsureLoaded();
        if (player >= 0 && player < kMaxSeats && game >= 0 && game < ArmorGameCount)
            s_state.seats[player].person().armor[game].clear();
    }

    void ApplyArmor(int player, CUserProfile& profile) {
        std::lock_guard lock(s_mutex);
        EnsureLoaded();
        int game = CurrentArmorGame();
        if (player < 0 || player >= kMaxSeats || game < 0)
            return;
        const auto& values = s_state.seats[player].person().armor[game];
        for (int v = 1; v < (int)values.size() && v < k_serviceTagValue; ++v) {
            if (values[v] < 0) continue;
            // never an item from another game, whatever the file holds
            if (IsItemValue(v) && ArmorGameOfItem(values[v]) != game) continue;
            profile.*(k_characterFields[v - 1].field) = values[v];
        }
        if ((int)values.size() >= k_armorValueCount && values[k_serviceTagValue] != 0)
            for (int i = 0; i < k_serviceTagLength; ++i)
                profile.ServiceTag[i] = (wchar_t)values[k_serviceTagValue + i];
    }

    int SaveCharacter(const std::string& name, int game, const std::vector<int>& armor, const std::string& playerName) {
        std::lock_guard lock(s_mutex);
        Character character{name, armor, playerName, game};

        auto& characters = Characters();
        for (int i = 0; i < (int)characters.size(); ++i) {
            if (characters[i].name == name && characters[i].game == game) {
                characters[i] = std::move(character);
                return i;
            }
        }
        characters.push_back(std::move(character));
        return (int)characters.size() - 1;
    }

    void LoadCharacter(int index, int player) {
        std::lock_guard lock(s_mutex);
        auto& characters = Characters();
        if (index < 0 || index >= (int)characters.size() || player < 0 || player >= kMaxSeats)
            return;
        const auto& character = characters[index];
        auto& armor = Armor(player, character.game);
        armor = EmptyArmor();
        std::copy_n(character.values.begin(), (std::min)(character.values.size(), armor.size()), armor.begin());
        auto& seat = State().seats[player];
        if (!character.playerName.empty() && !seat.profile) seat.guest.name = character.playerName; // a profile has its own
    }

    void DeleteCharacter(int index) {
        std::lock_guard lock(s_mutex);
        auto& characters = Characters();
        if (index >= 0 && index < (int)characters.size())
            characters.erase(characters.begin() + index);
    }
}
