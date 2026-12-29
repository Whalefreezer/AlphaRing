#pragma once

#include "Lab.h"

#ifdef ALPHARING_LAB

// Halo 3 keeps what belongs to a local player (control, camera, arms, HUD, and which player sits in which of the four
// seats) in blocks of four in its game state. A second bank of those blocks holds players five to eight. The game's own
// code runs again with that bank in place of the first, and never knows. The game state exists twice, for the thread
// that runs the game and for the one that draws, so each can be swapped without the other seeing it.
namespace Lab::Banks {
    constexpr int kSeats = 4;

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

    // For the thread that draws: the second bank that belongs to the state it is drawing. False if there is none.
    bool Drawn(unsigned char* tls, Bank& bank);
}

#endif
