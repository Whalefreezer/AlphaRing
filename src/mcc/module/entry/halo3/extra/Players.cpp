#include "Extra.h"

namespace Halo3::Entry::Armor { void Redress(__int64 module, INDEX unit, const c_player_appearance& appearance); }

namespace Halo3::Entry::Extra {
    EntryFeature("Halo 3 extra players: players", OFFSET_HALO3_PF_PLAYERS_UPDATE, OFFSET_HALO3_PF_PLAYER_NEW,
                 OFFSET_HALO3_PF_PLAYER_BACK, OFFSET_HALO3_PF_PLAYER_LEFT, OFFSET_HALO3_PF_PLAYER_SET_CONFIGURATION,
                 OFFSET_HALO3_PF_CONTROL_SET_UNIT, OFFSET_HALO3_PF_OUTPUT_SET_UNIT, OFFSET_HALO3_PF_FP_SET_UNIT);
    static const bool s_part = Part(entry_feature_offsets);

    int NewPlayer(int index, Options& options) { return Call<int>(OFFSET_HALO3_PF_PLAYER_NEW, index, (void*)&options, true); }
    void PlayerBack(GameData, int player, Options& options) { Call(OFFSET_HALO3_PF_PLAYER_BACK, player, (void*)&options, true); }
    void PlayerLeft(int player) { Call(OFFSET_HALO3_PF_PLAYER_LEFT, player); }

    void SetConfiguration(int player, const Configuration& configuration) {
        Call(OFFSET_HALO3_PF_PLAYER_SET_CONFIGURATION, player, &configuration);
    }

    void Redress(int unit, const Configuration& configuration) {
        Armor::Redress(Module(), (INDEX)unit, configuration.client.player_appearance);
    }

    void SetUnit(int user, int unit) {
        Call(OFFSET_HALO3_PF_CONTROL_SET_UNIT, user, unit);
        Call(OFFSET_HALO3_PF_OUTPUT_SET_UNIT, user, unit);
        Call<bool>(OFFSET_HALO3_PF_FP_SET_UNIT, user, unit, true);
    }
}

#define EXTRA_PLAYERS_UPDATE OFFSET_HALO3_PF_PLAYERS_UPDATE
#include "mcc/module/entry/blam/extra/Players.inl"
