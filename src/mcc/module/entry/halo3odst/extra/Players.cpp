#include "Extra.h"

namespace Halo3ODST::Entry::Extra {
    EntryFeature("ODST extra players: players", OFFSET_HALO3ODST_PF_PLAYERS_UPDATE, OFFSET_HALO3ODST_PF_PLAYER_NEW, OFFSET_HALO3ODST_PF_PLAYER_BODY,
                 OFFSET_HALO3ODST_PF_PLAYER_BACK, OFFSET_HALO3ODST_PF_PLAYER_LEFT, OFFSET_HALO3ODST_PF_PLAYER_SET_CONFIGURATION,
                 OFFSET_HALO3ODST_PF_CONTROL_SET_UNIT, OFFSET_HALO3ODST_PF_OUTPUT_SET_UNIT, OFFSET_HALO3ODST_PF_FP_SET_UNIT);
    static const bool s_part = Part(entry_feature_offsets);

    // Firefight's lives are the team's, and each body costs one but the first four's. A new player's first doesn't either:
    // they'd have none left before the first wave.
    constexpr int kBodyWanted = 0x100000, kBodyFree = 0x200000; // the game's own marks, for the dead at a round's end
    constexpr int kLives = 0xE1A4;

    constexpr int kLate = 0x4000; // joined when the match had begun: gets no body before the lives are given out anew
    constexpr int kWaiting = 0x15C; // a byte: has died, and is to have another body

    static void Join(int player, bool with_body) {
        auto at = PlayerAt(Data(), player & 0xFFFF);
        if (!at.Here()) return;
        auto& flags = *(int*)(at.at + kPlayerFlags);
        flags &= ~kLate;
        if (with_body) flags |= kBodyWanted | kBodyFree;
    }

    int NewPlayer(int index, Options& options) {
        int player = Call<int>(OFFSET_HALO3ODST_PF_PLAYER_NEW, index, (void*)&options, true);
        Join(index, true);
        return player;
    }

    // Gives a player a body, if it's time. There are eight places for it in a room, and none may be free: the game takes
    // the life all the same, and again the next tick, until the team has none.
    Halo3ODSTEntry(entry_body, OFFSET_HALO3ODST_PF_PLAYER_BODY, void, player_body, int index) {
        auto original = (player_body_t)entry_body.m_pOriginal;
        auto data = Data();
        auto player = Available() && Multiplayer(data) ? PlayerAt(data, index & 0xFFFF) : Player{nullptr};
        if (!player.at || player.Unit() != kNone) return original(index);
        auto& lives = *(int*)(data[SlotLives] + kLives);
        auto& flags = *(int*)(player.at + kPlayerFlags);
        int had = lives, marks = flags & (kBodyWanted | kBodyFree);
        original(index);
        if (player.Unit() == kNone) lives = had, flags |= marks;
    }

    // They get a body if they had one when they left. If not they were waiting for one, and are again: leaving is no way
    // to get more lives.
    void PlayerBack(GameData data, int player, Options& options) {
        bool waited = PlayerAt(data, player & 0xFFFF).at[kWaiting];
        Call(OFFSET_HALO3ODST_PF_PLAYER_BACK, player, (void*)&options, true);
        Join(player, !waited);
    }

    void PlayerLeft(int player) { Call(OFFSET_HALO3ODST_PF_PLAYER_LEFT, player); }

    void SetConfiguration(int player, const Configuration& configuration) {
        Call(OFFSET_HALO3ODST_PF_PLAYER_SET_CONFIGURATION, player, &configuration);
    }

    void Redress(int, const Configuration&) {} // they wear it with their next body

    void SetUnit(int user, int unit) {
        Call(OFFSET_HALO3ODST_PF_CONTROL_SET_UNIT, user, unit);
        Call(OFFSET_HALO3ODST_PF_OUTPUT_SET_UNIT, user, unit);
        Call<bool>(OFFSET_HALO3ODST_PF_FP_SET_UNIT, user, unit, true);
    }
}

#define EXTRA_PLAYERS_UPDATE OFFSET_HALO3ODST_PF_PLAYERS_UPDATE
#include "mcc/module/entry/blam/extra/Players.inl"
