namespace EXTRA_NAMESPACE {
    EntryFeature(EXTRA_NAME " extra players: players", AT(PF_PLAYERS_UPDATE), AT(PF_ADD_LOCAL_PLAYER),
                 AT(PF_PLAYER_BACK), AT(PF_PLAYER_LEFT),
                 AT(PF_PLAYER_SET_CONFIGURATION), AT(PF_CONTROL_SET_UNIT),
                 AT(PF_OUTPUT_SET_UNIT), AT(PF_FP_SET_UNIT), AT(PF_HUD_SET_UNIT));
    static const bool s_part = Part(entry_feature_offsets);

    int NewPlayer(int index, Options& options) {
        return Call<int>(AT(PF_ADD_LOCAL_PLAYER), index, (void*)&options, true);
    }

    void PlayerBack(GameData, int player, Options& options) {
        Call(AT(PF_PLAYER_BACK), player, (void*)&options, true);
    }

    void PlayerLeft(int player) { Call(AT(PF_PLAYER_LEFT), player, true); }

    // It dresses their body too.
    void SetConfiguration(int player, const Configuration& configuration) {
        Call(AT(PF_PLAYER_SET_CONFIGURATION), player, &configuration);
    }
    void Redress(int, const Configuration&) {}

    void SetUnit(int user, int unit) {
        Call(AT(PF_CONTROL_SET_UNIT), user, unit);
        Call(AT(PF_OUTPUT_SET_UNIT), user, unit);
        Call<bool>(AT(PF_FP_SET_UNIT), user, unit, true);
        Call(AT(PF_HUD_SET_UNIT), user, unit);
    }
}

#define EXTRA_PLAYERS_UPDATE AT(PF_PLAYERS_UPDATE)
#include "mcc/module/entry/blam/extra/Players.inl"
