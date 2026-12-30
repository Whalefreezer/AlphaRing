#pragma once

#include "mcc/module/entry/haloreach/haloreach.h"

#include "mcc/splitscreen/Seats.h"

#include <cstddef>

// Halo: Reach with more players than the four it has room for: what is where in it, for blam/extra/Extra.h.
#define EXTRA_NAMESPACE HaloReach::Entry::Extra
#define EXTRA_NAME "Halo: Reach"
#define EXTRA_ENTRY HaloReachEntry
#define EXTRA_ENTRIES HaloReachEntrySet()

namespace EXTRA_NAMESPACE {
    enum Slot {
        SlotObjects = 0x10,    // data array; the objects at its +0x50
        SlotPlayers = 0x18,    // data array; the players at its +0x50
        SlotGame = 0x48,       // game globals: +0x10 the game type, +0x2D8 the players' options
        SlotTick = 0x70,       // which ticks' poses are the newest, and how far between them this frame is
        SlotTime = 0xA0,       // +0xC: ticks since the match began
        SlotControl = 0xD8,    // player control
        SlotJoined = 0x118,    // int: counts players who came
        SlotMapping = 0x158,   // who sits where
        SlotDirector = 0x188,
        SlotRumble = 0x2D8,
        SlotHints = 0x5B0,     // "out of ammo", "hold X to...", for each of the 16 players
        SlotHud = 0x5E8,
        SlotExposure = 0x610,
        SlotOrientations = 0x680,
        SlotObservers = 0x688, // the cameras
        SlotArms = 0x6A0,      // first person weapons
    };
    // Player effects (hit flash, shake) aren't among the blocks: here there is one for each of the 16 players.

    constexpr int kGameType = 0x10, kMultiplayer = 3; // where the game says which kind it is
    constexpr int kControlSize = 0x180, kControlUnit = 0x80;
    constexpr int kArmsSize = 0x53A8;     // a user's; +4 their unit
    constexpr int kArmsWeapon = 0x3C, kArmsHandSize = 0x2978; // ... and the weapon in each hand
    constexpr int kObserverSize = 0x410, kObserverCamera = 0x154;
    constexpr int kHudSize = 0x10D68;
    constexpr int kRumbleSize = 0x1D8;
    constexpr int kHints = 0x39C, kHintsSize = 0xC60, kHintsPlayer = 0x904;

    // How a player looks and who they are.
    struct Configuration {
        wchar_t name[16];
        long long id;
        unsigned char appearance[0x28]; // armour, colours, emblem, service tag
        unsigned char unknown[8];
        wchar_t name_too[16];
        signed char team, assigned_team;
        unsigned char unknown2[6];
    };
    static_assert(sizeof(Configuration) == 0x80 && offsetof(Configuration, team) == 0x78);
    constexpr int kPlayerArray = 0x50, kPlayerSize = 0x490, kPlayerConfiguration = 0x130;
    constexpr int kPlayerFlags = 4, kPlayerId = 8, kPlayerMachine = 0x14, kPlayerMachineSize = 6, kPlayerUnit = 0x28;

#pragma pack(push, 1)
    // The options a player is made from, one for each in the game's globals.
    constexpr int kOptions = 0x2D8;
    struct Options {
        bool here, guest;
        unsigned char unknown[6];
        signed char user;
        unsigned char pad[3];
        int controller;
        unsigned char machine[6];
        long long id;
        unsigned char pad2[2];
        Configuration configuration;
    };
#pragma pack(pop)
    static_assert(sizeof(Options) == 0xA0 && offsetof(Options, id) == 0x16 && offsetof(Options, configuration) == 0x20);

    constexpr int kActionSize = 0xA8;
    constexpr int kPreferencesSize = 0x7C, kPreferencesActions = 0x15, kActions = 0x49;

    struct Block { int slot, from, size; }; // of the part of the game state behind a slot
    inline constexpr Block kBlocks[] = {
        {SlotMapping, 0, 0xE8}, // first: Bank::Map
        {SlotControl, 0, 0x950},
        {SlotDirector, 0, 0x6F0},
        {SlotObservers, 0, 0x1050},
        {SlotArms, 0, 4 * kArmsSize},
        {SlotOrientations, 0, 0xF000},
        {SlotHud, 0, 4 * kHudSize},
        // HUD widgets, an array for each user: counts, then elements and bits; between them pointers to itself
        {0x6B8, 0x40, 0x10}, {0x6B8, 0x70, 0x1010},
        {0x6C0, 0x40, 0x10}, {0x6C0, 0x70, 0x1010},
        {0x6C8, 0x40, 0x10}, {0x6C8, 0x70, 0x1010},
        {0x6D0, 0x40, 0x10}, {0x6D0, 0x70, 0x1010},
        {SlotRumble, 0, 4 * kRumbleSize},
    };
}

#include "mcc/module/entry/blam/extra/Extra.h"
