#pragma once

#include <string>

#include "mcc/splitscreen/Seats.h"

struct PlayerColor {
    int colors[3];
};

struct MenuState {
    int playerCount; // up to kMaxSeats; the games are told of kGameSeats at most
    bool useKM;
    int controllerIndex[MCC::Splitscreen::kMaxSeats]; // kNoPad: none
    int controllerProfile[MCC::Splitscreen::kMaxSeats];
    int sensitivity[MCC::Splitscreen::kMaxSeats];
    bool invert[MCC::Splitscreen::kMaxSeats];
    int teamIndex[MCC::Splitscreen::kMaxSeats];
    PlayerColor playerColors[MCC::Splitscreen::kMaxSeats];
    bool usePlayer0Profile; // everyone else uses player 1's profile ("Use Player 1's Armor")
    bool useBlackBars; // remove black bars for top/bottom split screen ("Remove Black Bars")
};
