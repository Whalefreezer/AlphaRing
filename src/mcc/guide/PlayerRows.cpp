#define NOMINMAX
#include "PlayerRows.h"

#include "common.h"

#include "global/Global.h"
#include "mcc/CGameEngine.h"
#include "mcc/CGameGlobal.h"
#include "mcc/CGameManager.h"
#include "mcc/hud/Hud.h"
#include "mcc/mcc.h"
#include "mcc/settings/MenuSettings.h"
#include "mcc/splitscreen/Splitscreen.h"
#include "render/imgui/game/xbox/assets/colors.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace MCC::Guide {
    namespace Settings = AlphaRing::MenuSettings;
    namespace Split = MCC::Splitscreen;

    static constexpr int kColors = (int)std::size(k_colorNames), kHues = 12, kMaxLook = 10;

    static int Cycle(int value, int step, int count) { return ((value + step) % count + count) % count; }

    const char* TabName(int tab) {
        constexpr const char* kNames[kTabs] = {"Settings", "Armour", "HUD"};
        return kNames[tab];
    }

    bool TabShown(int tab) { return tab != TabHud || MCC::Hud::Supported(); }

    const char* TeamName(int team) { return team ? "Blue" : "Red"; }

    bool TeamsOffered() {
        if (!MCC::IsInGame()) return true;
        auto p_global = GameGlobal();
        return p_global && p_global->current_game != CGameGlobal::Halo3ODST && !Settings::TeamChangeLeavesMatch();
    }

    bool LastOfTeam(int seat) {
        if (!MCC::IsInGame()) return false;
        auto& ms = Settings::State();
        if (ms.playerCount <= 1) return false;
        for (int i = 0; i < ms.playerCount; ++i)
            if (i != seat && ms.teamIndex[i] == ms.teamIndex[seat]) return false;
        return true;
    }

    void SwitchTeam(int seat) {
        auto& team = Settings::State().teamIndex[seat];
        team = team ? 0 : 1;
        Settings::ApplyPlayerTeam(seat);
        MarkChanged(false);
    }

    // Players 2 and up take player 1's whole profile ("Same settings as player 1", the overlay's "Use player1's profile").
    static bool SharesPlayerOne(int seat) { return seat > 0 && Settings::State().usePlayer0Profile; }

    std::vector<Row> Rows(int seat, int tab, bool in_view) {
        auto& ms = Settings::State();
        std::vector<Row> rows;
        bool shares = SharesPlayerOne(seat);
        if (tab == TabSettings) {
            if (TeamsOffered()) rows.push_back({RowId::Team, "Team", TeamName(ms.teamIndex[seat]), true});
            if (shares) {
                rows.push_back({RowId::OwnSettings, "Same as player 1", "Use my own", false, 0, "A"});
            } else {
                auto& profiles = Settings::Profiles();
                int layout = std::clamp(ms.controllerProfile[seat], 0, (int)profiles.size() - 1);
                rows.push_back({RowId::LookSpeed, "Look speed", std::to_string(ms.sensitivity[seat]), true});
                rows.push_back({RowId::Inverted, "Inverted look", ms.invert[seat] ? "On" : "Off", true});
                rows.push_back({RowId::Layout, "Buttons", profiles[layout].name, true});
            }
            if (in_view) rows.push_back({RowId::AllPlayers, "All players", "Open", false, 0, "A"});
            if (Split::HowToLeave(seat) != Split::LeaveRule::OnlyPlayer)
                rows.push_back({RowId::Leave, "Leave game", "Hold", false, 0, "X"});
        } else if (tab == TabArmor) {
            if (shares) {
                rows.push_back({RowId::OwnSettings, "Same as player 1", "Use my own", false, 0, "A"});
                return rows;
            }
            constexpr const char* kParts[] = {"Main colour", "Second colour", "Detail"};
            for (int c = 0; c < 3; ++c) {
                int color = std::clamp(ms.playerColors[seat].colors[c], 0, kColors - 1);
                rows.push_back({(RowId)((int)RowId::Primary + c), kParts[c], k_colorNames[color], true, defaultColors[color]});
            }
            if (Split::SeatOwnsProfile(seat))
                rows.push_back({RowId::Species, "Next game as", Split::SeatElite(seat) ? "Elite" : "Spartan", true});
        } else if (MCC::Hud::Supported()) {
            auto hud = MCC::Hud::Settings(seat);
            rows.push_back({RowId::HudSize, "Size", std::to_string((int)std::lround(hud.scale * 100)) + "%", true});
            rows.push_back({RowId::HudArea, "Area", MCC::Hud::kAreaNames[hud.area], true});
            rows.push_back({RowId::HudColor, "Colour", hud.recolor ? "" : "Game's own", true,
                            hud.recolor ? (ImU32)ImColor::HSV(hud.hue / 360.0f, 0.75f, 1.0f) : 0});
            rows.push_back({RowId::HudReset, "Back to normal", "", false, 0, "A"});
        }
        return rows;
    }

    bool Turn(int seat, RowId row, int step) {
        auto& ms = Settings::State();
        switch (row) {
            case RowId::LookSpeed: {
                int speed = std::clamp(ms.sensitivity[seat] + step, 1, kMaxLook);
                if (speed == ms.sensitivity[seat]) return false;
                ms.sensitivity[seat] = speed;
                Settings::ApplyPlayerControls(seat);
                break;
            }
            case RowId::Inverted:
                ms.invert[seat] = !ms.invert[seat];
                Settings::ApplyPlayerControls(seat);
                break;
            case RowId::Layout:
                ms.controllerProfile[seat] = Cycle(ms.controllerProfile[seat], step, (int)Settings::Profiles().size());
                Settings::ApplyPlayerMapping(seat);
                break;
            case RowId::Species:
                Split::ToggleSeatSpecies(seat);
                MarkChanged(false); // read as the next game loads
                return true;
            case RowId::Primary:
            case RowId::Secondary:
            case RowId::Detail: {
                int& color = ms.playerColors[seat].colors[(int)row - (int)RowId::Primary];
                color = Cycle(color, step, kColors);
                Settings::ApplyPlayerColors(seat);
                break;
            }
            case RowId::HudSize:
            case RowId::HudArea:
            case RowId::HudColor: {
                auto hud = MCC::Hud::Settings(seat);
                if (row == RowId::HudSize) {
                    hud.scale = std::clamp(std::round(hud.scale * 10.0f + step) / 10.0f, 0.5f, 2.0f);
                } else if (row == RowId::HudArea) {
                    hud.area = Cycle(hud.area, step, MCC::Hud::kAreaCount);
                } else { // off, then a hue
                    int hue = hud.recolor ? (int)std::lround(hud.hue / 30.0f) % kHues : -1;
                    hue = Cycle(hue + 1, step, kHues + 1) - 1;
                    hud.recolor = hue >= 0;
                    if (hue >= 0) hud.hue = hue * 30.0f;
                }
                MCC::Hud::SetSettings(seat, hud);
                MarkChanged(false); // drawn from the next frame
                return true;
            }
            default:
                return false;
        }
        MarkChanged(true);
        return true;
    }

    bool Press(int seat, RowId row) {
        switch (row) {
            case RowId::OwnSettings:
                Settings::State().usePlayer0Profile = false;
                AlphaRing::Global::MCC::Splitscreen()->b_use_player0_profile = false;
                MarkChanged(true);
                return true;
            case RowId::Inverted:
            case RowId::Species:
                return Turn(seat, row, 1);
            case RowId::HudReset:
                MCC::Hud::SetSettings(seat, MCC::Hud::PlayerHud());
                MarkChanged(false);
                return true;
            default:
                return false;
        }
    }

    static bool s_save = false, s_reload = false;
    static ULONGLONG s_changed_at = 0;

    void MarkChanged(bool reload) {
        s_save = true;
        s_reload = s_reload || reload;
        s_changed_at = GetTickCount64();
    }

    void ApplyChanges(bool now) {
        if (!s_save || (!now && GetTickCount64() - s_changed_at < 250)) return;
        // a game still loading reads the profiles itself as it starts, and some break on a reload before that
        if (s_reload && MCC::IsInGame() && CGameManager::running())
            if (auto* engine = GameEngine()) engine->load_setting();
        Settings::Save();
        s_save = s_reload = false;
    }
}
