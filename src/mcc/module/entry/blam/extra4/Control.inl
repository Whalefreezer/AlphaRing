#include <cstring>

namespace EXTRA_NAMESPACE {
    EntryFeature(EXTRA_NAME " extra players: control", AT(PF_CONTROL_UPDATE), AT(PV_PREFERENCES),
                 AT(PF_INPUT_READ), AT(PV_CONTROLLERS), AT(PV_INPUT_KIND),
                 AT(PV_NO_KEYBOARD), AT(DAT_SHARED_INPUT_FLAG), AT(PF_CONTROL_USER),
                 AT(PF_CONTROL_ACTION), AT(PF_CONTROL_DONE), AT(PF_RUMBLE),
                 AT(PF_RUMBLE_FUNCTION));
    static const bool s_part = Part(entry_feature_offsets);

    // After the preferences: each user's input, which starts with 16 buttons of 16 bytes.
    constexpr int kInput = 0xF04, kInputSize = 0x7E8, kButton = 16, kButtonTaker = 12, kNoTaker = 0x7F;
    constexpr int kInputFlags = 0x2EA8;

    struct InputScope {
        inline static unsigned char s_input[kBanks][kUsers * kInputSize], s_flags[kBanks][kUsers];
        int bank, own_kind[kUsers];
        unsigned char own_input[kUsers * kInputSize], own_flags[kUsers];

        explicit InputScope(int bank) : bank(bank) {
            static bool s_ready = false;
            if (!s_ready) { // nothing pressed, no button taken
                for (auto& users : s_input) for (int u = 0; u < kUsers; ++u) for (int b = 0; b < 16; ++b)
                    *(int*)(users + u * kInputSize + b * kButton + kButtonTaker) = kNoTaker;
                s_ready = true;
            }
            auto records = At<unsigned char>(AT(PV_PREFERENCES));
            auto kind = At<int>(AT(PV_INPUT_KIND));
            memcpy(own_input, records + kInput, sizeof(own_input)), memcpy(own_flags, records + kInputFlags, sizeof(own_flags));
            memcpy(records + kInput, s_input[bank], sizeof(own_input));
            memcpy(records + kInputFlags, s_flags[bank], sizeof(own_flags));
            memcpy(own_kind, kind, sizeof(own_kind)), memset(kind, 0, sizeof(own_kind));
        }
        ~InputScope() {
            auto records = At<unsigned char>(AT(PV_PREFERENCES));
            memcpy(s_input[bank], records + kInput, sizeof(own_input));
            memcpy(s_flags[bank], records + kInputFlags, sizeof(own_flags));
            memcpy(records + kInput, own_input, sizeof(own_input)), memcpy(records + kInputFlags, own_flags, sizeof(own_flags));
            memcpy(At<int>(AT(PV_INPUT_KIND)), own_kind, sizeof(own_kind));
        }
    };

    struct RawInput;
    static void ReadInput(RawInput (&raw)[kUsers]);

    static void ControlUser(int player, int user, float dt, float game_dt, unsigned char* action) {
        Call(AT(PF_CONTROL_USER), player, user, user, dt, game_dt);
        Call(AT(PF_CONTROL_ACTION), user, (void*)action);
        Call(AT(PF_CONTROL_DONE), user);
    }

    // The game's own step for its users is AT(PF_FRAME_RUMBLE).
    static unsigned long long StepRumble(unsigned char* rumble, float dt) {
        for (int i = 0; i < 8; ++i) {
            *(float*)(rumble + kRumbleSize - 0x28 + i * 4) += dt;
            Call(AT(PF_RUMBLE_FUNCTION), (void*)(rumble + 8 + i * 0x34));
        }
        for (int i = 0; i < 2; ++i) *(float*)(rumble + kRumbleSize - 0x38 + i * 8) -= dt;
        return Call<unsigned long long>(AT(PF_RUMBLE), (void*)rumble);
    }
}

#define EXTRA_CONTROL_UPDATE AT(PF_CONTROL_UPDATE)
#include "mcc/module/entry/blam/extra/Control.inl"

namespace EXTRA_NAMESPACE {
    // The game reads all four at once, and the keyboard for the first.
    static void ReadInput(RawInput (&raw)[kUsers]) {
        struct Controllers { unsigned there; RawInput state[kUsers]; } own;
        auto& controllers = *At<Controllers>(AT(PV_CONTROLLERS));
        auto &shared = *At<bool>(AT(DAT_SHARED_INPUT_FLAG)), &no_keyboard = *At<bool>(AT(PV_NO_KEYBOARD));
        bool own_shared = shared, own_no_keyboard = no_keyboard;
        own = controllers;
        controllers.there = (1u << kUsers) - 1, memcpy(controllers.state, raw, sizeof(controllers.state));
        shared = false, no_keyboard = true;
        Call(AT(PF_INPUT_READ));
        shared = own_shared, no_keyboard = own_no_keyboard;
        controllers = own;
    }
}
