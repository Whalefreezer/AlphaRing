#include "Extra.h"

namespace Halo4::Entry::Extra {
    EntryFeature("Halo 4 extra players: players", OFFSET_HALO4_PF_PLAYERS_UPDATE, OFFSET_HALO4_PF_ADD_LOCAL_PLAYER,
                 OFFSET_HALO4_PF_PLAYER_BACK, OFFSET_HALO4_PF_PLAYER_LEFT,
                 OFFSET_HALO4_PF_PLAYER_SET_CONFIGURATION, OFFSET_HALO4_PF_CONTROL_SET_UNIT,
                 OFFSET_HALO4_PF_OUTPUT_SET_UNIT, OFFSET_HALO4_PF_FP_SET_UNIT, OFFSET_HALO4_PF_HUD_SET_UNIT);
    static const bool s_part = Part(entry_feature_offsets);

    int NewPlayer(int index, Options& options) {
        return Call<int>(OFFSET_HALO4_PF_ADD_LOCAL_PLAYER, index, (void*)&options, true);
    }

    void PlayerBack(GameData, int player, Options& options) {
        Call(OFFSET_HALO4_PF_PLAYER_BACK, player, (void*)&options, true);
    }

    void PlayerLeft(int player) { Call(OFFSET_HALO4_PF_PLAYER_LEFT, player, true); }

    // It dresses their body too.
    void SetConfiguration(int player, const Configuration& configuration) {
        Call(OFFSET_HALO4_PF_PLAYER_SET_CONFIGURATION, player, &configuration);
    }
    void Redress(int, const Configuration&) {}

    void SetUnit(int user, int unit) {
        Call(OFFSET_HALO4_PF_CONTROL_SET_UNIT, user, unit);
        Call(OFFSET_HALO4_PF_OUTPUT_SET_UNIT, user, unit);
        Call<bool>(OFFSET_HALO4_PF_FP_SET_UNIT, user, unit, true);
        Call(OFFSET_HALO4_PF_HUD_SET_UNIT, user, unit);
    }
}

#define EXTRA_PLAYERS_UPDATE OFFSET_HALO4_PF_PLAYERS_UPDATE
#include "mcc/module/entry/blam/extra/Players.inl"
