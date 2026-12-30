#pragma once

#include "Seats.h"

struct ImVec4;

namespace MCC::Splitscreen {
    // Where `player`'s view is on screen (x, y, width, height) with `count` players: as the games' split-screen
    // tables lay them out for up to four, on a grid kGridColumns wide for more.
    constexpr int kGridColumns = 3;
    static_assert(kGridColumns * kGridColumns >= kMaxSeats);
    ImVec4 ViewRect(int player, int count, float width, float height, bool left_right);

    // `player`'s view in the running game, its layout choices included.
    ImVec4 PlayerViewRect(int player, int count);
}
