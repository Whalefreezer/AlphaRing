#pragma once

// Experiments toward more than four players (docs/EIGHT_PLAYERS.md). Compiled in only with -DALPHARING_LAB=ON; a
// normal build has none of it. A file shared with a script outside the game (ALPHARING_LAB names it, else
// alpha_ring_lab.bin beside the DLL) stands in for the controllers, so nothing has to be plugged in, and holds the
// switches and the measurements. Without the file it is for trying by hand, in a Halo 3 match: LB+RB and D-pad up adds
// a player beyond the seats, LB+RB and D-pad right moves the controller on to the next player.
#ifdef ALPHARING_LAB

#include <Windows.h>
#include <Xinput.h>

namespace Lab {
    constexpr int kPads = 16, kPlayers = 9, kExtras = 8; // on a grid of 3x3; the most beyond the seats

    struct Shared {
        unsigned magic;          // 'LAB1' once the game has it
        unsigned pads;           // connected, a bit each
        XINPUT_GAMEPAD pad[kPads];
        // +0xC8: switches
        int extras;              // views drawn beyond the game's own
        int grid;                // views on a grid this many wide (1: 3)
        int same;                // 1: extra views use player 1's camera unchanged
        int flags;               // 1: the file's controllers act like real ones, as when trying by hand
        float yaw;               // between extra cameras, radians
        float back;              // how far they are pulled back
        int bodies;              // players to have beyond the game's four seats
        int seats;               // views of the game's own
        unsigned seen;           // tick count when a frame was last drawn
        int off;                 // 1: extra views share the renderer's memory with players 1-4 (they flicker)
        int skip;                // every so many frames, act as if the second bank weren't there
        int deaf;                // 1: only players 1-4 hear, as in the game
        int wasteful;            // 1: shader constants are sent again when they haven't changed, as in the game
        int together;            // 1: player 2 hears from where player 1 is (to measure the extras' ears)
        int spare[2];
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

    struct Body { bool here; }; // a player beyond the four seats
    extern Body g_bodies[kExtras];

    Shared* Get();
    bool ByHand();
    void NewMatch();
    bool Lent(int pad); // a seat without a controller of its own, which one has moved to

    inline int Columns(const Shared& lab) { return lab.grid == 1 ? 3 : lab.grid; }

    // In place of the game's own dividers, while there is a grid. fill: void (short {top, left, bottom, right}[4], argb)
    bool PaintGrid(void (*fill)(short*, unsigned), int width, int height);

    using GetState_t = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
    void SetReal(GetState_t get_state);
    DWORD WINAPI GetState(DWORD pad, XINPUT_STATE* state) noexcept;
}

#endif
