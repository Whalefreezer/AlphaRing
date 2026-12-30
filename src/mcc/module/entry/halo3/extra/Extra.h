#pragma once

#include "mcc/module/entry/halo3/halo3.h"
#include "mcc/splitscreen/Extra.h"

// Halo 3 with more players than the four it has room for (docs/EXTRA_PLAYERS.md explains the whole).
//
// The game keeps what belongs to a local player ("user" 0 to 3: control, camera, arms, HUD...) in blocks of four in its
// game state. Banks are further copies of those blocks, for the players beyond them: the game's own code runs again with
// a bank in place of its own blocks, and never knows. The game state exists twice, for the thread that runs the game and
// for the one that draws, so each can be swapped without the other seeing it.
//
//   Banks.cpp      the blocks, swapping them, and handing them to the thread that draws
//   Players.cpp    their bodies in the match: joining, leaving, who sits where, and what they do each tick
//   Control.cpp    a controller's state to the game's input, rumble
//   Settings.cpp   look speed, buttons, colours, armour, name and team, from the menus
//   Frame.cpp      the per-user steps at the end of a tick and of a frame
//   Arms.cpp       first person arms: events, and their movement between two ticks
//   Views.cpp      drawing their views, on a grid
//   Users.cpp      what happens to their bodies reaches them: hit flash, shake, rumble
//   Effects.cpp    what's drawn for the eyes of one player only
//   Sound.cpp      their ears
//   Constants.cpp  makes drawing cheaper, for every view
namespace Halo3::Entry::Extra {
    namespace Seats = MCC::Splitscreen::Extra;
    using MCC::Splitscreen::kExtras;
    constexpr int kUsers = MCC::Splitscreen::kGameSeats;
    constexpr int kBanks = (kExtras + kUsers - 1) / kUsers; // extra player e is user e % kUsers of bank e / kUsers

    // Each file's hooks are a feature (entry.h) with the offsets it uses; the parts only make sense together.
    // Available: this MCC build has them all.
    bool Part(const AlphaRing::Feature& feature);
    bool Available();

    __int64 Module(); // halo3.dll, while its hooks are in

    template <class T> T* At(const AlphaRing::Offset& offset, long long further = 0) {
        return (T*)(Module() + offset + further);
    }
    // Calls the game's function there. The arguments' types are the function's: give them exactly.
    template <class R = void, class... Args> R Call(const AlphaRing::Offset& offset, Args... args) {
        return ((R(*)(Args...))(Module() + offset))(args...);
    }

    // ---- the calling thread's game state: pointers to its parts, by slot

    struct GameData {
        unsigned char* base;
        explicit operator bool() const { return base != nullptr; }
        unsigned char* operator[](int slot) const { return *(unsigned char**)(base + slot); }
    };
    GameData Data();
    bool Multiplayer(GameData data); // a multiplayer match: the only place they exist; campaigns are left alone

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
    constexpr int kControlSize = 0x110, kControlUnit = 0xC0;
    constexpr int kArmsSize = 0x2430;     // a user's; +4 their unit
    constexpr int kArmsWeapon = 0x3C, kArmsHandSize = 0x11BC; // ... and the weapon in each hand
    constexpr int kObserverSize = 0x3D0, kObserverCamera = 0x11C;
    constexpr int kHudSize = 0x28C8;
    constexpr int kRumbleSize = 0x98;

    // The mapping block. Players and units by user, users by player; several copies the game compares.
    struct Mapping {
        short users, users_too;          // +0x00
        int player[kUsers];              // +0x04
        int unit[kUsers];                // +0x14
        int player_of_controller[kUsers]; // +0x24
        int user_of[16];                 // +0x34, by player index
        int user_of_too[16];             // +0x74
        short views, views_pad;          // +0xB4
        int view_player[kUsers];         // +0xB8
        int view_unit[kUsers];           // +0xC8
        unsigned char users_of[16];      // +0xD8, a bit each
    };
    static_assert(sizeof(Mapping) == 0xE8);
    inline Mapping& Map(GameData data) { return *(Mapping*)data[SlotMapping]; }

    // ---- players

