#include "Extra.h"

#include <Windows.h>
#include <Xinput.h>
#include <cstdlib>
#include <cstring>

// The thread that runs the game: from the extra players' controllers to what they do, the way the game goes for its own
// users, and back to the controllers' motors.
namespace Halo3::Entry::Extra {
    EntryFeature("Halo 3 extra players: control", OFFSET_HALO3_PV_PREFERENCES, OFFSET_HALO3_PF_INPUT_READ,
                 OFFSET_HALO3_PF_CONTROL_USER, OFFSET_HALO3_PF_CONTROL_ACTION, OFFSET_HALO3_PF_CONTROL_DONE,
                 OFFSET_HALO3_PF_RUMBLE);
    static const bool s_part = Part(entry_feature_offsets);

    // After the preferences: each user's input, which starts with 16 buttons of 12 bytes and what they do.
    constexpr int kInput = 0xF94, kInputSize = 0x518, kInputActions = 0xC0, kButton = 12, kButtonTaker = 9;
    constexpr int kInputFlags = 0x23FC;

    static float s_dt = 0;
    static unsigned char s_input[kBanks][kUsers * kInputSize];

    float FrameTime() { return s_dt; }

    // The game's own form of a controller's state.
    struct RawInput {
        unsigned char triggers[2], pad[2];
        unsigned char frames[16];   // how long each button has been down
        unsigned short ms[16];
        short sticks[4];
    };
    static_assert(sizeof(RawInput) == 0x3C);

    static void Press(const XINPUT_GAMEPAD& pad, RawInput& raw) {
        static constexpr WORD kButtons[16] = {0, 0, XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_DOWN,
            XINPUT_GAMEPAD_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_RIGHT, XINPUT_GAMEPAD_START, XINPUT_GAMEPAD_BACK,
            XINPUT_GAMEPAD_LEFT_THUMB, XINPUT_GAMEPAD_RIGHT_THUMB, XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X,
            XINPUT_GAMEPAD_Y, XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER};
        constexpr int kTrigger = 60, kDeadZone = 6000;
        raw.triggers[0] = pad.bLeftTrigger, raw.triggers[1] = pad.bRightTrigger;
        for (int b = 0; b < 16; ++b) {
            bool down = b < 2 ? raw.triggers[b] > kTrigger : (pad.wButtons & kButtons[b]) != 0;
            raw.frames[b] = !down ? 0 : raw.frames[b] < 255 ? raw.frames[b] + 1 : 255;
            raw.ms[b] = !down ? 0 : raw.ms[b] < 60000 ? raw.ms[b] + 16 : 60000;
        }
        const short sticks[4] = {pad.sThumbLX, pad.sThumbLY, pad.sThumbRX, pad.sThumbRY};
        for (int i = 0; i < 4; ++i) raw.sticks[i] = abs(sticks[i]) < kDeadZone ? 0 : sticks[i];
    }

    static void Control(GameData data, int bank, float dt, float game_dt) {
        static RawInput s_raw[kExtras];
        static bool s_ready = false;
        if (!s_ready) { // nothing pressed, no button taken
            memset(s_input, 0, sizeof(s_input));
            for (auto& users : s_input) for (int u = 0; u < kUsers; ++u) for (int b = 0; b < 16; ++b)
                users[u * kInputSize + b * kButton + kButtonTaker] = 0xFF;
            s_ready = true;
        }

        PreferencesScope preferences(bank);
        auto records = At<unsigned char>(OFFSET_HALO3_PV_PREFERENCES);
        auto input = records + kInput, flags = records + kInputFlags;
        auto& theirs = s_input[bank];
        unsigned char own_input[sizeof(theirs)], own_flags[kUsers];
        for (int u = 0; u < kUsers; ++u) // the input's copy of what each button does
            memcpy(theirs + u * kInputSize + kInputActions, records + u * kPreferencesSize + kPreferencesActions, kActions * 4);
        memcpy(own_input, input, sizeof(own_input)), memcpy(own_flags, flags, sizeof(own_flags));
        memcpy(input, theirs, sizeof(theirs));

        for (int u = 0; u < kUsers && bank * kUsers + u < kExtras; ++u) {
            int extra = bank * kUsers + u, player = Map(data).player[u];
            SetActs(extra, false);
            if (player == kNone) continue;
            XINPUT_GAMEPAD pad;
            Seats::Read(extra, pad); // at rest, if it isn't there
            Press(pad, s_raw[extra]);
            Call<bool>(OFFSET_HALO3_PF_INPUT_READ, u, (void*)&s_raw[extra], false);
            Call(OFFSET_HALO3_PF_CONTROL_USER, player, u, u, dt, game_dt);
            Call(OFFSET_HALO3_PF_CONTROL_ACTION, u, (void*)Action(extra));
            Call(OFFSET_HALO3_PF_CONTROL_DONE, u);
            SetActs(extra, true);
        }

        memcpy(theirs, input, sizeof(theirs));
        memcpy(input, own_input, sizeof(own_input)), memcpy(flags, own_flags, sizeof(own_flags));
    }

    Halo3Entry(entry_control, OFFSET_HALO3_PF_CONTROL_UPDATE, void, control_update, float a0, float dt, float game_dt) {
        ((control_update_t)entry_control.m_pOriginal)(a0, dt, game_dt);
        s_dt = dt;
        auto data = Data();
        if (!Available() || !Multiplayer(data)) return;
        Sit(data);
        InEach(data, [&](int bank) { Control(data, bank, dt, game_dt); });
    }

    // The game's own step (0x18EB28) for its users: the strength now, then time goes on. Told only what's new: each
    // telling goes out to a controller.
    void Rumble(GameData data, int bank, float dt) {
        static XINPUT_VIBRATION s_told[kExtras];
        for (int u = 0; u < kUsers && bank * kUsers + u < kExtras; ++u) {
            auto rumble = data[SlotRumble] + u * kRumbleSize;
            auto motors = Call<unsigned long long>(OFFSET_HALO3_PF_RUMBLE, (void*)rumble);
            for (int i = 0; i < 8; ++i) *(float*)(rumble + 0x70 + i * 4) += dt;
            for (int i = 0; i < 2; ++i) *(float*)(rumble + 0x60 + i * 8) -= dt;
            int extra = bank * kUsers + u;
            XINPUT_VIBRATION now = {(WORD)motors, (WORD)(motors >> 16)};
            if (Map(data).player[u] == kNone) now = {};
            if (!memcmp(&now, &s_told[extra], sizeof(now))) continue;
            s_told[extra] = now;
            Seats::Rumble(extra, now);
        }
    }
}
