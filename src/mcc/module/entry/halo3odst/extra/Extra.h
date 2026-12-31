#pragma once

#include "mcc/module/entry/halo3odst/halo3odst.h"

#include "mcc/splitscreen/Seats.h"

// ODST's Firefight with more players than the four it has room for: what is where in it, for blam/extra/Extra.h. It's
// Halo 3's engine (halo3/extra), with other numbers.
#define EXTRA_NAMESPACE Halo3ODST::Entry::Extra
#define EXTRA_NAME "ODST"
#define EXTRA_ENTRY Halo3ODSTEntry
#define EXTRA_ENTRIES Halo3ODSTEntrySet()
// Firefight is of the campaign's game type, with a mark of its own. As the game asks it itself, at 0x10AD98.
#define EXTRA_IS_MATCH(game) ((game)[0x10] == 1 && (game)[0x173])

namespace EXTRA_NAMESPACE {
    enum Slot {
        SlotPlayers = 0x10,    // data array; the players at its +0x48
        SlotLives = 0x28,      // the match's: +0xE1A4 how many lives the team has left
        SlotGame = 0x40,       // game globals: +0x10 the game type, +0x200 the players' options
        SlotTick = 0x78,       // which ticks' poses are the newest, and how far between them this frame is
        SlotTime = 0xC8,       // +0xC: ticks since the match began
        SlotControl = 0xD8,    // player control
        SlotEffects = 0xE8,    // player effects
        SlotHud = 0x100,
        SlotMapping = 0x108,   // who sits where
        SlotDirector = 0x190,
        SlotRumble = 0x2B0,
        SlotVision = 0x430,    // the visor's outlines (only on the thread that draws)
        SlotExposure = 0x548,
        SlotOrientations = 0x590,
        SlotArms = 0x598,      // first person weapons
        SlotObservers = 0x5A8, // the cameras
    };
    constexpr int kInTick = 0x618;        // not a pointer: a byte, set while a tick runs
    constexpr int kControlSize = 0x2C0, kControlUnit = 0xC0;
    constexpr int kArmsSize = 0x4F38;     // a user's; +4 their unit
    constexpr int kArmsWeapon = 0x3C, kArmsHandSize = 0x2740; // ... and the weapon in each hand
    constexpr int kObserverSize = 0x3D0, kObserverCamera = 0x11C;
    constexpr int kHudSize = 0x3B88;
    constexpr int kRumbleSize = 0x98;
    constexpr int kVisionSize = 4 * 0x34;

    constexpr int kPlayerArray = 0x48, kPlayerSize = 0x418, kPlayerConfiguration = 0x58;
    constexpr int kPlayerFlags = 4, kPlayerId = 8, kPlayerMachine = 0x14, kPlayerMachineSize = 6, kPlayerUnit = 0x28;

    struct Appearance { unsigned char data[0x20]; };
    struct Configuration {
        wchar_t name[16];
        Appearance appearance;
        long long id;
        unsigned char unknown[0x10];
        wchar_t host_name[16];
        int team, assigned_team; // Firefight has one team
    };
    static_assert(sizeof(Configuration) == 0x80 && offsetof(Configuration, id) == 0x40 && offsetof(Configuration, team) == 0x78);

    // The options a player is made from, one for each in the game's globals.
    constexpr int kOptions = 0x200;
    struct Options {
        short unknown;
        short user;
        int controller;
        unsigned char machine[8];
        long long id;
        Configuration configuration;
    };
    static_assert(sizeof(Options) == 0x98 && offsetof(Options, id) == 0x10 && offsetof(Options, configuration) == 0x18);

    constexpr int kActionSize = 0x240;
    constexpr int kPreferencesSize = 0x238, kPreferencesActions = 0x18, kActions = 0x47;

    struct Block { int slot, from, size; }; // of the part of the game state behind a slot
    inline constexpr Block kBlocks[] = {
        {SlotMapping, 0, 0xE8}, // first: Bank::Map
        {SlotControl, 0, 0x1640},
        {SlotDirector, 0, 0x640},
        {SlotObservers, 0, 0xF50},
        {SlotArms, 0, 4 * kArmsSize},
        {SlotOrientations, 0, 0x12C00},
        {SlotHud, 0, 4 * kHudSize},
        // HUD widgets, an array for each user: counts, then elements and bits; between them pointers to itself
        {0x4A0, 0x38, 0x10}, {0x4A0, 0x60, 0xC10},
        {0x4A8, 0x38, 0x10}, {0x4A8, 0x60, 0xC10},
        {0x4B0, 0x38, 0x10}, {0x4B0, 0x60, 0xC10},
        {0x4B8, 0x38, 0x10}, {0x4B8, 0x60, 0xC10},
        {SlotEffects, 0, 0x330},
        {SlotRumble, 0, 4 * kRumbleSize},
        {0x118, 0, 0x16E8}, // hints on how to play
        {0x1D0, 0, 0x100},  // the map in their hand
    };
}

#include "mcc/module/entry/blam/extra/Extra.h"
