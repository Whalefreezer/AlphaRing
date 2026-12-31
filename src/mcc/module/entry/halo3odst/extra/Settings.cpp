#include "Extra.h"

#include "mcc/CGameManager.h"

#include <algorithm>
#include <cstring>
#include <iterator>

// The thread that runs the game: what the menus set for the extra players, in the forms the game keeps it in.
namespace Halo3ODST::Entry::Extra {
    EntryFeature("ODST extra players: settings", OFFSET_HALO3ODST_PV_PREFERENCES, OFFSET_HALO3ODST_PF_PREFERENCES_DEFAULT,
                 OFFSET_HALO3ODST_PF_PREFERENCES_ACTION, OFFSET_HALO3ODST_PF_SETTINGS_LOAD, OFFSET_HALO3ODST_PF_SETTINGS_APPEARANCE);
    static const bool s_part = Part(entry_feature_offsets);

    struct Own {
        Seats::Settings settings;
        Appearance appearance;
        unsigned char preferences[kPreferencesSize];
    };
    static Own s_own[kExtras];

    void ForgetScores(); // Score.cpp

    void NewMatch() {
        ForgetScores();
        for (auto& own : s_own) own.settings.version = 0; // read again: the game may have other defaults now
    }

    // A user's preferences, as the game's own 0x305554 makes them from a profile and a button mapping. (It isn't called
    // for this: it also tells MCC, and the network session, that one of the four has changed.)
    static void MakePreferences(const Seats::Settings& settings, unsigned char* record) {
        static constexpr int kButtons[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 14, 15, 10, 11, 12, 13}; // the game's, by eButton
        memcpy(record, At<unsigned char>(OFFSET_HALO3ODST_PV_PREFERENCES), kPreferencesSize); // player 1's, for all the rest
        alignas(4) unsigned char fresh[kPreferencesSize] = {};
        Call(OFFSET_HALO3ODST_PF_PREFERENCES_DEFAULT, (void*)fresh);
        auto actions = (int*)(record + kPreferencesActions);
        memcpy(actions, fresh + kPreferencesActions, kActions * 4);
        for (int i = 0; i < (int)std::size(settings.mapping.actions); ++i) {
            int action = Call<int>(OFFSET_HALO3ODST_PF_PREFERENCES_ACTION, (char)i), button = settings.mapping.actions[i];
            if (action >= 0 && action < kActions && button >= 0 && button < 16) actions[action] = kButtons[button];
        }
        actions[4] = actions[70];
        actions[30] = actions[12];
        actions[40] = actions[41] = actions[14];

        // speeds, in degrees a second; the menus' are 1 to 10, the game's go on to 18
        *(float*)(record + 0) = 80.0f + 10.0f * std::min<int>(settings.profile.HorizontalLookSensitivity, 18);
        *(float*)(record + 4) = 40.0f + 5.0f * std::min<int>(settings.profile.VerticalLookSensitivity, 18);
        record[0x21C] = settings.profile.LookControlsInverted;
        record[0x21E] = settings.profile.AircraftControlsInverted;
    }

    // The game reads the profile itself, for user 1, and is given this player's (CGameManager::Impersonate). What it
    // makes of it goes into settings that are nobody's.
    static void MakeAppearance(const Seats::Settings& settings, Appearance& appearance) {
        alignas(16) static unsigned char s_settings[0xEB0];
        memset(s_settings, 0, sizeof(s_settings));
        *(int*)(s_settings + 0x10) = kNone; // the user they belong to
        CGameManager::Impersonate as(settings.profile, settings.mapping);
        Call(OFFSET_HALO3ODST_PF_SETTINGS_LOAD, 1, (void*)s_settings);
        Call(OFFSET_HALO3ODST_PF_SETTINGS_APPEARANCE, (const void*)s_settings, &appearance);
    }

    bool Refresh(int extra) {
        auto& own = s_own[extra];
        if (!Seats::Changed(extra, own.settings.version, own.settings)) return false;
        MakePreferences(own.settings, own.preferences);
        MakeAppearance(own.settings, own.appearance);
        return true;
    }

    void Configure(int extra, Configuration& configuration) {
        auto& own = s_own[extra];
        configuration.appearance = own.appearance;
        configuration.id = own.settings.id;
        memcpy(configuration.name, own.settings.name, sizeof(own.settings.name));
        memcpy(configuration.host_name, own.settings.name, sizeof(own.settings.name));
    }

    bool SameLooks(const Configuration& a, const Configuration& b) {
        return !memcmp(&a.appearance, &b.appearance, sizeof(Appearance));
    }
    long long IdOf(int extra) { return s_own[extra].settings.id; }

    PreferencesScope::PreferencesScope(int bank) {
        auto records = At<unsigned char>(OFFSET_HALO3ODST_PV_PREFERENCES);
        memcpy(own, records, sizeof(own));
        for (int u = 0; u < kUsers && bank * kUsers + u < kExtras; ++u)
            if (s_own[bank * kUsers + u].settings.version)
                memcpy(records + u * kPreferencesSize, s_own[bank * kUsers + u].preferences, kPreferencesSize);
    }

    PreferencesScope::~PreferencesScope() {
        memcpy(At<unsigned char>(OFFSET_HALO3ODST_PV_PREFERENCES), own, sizeof(own));
    }
}
