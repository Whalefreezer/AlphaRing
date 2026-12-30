#pragma once

// How many can play, and with how many controllers. Everything that keeps something for each player or controller
// sizes itself from these.
namespace MCC::Splitscreen {
    // The seats AlphaRing offers. The games have room for four local players each; those beyond them ("extra"
    // players) are kept by AlphaRing, where a game has a module for it (Extra.h; docs/EXTRA_PLAYERS.md lists them).
    constexpr int kMaxSeats = 9;
    constexpr int kGameSeats = 4;
    constexpr int kExtras = kMaxSeats - kGameSeats;

    // The controllers: XInput's four, and the further ones Steam has (input/SteamPads).
    constexpr int kMaxPads = 16;
    constexpr int kNoPad = -1;
}
