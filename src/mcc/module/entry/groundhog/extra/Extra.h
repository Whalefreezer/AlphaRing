#pragma once

#include "mcc/module/entry/groundhog/groundhog.h"

#include "mcc/splitscreen/Seats.h"

#include <cstddef>

// Halo 2 Anniversary's multiplayer with more players than the four it has room for: what is where in it, for
// blam/extra/Extra.h and blam/extra4 (it is Halo 4's engine, a little on).
#define EXTRA_NAMESPACE GroundHog::Entry::Extra
#define EXTRA_NAME "Halo 2 Anniversary MP"
#define EXTRA_ENTRY GroundHogSplitscreenEntry
#define EXTRA_ENTRIES GroundHogSplitscreenEntrySet()
#define AT(NAME) OFFSET_GROUNDHOG_##NAME
#define EXTRA_VIEW_ONTO_SCREEN // the renderer has a function for it

namespace EXTRA_NAMESPACE {
    enum Slot {
        SlotPlayers = 0x8,     // data array; the players at its +0x50
        SlotObjects = 0x18,    // data array; the objects at its +0x50
        SlotGame = 0x40,       // game globals: +0x1C the game type, +0x2BAD0 the players' options
        SlotTick = 0x78,       // which ticks' poses are the newest, and how far between them this frame is
        SlotTime = 0x90,       // +0xC: ticks since the match began
        SlotControl = 0xB8,    // player control
        SlotMapping = 0x138,   // who sits where
        SlotDirector = 0x150,
        SlotRumble = 0x310,
        SlotExposure = 0x5E8,
        SlotOrientations = 0x678,
        SlotObservers = 0x680, // the cameras
        SlotArms = 0x6A0,      // first person weapons
    };
    // Player effects (hit flash, shake) aren't among the blocks: here there is one for each of the 16 players.

    constexpr int kGameType = 0x1C, kMultiplayer = 5; // where the game says which kind it is
    constexpr int kControlSize = 0x200, kControlUnit = 0x120;
    constexpr int kArmsSize = 0x5F48;     // a user's; +4 their unit
    constexpr int kArmsWeapon = 0x6C, kArmsHandSize = 0x2EC8; // ... and the weapon in each hand
    constexpr int kObserverSize = 0x428, kObserverCamera = 0x15C;
    constexpr int kRumbleSize = 0x1C8;
    constexpr int kGenerationSize = 0x1A2B834, kPoses = 0x1A11604; // of a tick's poses; where in it the arms' are
    constexpr int kHudScreenFlags = 0x78;

    // How a player looks and who they are.
    struct Configuration {
        wchar_t name[16];
        long long id;
        unsigned char appearance[0x30]; // armour, colours, emblem, service tag
        unsigned char unknown[0xA8];    // loadouts and more
        wchar_t name_too[16];
        signed char team, assigned_team;
        unsigned char unknown2[6];
    };
    static_assert(sizeof(Configuration) == 0x128 && offsetof(Configuration, name_too) == 0x100);
    constexpr int kPlayerArray = 0x50, kPlayerSize = 0xF20, kPlayerConfiguration = 0x1E8;
    constexpr int kPlayerFlags = 8, kPlayerId = 0x10, kPlayerMachine = 0x1C, kPlayerMachineSize = 8, kPlayerUnit = 0x2C;

#pragma pack(push, 1)
    // The options a player is made from, one for each in the game's globals.
    constexpr int kOptions = 0x2BAD0;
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
    static_assert(sizeof(Options) == 0x148 && offsetof(Options, id) == 0x16 && offsetof(Options, configuration) == 0x20);

    constexpr int kActionSize = 0x100;
    constexpr int kPreferencesSize = 0x18C, kPreferencesActions = 0x18, kActions = 0x55; // each an int

    struct Block { int slot, from, size; }; // of the part of the game state behind a slot
    inline constexpr Block kBlocks[] = {
        {SlotMapping, 0, 0xE8}, // first: Bank::Map
        {SlotControl, 0, 0xD50},
        {SlotDirector, 0, 0x780},
        {SlotObservers, 0, 0x10B0},
        {SlotArms, 0, 4 * kArmsSize},
        {SlotOrientations, 0, 0xF000},
        {SlotRumble, 0, 4 * kRumbleSize},
    };
}

#include "mcc/module/entry/blam/extra/Extra.h"
