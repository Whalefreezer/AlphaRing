#pragma once

#include "mcc/hud/Hud.h"
#include "mcc/splitscreen/Seats.h"

#include <string>
#include <vector>

// Who plays, and how each of them likes it (docs/PROFILES.md). Kept by MenuSettings, under its Mutex().
namespace AlphaRing::MenuSettings {
    // The games whose armor is kept, each separately: an item number means a different item in every game, so one
    // game's armor must never reach another (Reach armor in Halo 4 or H2A leaves player 2 unable to spawn, and Halo 4
    // ends the match).
    enum ArmorGame { ArmorHalo2A, ArmorHalo3, ArmorReach, ArmorHalo4, ArmorGameCount };

    // Everything that goes with a person, whatever seat and controller they have.
    struct Person {
        std::string name; // UTF-8; empty for most guests, who go by their seat
        std::string tag;  // up to four of A-Z and 0-9; empty: none
        int look_speed = 3;
        bool inverted = false;
        int layout = 0;   // in Layouts()
        int colors[3] = {};
        int usual_team = -1; // 0 red, 1 blue, -1 either
        int species = -1;    // 0 Spartan, 1 Elite, -1 as MCC's profile has it
        std::vector<int> armor[ArmorGameCount]; // in Character::values layout; empty = none
        MCC::Hud::PlayerHud hud;
    };

    // A person to keep, in a file of their own (Profiles.cpp).
    struct Profile {
        std::string file;    // its name, without the folder and .json
        Person person;
        long long used = 0;  // when it was last chosen, in Unix time
        std::string written; // what the file has
    };

    // A place to play: who's there is the profile's person, or without one a guest, whose settings stay by the seat.
    struct Seat {
        int pad = MCC::Splitscreen::kNoPad;
        int team = 0;
        bool team_due = false; // the profile's usual team is still to be taken, once no game runs
        Person guest;
        Profile* profile = nullptr; // never one another seat has; none on a seat nobody has taken

        Person& person() { return profile ? profile->person : guest; }
        const Person& person() const { return profile ? profile->person : guest; }
    };

    struct MenuState {
        int playerCount = 1; // up to kMaxSeats; the games are told of kGameSeats at most
        bool useKM = false;
        bool guestsAsPlayer1 = false; // guests take player 1's look and controls
        bool useBlackBars = true;     // remove black bars for top/bottom split screen ("Remove Black Bars")
        Seat seats[MCC::Splitscreen::kMaxSeats];
    };
}
