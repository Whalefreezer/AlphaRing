#pragma once

#include "Parts.h"
#include "PlayerRows.h"

// The profile blade of a player's own settings: who they are (mcc/settings/Profiles.cpp). Choosing a profile, making
// one, and its name and tag, written with a controller on a grid of letters.
namespace MCC::Guide::ProfilePage {
    void Reset(int seat); // it was opened, or left

    std::vector<Row> Rows(int seat);
    enum class Did { Nothing, Something, Chose }; // Chose: someone else plays there now
    Did Press(int seat, const Row& row, ULONGLONG now); // A
    bool Turn(int seat, RowId row, int step);           // left/right

    bool Typing(int seat);
    // Before anything else reads the controller: it was for this page - everything while typing, else B on the way back
    // out of a list - or Nothing.
    Did Input(int seat, Pad& pad);
    void Type(int seat, char c); // from a real keyboard
    void Draw(ImDrawList* dl, const Draw::Box& box, float text, int seat, bool card, ULONGLONG now); // the letters
}
