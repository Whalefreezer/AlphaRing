#pragma once

#include "Parts.h"

// The Games blade (mcc/games): the list of community games, a vote on the next one, the wait while one starts, and how
// it went. Guide.cpp has the screen it's a page of.
namespace MCC::Guide::GamesPage {
    enum class Wants { Nothing, Open, Close };
    Wants Update(ULONGLONG now, bool shown); // each frame
    bool Busy(); // a game is starting: the page can't be left but by calling it off

    enum class Did { Nothing, Something, Close };
    Did Input(int pad_index, int seat, Pad& pad, ULONGLONG now); // Nothing: the screen's own buttons are free to act

    std::string Title();
    std::string Help(ULONGLONG now);
    Buttons Hints(ULONGLONG now);
    void Render(ImDrawList* dl, const Draw::Box& page, float u, ULONGLONG now);
}
