#pragma once

#include <Windows.h>

#include "mcc/splitscreen/Extra.h"
#include "offsets/Offsets.h"

// More players than the four a game has room for, in the games built on Halo 3's engine (docs/EXTRA_PLAYERS.md explains
// the whole). What's the same in each is here, and is compiled once for each: a game's extra/Extra.h says what is where
// in that game and includes this one last; its extra/*.cpp list the offsets they use and include the .inl of that name.
//
// A game's Extra.h gives, before this one:
//   EXTRA_NAMESPACE, EXTRA_NAME (for the log), EXTRA_ENTRY(name, offset, ret, fn, args...) for a hook
//   EXTRA_IS_MATCH(game)         where they may be, if it isn't just the game type kMultiplayer
// and in that namespace:
//   Slot...                      where the thread's game state has each part of it
//   kPlayerArray, kPlayerSize    ... and constants for the inside of those, as in halo3/extra/Extra.h
//   kBlocks                      what belongs to a local player, in blocks of four
//
// The game keeps what belongs to a local player ("user" 0 to 3: control, camera, arms, HUD...) in blocks of four in its
// game state. Banks are further copies of those blocks, for the players beyond them: the game's own code runs again with
// a bank in place of its own blocks, and never knows. The game state exists twice, for the thread that runs the game and
// for the one that draws, so each can be swapped without the other seeing it.
//
//   Banks      the blocks, swapping them, and handing them to the thread that draws
//   Players    their bodies in the match: joining, leaving, who sits where, and what they do each tick
//   Control    a controller's state to the game's input, rumble
//   Settings   look speed, buttons, colours, armour, name and team, from the menus
//   Frame      the per-user steps at the end of a tick and of a frame
//   Arms       first person arms: events, and their movement between two ticks
//   Views      drawing their views, on a grid
//   Users      what happens to their bodies reaches them: hit flash, shake, rumble
//   Effects    what's drawn for the eyes of one player only
//   Sound      their ears
namespace EXTRA_NAMESPACE {
    namespace Seats = MCC::Splitscreen::Extra;
    using MCC::Splitscreen::kExtras;
    constexpr int kUsers = MCC::Splitscreen::kGameSeats;
    constexpr int kBanks = (kExtras + kUsers - 1) / kUsers; // extra player e is user e % kUsers of bank e / kUsers

    // Each file's hooks are a feature (entry.h) with the offsets it uses; the parts only make sense together.
    // Available: this MCC build has them all.
    bool Part(const AlphaRing::Feature& feature);
    bool Available();

    __int64 Module(); // the game's DLL, while its hooks are in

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
    bool Multiplayer(GameData data); // a match (EXTRA_IS_MATCH): the only place they exist; campaigns are left alone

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

    constexpr int kMaxPlayers = 16, kNone = -1;
    struct Player {
        unsigned char* at;
        bool Here() const { return *(short*)at != 0; }
        int Datum(int index) const { return *(unsigned short*)at << 16 | index; }
        bool Left() const { return (*(int*)(at + kPlayerFlags) & 2) != 0; } // the match keeps them, for their score
        long long Id() const { return *(long long*)(at + kPlayerId); }
        unsigned char* Machine() const { return at + kPlayerMachine; } // the simulation drops who is on none it knows
        int Unit() const { return *(int*)(at + kPlayerUnit); }
        Configuration& Configured() const { return *(Configuration*)(at + kPlayerConfiguration); }
    };
    Player PlayerAt(GameData data, int index); // `at` is null while there are no players

    // ---- Banks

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
    static_assert(InBank(SlotMapping) == 0); // Bank::Map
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

    // ---- Players

    void Sit(GameData data);   // who is where, now: before each use of the banks
    bool OnGameThread();
    // From Control: what they do in the next tick; null: nothing.
    unsigned char* Action(int extra);
    void SetActs(int extra, bool acts);

    // The game's own.
    int NewPlayer(int index, Options& options);                 // the player's datum, or -1
    void PlayerBack(GameData data, int player, Options& options); // in the place they had
    void PlayerLeft(int player);
    void SetConfiguration(int player, const Configuration& configuration);
    void Redress(int unit, const Configuration& configuration);  // their body is there already
    void SetUnit(int user, int unit);                            // a user gets another body, or loses it
    void TakeBodies(GameData data);                              // has the bank that is in hold their bodies of now

    // ---- Control

    float FrameTime();
    void Rumble(GameData data, int bank, float dt); // with the bank in place

    // ---- Settings

    void NewMatch();
    bool Refresh(int extra);                        // reads the menus' settings again; true: something changed
    void Configure(int extra, Configuration& configuration);
    bool SameLooks(const Configuration& a, const Configuration& b);
    long long IdOf(int extra);
    // While one lives, a bank's players' preferences are in place of the users'.
    struct PreferencesScope {
        explicit PreferencesScope(int bank);
        ~PreferencesScope();
        unsigned char own[kUsers * kPreferencesSize];
    };

    // ---- Arms

    void EnterArms(GameData data, int bank); // with Swap
    void LeaveArms(GameData data, int bank);

    // ---- Views

    // In place of the game's own dividers. False while there are none beyond the four.
    bool PaintGrid();

    // ---- Sound

    void ClearEars();                               // once a frame, before the others
    void Listen(int extra, const unsigned char* observer);
}
