#include "Extra.h"

#include "mcc/CGameManager.h"

#include <algorithm>
#include <cstring>

// The thread that runs the game: what the menus set for the extra players, in the forms the game keeps it in.
namespace HaloReach::Entry::Extra {
    EntryFeature("Reach extra players: settings", OFFSET_HALOREACH_PV_PREFERENCES, OFFSET_HALOREACH_PF_PREFERENCES_DEFAULT,
                 OFFSET_HALOREACH_PF_PREFERENCES_ACTION, OFFSET_HALOREACH_PF_SETTINGS_LOAD,
                 OFFSET_HALOREACH_PF_SETTINGS_APPEARANCE);
    static const bool s_part = Part(entry_feature_offsets);

    struct Own {
        Seats::Settings settings;
        unsigned char appearance[sizeof(Configuration::appearance)];
        unsigned char preferences[kPreferencesSize];
    };
    static Own s_own[kExtras];

    void NewMatch() {
        for (auto& own : s_own) own.settings.version = 0; // read again: the game may have other defaults now
    }

    // A user's preferences, as the game's own 0x2C8DFC makes them from a profile and a button mapping. (It isn't called
    // for this: it also tells MCC, and the network session, that one of the four has changed.)
    static void MakePreferences(const Seats::Settings& settings, unsigned char* record) {
        static constexpr unsigned char kButtons[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 14, 15, 10, 11, 12, 13}; // the game's, by eButton
        memcpy(record, At<unsigned char>(OFFSET_HALOREACH_PV_PREFERENCES), kPreferencesSize); // player 1's, for all the rest
        alignas(4) unsigned char fresh[kPreferencesSize] = {};
        Call(OFFSET_HALOREACH_PF_PREFERENCES_DEFAULT, (void*)fresh);
        auto actions = record + kPreferencesActions;
        memcpy(actions, fresh + kPreferencesActions, kActions);
        for (int i = 0; i < (int)std::size(settings.mapping.actions); ++i) {
            int action = Call<int>(OFFSET_HALOREACH_PF_PREFERENCES_ACTION, (char)i), button = settings.mapping.actions[i];
            if (action >= 0 && action < kActions && button >= 0 && button < 16) actions[action] = kButtons[button];
        }
        // speeds, in degrees a second; the menus' are 1 to 10, the game's go on to 18
        *(float*)(record + 0) = 80.0f + 10.0f * std::min<int>(settings.profile.HorizontalLookSensitivity, 18);
        *(float*)(record + 4) = 45.0f + 5.625f * std::min<int>(settings.profile.VerticalLookSensitivity, 18);
        record[0x60] = settings.profile.LookControlsInverted;
        record[0x61] = record[0x62] = record[0x63] = false; // the mapping has them
        record[0x65] = settings.profile.AircraftControlsInverted;
    }

    // The game reads the profile itself, for user 1, and is given this player's (CGameManager::Impersonate). What it
    // makes of it goes into settings that are nobody's.
    static void MakeAppearance(const Seats::Settings& settings, unsigned char* appearance) {
        alignas(16) static unsigned char s_settings[0xAB8];
        memset(s_settings, 0, sizeof(s_settings));
        *(int*)(s_settings + 0x10) = kNone; // the user they belong to
        CGameManager::Impersonate as(settings.profile, settings.mapping);
        Call(OFFSET_HALOREACH_PF_SETTINGS_LOAD, 1, (void*)s_settings);
        Call(OFFSET_HALOREACH_PF_SETTINGS_APPEARANCE, (const void*)s_settings, (void*)appearance);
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
        memcpy(configuration.appearance, own.appearance, sizeof(own.appearance));
        memcpy(configuration.name, own.settings.name, sizeof(own.settings.name));
        memcpy(configuration.name_too, own.settings.name, sizeof(own.settings.name));
        configuration.id = own.settings.id;
        configuration.team = configuration.assigned_team = (signed char)own.settings.team;
    }

    bool SameLooks(const Configuration& a, const Configuration& b) { return !memcmp(a.appearance, b.appearance, sizeof(a.appearance)); }
    long long IdOf(int extra) { return s_own[extra].settings.id; }

    PreferencesScope::PreferencesScope(int bank) {
        auto records = At<unsigned char>(OFFSET_HALOREACH_PV_PREFERENCES);
        memcpy(own, records, sizeof(own));
        for (int u = 0; u < kUsers && bank * kUsers + u < kExtras; ++u)
            if (s_own[bank * kUsers + u].settings.version)
                memcpy(records + u * kPreferencesSize, s_own[bank * kUsers + u].preferences, kPreferencesSize);
    }

    PreferencesScope::~PreferencesScope() {
        memcpy(At<unsigned char>(OFFSET_HALOREACH_PV_PREFERENCES), own, sizeof(own));
    }
}
