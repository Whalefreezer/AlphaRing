#pragma once

#include "imgui.h"

#include <string>
#include <vector>

// A player's own settings as rows, for the personal blade and for their seat on the Players screen.
namespace MCC::Guide {
    enum Tab { TabProfile, TabSettings, TabArmor, TabHud, kTabs };
    const char* TabName(int tab);
    bool TabShown(int tab);

    enum class RowId {
        OwnSettings, Team, LookSpeed, Inverted, Layout, Leave, AllPlayers,
        Species, Primary, Secondary, Detail,
        HudArea, HudSize, HudColor, HudReset,
        Person, NewProfile, Name, Tag, UsualTeam, ChooseProfile, Guest, DeleteProfile, // ProfilePage's
    };

    struct Row {
        RowId id;
        std::string label, value;
        bool turns = false;    // left/right change it
        ImU32 swatch = 0;      // a colour beside the value
        std::string button;    // drawn after the value: what acts on it
        void* person = nullptr; // the profile the row is, its name the label
    };

    // `in_view`: for the personal blade, which can also open the Players screen.
    std::vector<Row> Rows(int seat, int tab, bool in_view);

    // Left/right on a row, and A on one: true if something changed.
    bool Turn(int seat, RowId row, int step);
    bool Press(int seat, RowId row);

    // Team changes: offered now, and whether `seat` leaving theirs empties it in a running game.
    bool TeamsOffered();
    bool LastOfTeam(int seat);
    void SwitchTeam(int seat);
    const char* TeamName(int team);

    // Puts what changed into the running game and saves it, once changes have stopped for a moment.
    void MarkChanged(bool reload);
    void ApplyChanges(bool now);
}
