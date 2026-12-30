#include "Extra.h"

namespace HaloReach::Entry::Extra {
    EntryFeature("Reach extra players: players", OFFSET_HALOREACH_PF_PLAYERS_UPDATE, OFFSET_HALOREACH_PF_ADD_LOCAL_PLAYER,
                 OFFSET_HALOREACH_PF_PLAYER_SET, OFFSET_HALOREACH_PF_PLAYER_BACK_1, OFFSET_HALOREACH_PF_PLAYER_BACK_2,
                 OFFSET_HALOREACH_PF_PLAYER_BACK_3, OFFSET_HALOREACH_PF_PLAYER_LEFT,
                 OFFSET_HALOREACH_PF_PLAYER_SET_CONFIGURATION, OFFSET_HALOREACH_PF_CONTROL_SET_UNIT,
                 OFFSET_HALOREACH_PF_OUTPUT_SET_UNIT, OFFSET_HALOREACH_PF_FP_SET_UNIT, OFFSET_HALOREACH_PF_HUD_SET_UNIT);
    static const bool s_part = Part(entry_feature_offsets);

    int NewPlayer(int index, Options& options) {
        return Call<int>(OFFSET_HALOREACH_PF_ADD_LOCAL_PLAYER, index, (void*)&options, true);
    }

    // As where the game takes one back from the network (0x4195B1).
    void PlayerBack(GameData data, int player, Options& options) {
        Call(OFFSET_HALOREACH_PF_PLAYER_SET, player, false, true, (void*)&options);
        ++*(int*)data[SlotJoined];
        Call(OFFSET_HALOREACH_PF_PLAYER_BACK_1, player);
        Call(OFFSET_HALOREACH_PF_PLAYER_BACK_2, player);
        Call(OFFSET_HALOREACH_PF_PLAYER_BACK_3, player);
    }

    void PlayerLeft(int player) { Call(OFFSET_HALOREACH_PF_PLAYER_LEFT, player, true); }

    // It dresses their body too.
    void SetConfiguration(int player, const Configuration& configuration) {
        Call(OFFSET_HALOREACH_PF_PLAYER_SET_CONFIGURATION, player, &configuration);
    }
    void Redress(int, const Configuration&) {}

    void SetUnit(int user, int unit) {
        Call(OFFSET_HALOREACH_PF_CONTROL_SET_UNIT, user, unit);
        Call(OFFSET_HALOREACH_PF_OUTPUT_SET_UNIT, user, unit);
        Call<bool>(OFFSET_HALOREACH_PF_FP_SET_UNIT, user, unit, true);
        Call(OFFSET_HALOREACH_PF_HUD_SET_UNIT, user, unit);
    }
}

#define EXTRA_PLAYERS_UPDATE OFFSET_HALOREACH_PF_PLAYERS_UPDATE
#include "mcc/module/entry/blam/extra/Players.inl"
