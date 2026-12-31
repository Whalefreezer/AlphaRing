#define NOMINMAX
#include "PlayerRows.h"

#include "ProfilePage.h"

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
        constexpr const char* kNames[kTabs] = {"Profile", "Settings", "Armour", "HUD"};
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
            if (i != seat && ms.seats[i].team == ms.seats[seat].team) return false;
        return true;
    }

    void SwitchTeam(int seat) {
        auto& team = Settings::State().seats[seat].team;
        team = team ? 0 : 1;
        Settings::ApplyPlayerTeam(seat);
        MarkChanged(false);
    }

    std::vector<Row> Rows(int seat, int tab, bool in_view) {
        auto& ms = Settings::State();
        std::vector<Row> rows;
        auto& person = ms.seats[seat].person();
        bool shares = Settings::SharesPlayerOne(seat);
        if (tab == TabProfile) {
            rows = ProfilePage::Rows(seat);
        } else if (tab == TabSettings) {
            if (TeamsOffered()) rows.push_back({RowId::Team, "Team", TeamName(ms.seats[seat].team), true});
            if (shares) {
                rows.push_back({RowId::OwnSettings, "Same as player 1", "Use my own", false, 0, "A"});
            } else {
                auto& layouts = Settings::Layouts();
                int layout = std::clamp(person.layout, 0, (int)layouts.size() - 1);
                rows.push_back({RowId::LookSpeed, "Look speed", std::to_string(person.look_speed), true});
                rows.push_back({RowId::Inverted, "Inverted look", person.inverted ? "On" : "Off", true});
                rows.push_back({RowId::Layout, "Buttons", layouts[layout].name, true});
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
                int color = std::clamp(person.colors[c], 0, kColors - 1);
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
        auto& person = Settings::State().seats[seat].person();
        switch (row) {
            case RowId::LookSpeed: {
                int speed = std::clamp(person.look_speed + step, 1, kMaxLook);
                if (speed == person.look_speed) return false;
                person.look_speed = speed;
                break;
            }
            case RowId::Inverted:
                person.inverted = !person.inverted;
                break;
            case RowId::Layout:
                person.layout = Cycle(person.layout, step, (int)Settings::Layouts().size());
                break;
            case RowId::Species:
                Split::ToggleSeatSpecies(seat);
                MarkChanged(false); // read as the next game loads
                return true;
            case RowId::Primary:
            case RowId::Secondary:
            case RowId::Detail: {
                int& color = person.colors[(int)row - (int)RowId::Primary];
                color = Cycle(color, step, kColors);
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
                Settings::SetHud(seat, hud);
                MarkChanged(false); // drawn from the next frame
                return true;
            }
            default:
                return ProfilePage::Turn(seat, row, step);
        }
        Settings::ApplyPlayer(seat);
        MarkChanged(true);
        return true;
    }

    bool Press(int seat, RowId row) {
        switch (row) {
            case RowId::OwnSettings:
                Settings::ShareGuests(false);
                MarkChanged(true);
                return true;
            case RowId::Inverted:
            case RowId::Species:
                return Turn(seat, row, 1);
            case RowId::HudReset:
                Settings::SetHud(seat, MCC::Hud::PlayerHud());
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