    constexpr int kPlayerSize = 0x2F8, kMaxPlayers = 16, kNone = -1;
    struct Player { // what is used of one (lib/game/src/halo3/game/players.h has more)
        unsigned char* at;
        bool Here() const { return *(short*)at != 0; }
        int Datum(int index) const { return *(unsigned short*)at << 16 | index; }
        bool Left() const { return (*(int*)(at + 4) & 2) != 0; } // the match keeps them, for their score
        long long Id() const { return *(long long*)(at + 8); }
        unsigned char* Machine() const { return at + 0x14; } // 6 bytes; the simulation drops who is on none it knows
        int Unit() const { return *(int*)(at + 0x28); }
        c_player_configuration& Configuration() const { return *(c_player_configuration*)(at + 0x58); }
    };
    Player PlayerAt(GameData data, int index); // `at` is null while there are no players

    // ---- Banks.cpp

    struct Block { int slot, from, size; }; // of the part of the game state behind a slot
    inline constexpr Block kBlocks[] = {
        {SlotMapping, 0, sizeof(Mapping)}, // first: Bank::Map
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
        {SlotRumble, 0, kUsers * kRumbleSize},
    };
    constexpr int BankSize() {
        int size = 0;
        for (auto& block : kBlocks) size += block.size;
        return size;
    }
    constexpr int InBank(int slot) { // where a slot's first block is
        int at = 0;
        for (auto& block : kBlocks) {
            if (block.slot == slot) return at;
            at += block.size;
        }
        return -1;
    }
    struct Bank {
        alignas(16) unsigned char data[BankSize()];
        Mapping& Map() { return *(Mapping*)data; }
        unsigned char* Of(int slot) { return data + InBank(slot); }
    };

    void Save(GameData data, Bank& bank);
    void Load(GameData data, const Bank& bank);

    // Whose blocks are in place, for the calling thread: a bank, or -1 for the game's own.
    extern thread_local int t_bank;

    // On the game's thread: the banks, and the game's own blocks while one is in place.
    extern Bank g_banks[kBanks], g_own;
    extern bool g_used[kBanks]; // someone sits in it

    void Swap(GameData data, int bank); // puts it in place (-1: the game's own)
    // Runs with a bank in place, from within another's too.
    template <class F> void In(GameData data, int bank, F&& run) {
        int was = t_bank;
        Swap(data, bank);
        run();
        Swap(data, was);
    }
    template <class F> void InEach(GameData data, F&& run) {
        for (int b = 0; b < kBanks; ++b) if (g_used[b]) In(data, b, [&] { run(b); });
    }

    // From the thread that runs the game to the one that draws, along with the state they belong to.
    void Publish(GameData data, bool any);
    enum class Drawn { Nobody, Here, Late }; // Late: there are some, but not at hand for this frame
    Drawn Take(GameData data, Bank (&banks)[kBanks]);

    // ---- Players.cpp

    void Sit(GameData data);   // who is where, now: before each use of the banks
    bool OnGameThread();
    // From Control.cpp: what they do in the next tick; null: nothing.
    unsigned char* Action(int extra);
    void SetActs(int extra, bool acts);

    // ---- Control.cpp

    constexpr int kActionSize = 0x88;
    float FrameTime();
    void Rumble(GameData data, int bank, float dt);   // with the bank in place

    // ---- Settings.cpp

    constexpr int kPreferencesSize = 0x21C, kPreferencesActions = 0x18, kActions = 0x43;
    void NewMatch();
    bool Refresh(int extra);                                   // reads the menus' settings again; true: something changed
    void Configure(int extra, c_player_configuration& configuration);
    // While one lives, a bank's players' preferences are in place of the users'.
    struct PreferencesScope {
        explicit PreferencesScope(int bank);
        ~PreferencesScope();
        unsigned char own[kUsers * kPreferencesSize];
    };

    // ---- Arms.cpp

    void EnterArms(GameData data, int bank); // with Swap
    void LeaveArms(GameData data, int bank);

    // ---- Views.cpp

    // In place of the game's own dividers. False while there are none beyond the four.
    bool PaintGrid();

    // ---- Sound.cpp

    void ClearEars();                                          // once a frame, before the others
    void Listen(int extra, const unsigned char* observer);
}
