#pragma once

// Only in a build for testing (-DALPHARING_TEST=ON): controllers that aren't there. A script shares a file with the game
// (alpha_ring_test.bin beside the DLL), presses their buttons in it, and reads back what the game did. Without the file
// a test build plays like any other.
#ifdef ALPHARING_TEST

#include <Windows.h>
#include <Xinput.h>

#include "mcc/splitscreen/Seats.h"

namespace AlphaRing::Input::TestPads {
    struct Shared {
        unsigned magic; // 'ART1' once the game has the file
        unsigned pads;  // connected, a bit each; kReal: leave the controllers alone, only tell what the game did
        XINPUT_GAMEPAD pad[MCC::Splitscreen::kMaxPads];
        // +0xC8, written by the game's module (entry/*/extra):
        int seats, extras;        // views drawn: the game's own, and beyond them
        long long frames, ticks;  // drawn so far; the last one's time, in performance counts
        long long extra_ticks;    // ... of which for the extra views
        long long frequency;
        long long module, tls;    // the game's DLL, and the drawing thread's game data
        // +0x100: what the simulation was last told each player does, or the beginning of it
        unsigned char action[16][0x88];
        XINPUT_VIBRATION rumble[MCC::Splitscreen::kMaxPads]; // +0x980: what each controller was last told

        void Actions(const unsigned char* actions, int size); // the 16 players'
        // After the last view: a frame is drawn. start: when the extra ones began.
        void Drew(int seats, int extras, long long start, long long module, const void* tls);
    };

    constexpr unsigned kReal = 1u << 31;
    Shared* Get(); // null without the file
    bool Plays();  // it stands in for the controllers
    DWORD Read(DWORD pad, XINPUT_STATE* state);
}

#endif
