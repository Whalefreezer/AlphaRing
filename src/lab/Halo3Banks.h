#pragma once

#include "Lab.h"

#ifdef ALPHARING_LAB

// Halo 3 keeps what belongs to a local player (control, camera, arms, HUD, and which player sits in which of the four
// seats) in blocks of four in its game state. Further banks of those blocks hold the players beyond the seats. The game's
// own code runs again with such a bank in place of its own, and never knows. The game state exists twice, for the thread
// that runs the game and for the one that draws, so each can be swapped without the other seeing it.
namespace Lab::Banks {
    constexpr int kSeats = 4, kBanks = Lab::kExtras / kSeats;

    struct Block { int slot, from, size; }; // a pointer in the thread's game data, and the part behind it
    inline constexpr Block kBlocks[] = {
        {0x110, 0, 0xE8},                  // player mapping: first, see kMapping
        {0x0C0, 0, 0x710},                 // player control
        {0x188, 0, 0x640},                 // director
        {0x578, 0, 0xF50},                 // observer (the cameras)
        {0x568, 0, 0x90C0},                // first person weapons
        {0x560, 0, 0x8000},                // ... orientations
        {0x0F0, 0, 0xA320},                // HUD
        {0x458, 0x38, 0x10}, {0x458, 0x60, 0xC10}, // HUD widgets, an array for each user: counts, then elements and bits;
        {0x460, 0x38, 0x10}, {0x460, 0x60, 0xC10}, // between them pointers to itself
        {0x468, 0x38, 0x10}, {0x468, 0x60, 0xC10},
        {0x470, 0x38, 0x10}, {0x470, 0x60, 0xC10},
        {0x100, 0, 0x2C4},                 // player effects
    };
    constexpr int kSize = 0x25000;
    struct Bank { alignas(16) unsigned char data[kSize]; };

    unsigned char* GameData(__int64 module); // the calling thread's

    void Save(unsigned char* tls, Bank& bank);
    void Load(unsigned char* tls, const Bank& bank);

    // For the thread that draws: the banks that belong to the state it is drawing. False if there are none.
    bool Drawn(unsigned char* tls, Bank (&banks)[kBanks]);

    // Whose bank is in place, for the calling thread: -1 the game's own.
    extern thread_local int t_bank;
}

// What the players beyond the seats hear (Halo3Sound.cpp).
namespace Lab::Sound {
    void Frame(__int64 module);                                        // once a frame, before the others
    void Listen(__int64 module, int extra, const unsigned char* observer); // observer: null if there's nobody
}

#endif
