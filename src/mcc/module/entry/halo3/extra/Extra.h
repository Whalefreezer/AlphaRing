#pragma once

#include "mcc/module/entry/halo3/halo3.h"

#include "mcc/splitscreen/Seats.h"

// Halo 3 with more players than the four it has room for: what is where in it, for blam/extra/Extra.h.
#define EXTRA_NAMESPACE Halo3::Entry::Extra
#define EXTRA_NAME "Halo 3"
#define EXTRA_ENTRY Halo3Entry
#define EXTRA_ENTRIES Halo3EntrySet()

namespace EXTRA_NAMESPACE {
    enum Slot {
        SlotPlayers = 0x10,    // data array; the players at its +0x48
        SlotGame = 0x48,       // game globals: +0x10 the game type, +0x200 the players' options
        SlotTick = 0x88,       // which ticks' poses are the newest, and how far between them this frame is
        SlotControl = 0xC0,    // player control
        SlotTime = 0xC8,       // +0xC: ticks since the match began
        SlotHud = 0xF0,
        SlotEffects = 0x100,   // player effects
        SlotMapping = 0x110,   // who sits where
        SlotDirector = 0x188,
        SlotRumble = 0x2B0,
        SlotExposure = 0x510,
        SlotOrientations = 0x560,
        SlotArms = 0x568,      // first person weapons
        SlotObservers = 0x578, // the cameras
    };
    constexpr int kInTick = 0x5D8;        // not a pointer: a byte, set while a tick runs
    constexpr int kGameType = 0x10, kMultiplayer = 2; // where the game says which kind it is
    constexpr int kControlSize = 0x110, kControlUnit = 0xC0;
    constexpr int kArmsSize = 0x2430;     // a user's; +4 their unit
    constexpr int kArmsWeapon = 0x3C, kArmsHandSize = 0x11BC; // ... and the weapon in each hand
    constexpr int kObserverSize = 0x3D0, kObserverCamera = 0x11C;
    constexpr int kHudSize = 0x28C8;
    constexpr int kRumbleSize = 0x98;

    constexpr int kPlayerArray = 0x48, kPlayerSize = 0x2F8, kPlayerConfiguration = 0x58; // lib/game/src/halo3/game/players.h
    constexpr int kPlayerFlags = 4, kPlayerId = 8, kPlayerMachine = 0x14, kPlayerMachineSize = 6, kPlayerUnit = 0x28;
    using Configuration = c_player_configuration;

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
    static_assert(sizeof(Options) == 0xB8 && offsetof(Options, id) == 0x10 && offsetof(Options, configuration) == 0x18);

    constexpr int kActionSize = 0x88;
    constexpr int kPreferencesSize = 0x21C, kPreferencesActions = 0x18, kActions = 0x43;

    struct Block { int slot, from, size; }; // of the part of the game state behind a slot
    inline constexpr Block kBlocks[] = {
        {SlotMapping, 0, 0xE8}, // first: Bank::Map
        {SlotControl, 0, 0x710},
        {SlotDirector, 0, 0x640},
        {SlotObservers, 0, 0xF50},
        {SlotArms, 0, 0x90C0},
        {SlotOrientations, 0, 0x8000},
        {SlotHud, 0, 0xA320},
        // HUD widgets, an array for each user: counts, then elements and bits; between them pointers to itself
        {0x458, 0x38, 0x10}, {0x458, 0x60, 0xC10},
        {0x460, 0x38, 0x10}, {0x460, 0x60, 0xC10},
        {0x468, 0x38, 0x10}, {0x468, 0x60, 0xC10},
        {0x470, 0x38, 0x10}, {0x470, 0x60, 0xC10},
        {SlotEffects, 0, 0x2C4},
        {SlotRumble, 0, 4 * kRumbleSize},
    };
}

#include "mcc/module/entry/blam/extra/Extra.h"
