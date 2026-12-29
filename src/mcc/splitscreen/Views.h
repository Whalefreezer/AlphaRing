#pragma once

struct ImVec4;

namespace MCC::Splitscreen {
    // The most players a game can hold today: its view tables have four slots, and so does XInput. Menus lay
    // themselves out from it (and from the player count), so raising it is the engine hooks' job, not theirs.
    constexpr int kMaxSeats = 4;
    constexpr int kMaxPads = 4; // XUSER_MAX_COUNT

    // Where `player`'s view is on screen (x, y, width, height) with `count` players: as the games' split-screen
    // tables lay them out for up to four, on a 3x3 grid for more.
    ImVec4 ViewRect(int player, int count, float width, float height, bool left_right);

    // `player`'s view in the running game, its layout choices included.
    ImVec4 PlayerViewRect(int player, int count);
}
