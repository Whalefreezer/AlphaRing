#pragma once

// Experiments toward more than four players (docs/EIGHT_PLAYERS.md). Compiled in only with -DALPHARING_LAB=ON; a
// normal build has none of it. A file shared with a script outside the game (ALPHARING_LAB names it, else
// alpha_ring_lab.bin beside the DLL) stands in for the controllers, so nothing has to be plugged in, and holds the
// switches and the measurements.
#ifdef ALPHARING_LAB

#include <Windows.h>
#include <Xinput.h>

namespace Lab {
    constexpr int kPads = 16, kExtras = 5;

    struct Shared {
        unsigned magic;          // 'LAB1' once the game has it
        unsigned pads;           // connected, a bit each
        XINPUT_GAMEPAD pad[kPads];
        // +0xC8: switches
        int extras;              // views drawn beyond the game's own
        int grid;                // 1: views on a 3x3 grid
        int same;                // 1: extra views use player 1's camera unchanged
        int flags;
        float yaw;               // between extra cameras, radians
        float back;              // how far they are pulled back
        int bodies;              // players to have beyond the game's four seats
        int spare[9];
        // +0x108: measurements
        long long frames;        // drawn
        long long ticks;         // of the last frame, start to start
        long long extra_ticks;   // spent on the CPU in extra views, last frame
        long long frequency;
        long long module;        // halo3.dll
        long long tls;           // the render thread's game data
        long long log[32];       // +0x138
        // +0x238: what the simulation was last told each player does (player_action_definition)
        unsigned char action[16][0x88];
    };

    // A player beyond the four seats: where they look, and where their eyes are.
    struct Body {
        bool here;
        float yaw, pitch;
        float eye[3];
    };
    extern Body g_bodies[4];

    Shared* Get(); // null without the file

    DWORD WINAPI GetState(DWORD pad, XINPUT_STATE* state) noexcept;
}

#endif
