#include "Extra.h"

#include <cstring>

namespace Halo3ODST::Entry::Extra {
    EntryFeature("ODST extra players: control", OFFSET_HALO3ODST_PF_CONTROL_UPDATE, OFFSET_HALO3ODST_PV_PREFERENCES,
                 OFFSET_HALO3ODST_PF_INPUT_READ, OFFSET_HALO3ODST_PF_CONTROL_USER, OFFSET_HALO3ODST_PF_CONTROL_ACTION,
                 OFFSET_HALO3ODST_PF_CONTROL_DONE, OFFSET_HALO3ODST_PF_RUMBLE);
    static const bool s_part = Part(entry_feature_offsets);

    // After the preferences: each user's input, which starts with 16 buttons of 12 bytes and what they do.
    constexpr int kInput = 0x1064, kInputSize = 0x558, kInputActions = 0xC0, kButton = 12, kButtonTaker = 9;
    constexpr int kInputFlags = 0x25CC;

    struct InputScope {
        inline static unsigned char s_input[kBanks][kUsers * kInputSize];
        int bank;
        unsigned char own_input[kUsers * kInputSize], own_flags[kUsers];

        explicit InputScope(int bank) : bank(bank) {
            static bool s_ready = false;
            if (!s_ready) { // nothing pressed, no button taken
                for (auto& users : s_input) for (int u = 0; u < kUsers; ++u) for (int b = 0; b < 16; ++b)
                    users[u * kInputSize + b * kButton + kButtonTaker] = 0xFF;
                s_ready = true;
            }
            auto records = At<unsigned char>(OFFSET_HALO3ODST_PV_PREFERENCES);
            for (int u = 0; u < kUsers; ++u) // the input's copy of what each button does
                memcpy(s_input[bank] + u * kInputSize + kInputActions, records + u * kPreferencesSize + kPreferencesActions,
                       kActions * 4);
            memcpy(own_input, records + kInput, sizeof(own_input)), memcpy(own_flags, records + kInputFlags, sizeof(own_flags));
            memcpy(records + kInput, s_input[bank], sizeof(own_input));
        }
        ~InputScope() {
            auto records = At<unsigned char>(OFFSET_HALO3ODST_PV_PREFERENCES);
            memcpy(s_input[bank], records + kInput, sizeof(own_input));
            memcpy(records + kInput, own_input, sizeof(own_input)), memcpy(records + kInputFlags, own_flags, sizeof(own_flags));
        }
    };

    struct RawInput;
    static void ReadInput(RawInput (&raw)[kUsers]);

    static void ControlUser(int player, int user, float dt, float game_dt, unsigned char* action) {
        Call(OFFSET_HALO3ODST_PF_CONTROL_USER, player, user, user, dt, game_dt);
        Call(OFFSET_HALO3ODST_PF_CONTROL_ACTION, user, (void*)action);
        Call(OFFSET_HALO3ODST_PF_CONTROL_DONE, user);
    }

    // The game's own step for its users is 0x1BE0B0.
    static unsigned long long StepRumble(unsigned char* rumble, float dt) {
        auto motors = Call<unsigned long long>(OFFSET_HALO3ODST_PF_RUMBLE, (void*)rumble);
        for (int i = 0; i < 8; ++i) *(float*)(rumble + 0x70 + i * 4) += dt;
        for (int i = 0; i < 2; ++i) *(float*)(rumble + 0x60 + i * 8) -= dt;
        return motors;
    }
}

#define EXTRA_CONTROL_UPDATE OFFSET_HALO3ODST_PF_CONTROL_UPDATE
#include "mcc/module/entry/blam/extra/Control.inl"

namespace Halo3ODST::Entry::Extra {
    static void ReadInput(RawInput (&raw)[kUsers]) {
        for (int u = 0; u < kUsers; ++u) Call<bool>(OFFSET_HALO3ODST_PF_INPUT_READ, u, (void*)&raw[u], false);
    }
}
