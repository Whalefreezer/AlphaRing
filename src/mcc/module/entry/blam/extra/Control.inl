// Part of a game's extra/Control.cpp, after its Extra.h. That gives:
//   EXTRA_CONTROL_UPDATE                          the hook's offset
//   struct InputScope { InputScope(int bank); }   while one lives, a bank's players' input is in place of the users'
//   void ReadInput(RawInput (&raw)[kUsers])       what the game makes of the controllers' states, for its users
//   void ControlUser(int player, int user, float dt, float game_dt, unsigned char* action)
//   unsigned long long StepRumble(unsigned char* rumble, float dt)   a user's: the strength now, then time goes on

#include <Xinput.h>
#include <cstdlib>
#include <cstring>

// The thread that runs the game: from the extra players' controllers to what they do, the way the game goes for its own
// users, and back to the controllers' motors.
namespace EXTRA_NAMESPACE {
    static float s_dt = 0;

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
        static RawInput s_raw[kBanks][kUsers];
        TakeBodies(data); // a new round begins between two ticks, and has thrown everyone's body away
        PreferencesScope preferences(bank);
        InputScope input(bank);
        for (int u = 0; u < kUsers && bank * kUsers + u < kExtras; ++u) {
            XINPUT_GAMEPAD pad;
            Seats::Read(bank * kUsers + u, pad); // at rest, if it isn't there
            Press(pad, s_raw[bank][u]);
        }
        ReadInput(s_raw[bank]);
        for (int u = 0; u < kUsers && bank * kUsers + u < kExtras; ++u) {
            int extra = bank * kUsers + u, player = Map(data).player[u];
            if (player != kNone) ControlUser(player, u, dt, game_dt, Action(extra));
            SetActs(extra, player != kNone);
        }
    }

    EXTRA_ENTRY(entry_control, EXTRA_CONTROL_UPDATE, void, control_update, float a0, float dt, float game_dt) {
        ((control_update_t)entry_control.m_pOriginal)(a0, dt, game_dt);
        s_dt = dt;
        auto data = Data();
        if (!Available() || !Multiplayer(data)) return;
        Sit(data);
        InEach(data, [&](int bank) { Control(data, bank, dt, game_dt); });
    }

    // Told only what's new: each telling goes out to a controller.
    void Rumble(GameData data, int bank, float dt) {
        static XINPUT_VIBRATION s_told[kExtras];
        for (int u = 0; u < kUsers && bank * kUsers + u < kExtras; ++u) {
            auto motors = StepRumble(data[SlotRumble] + u * kRumbleSize, dt);
            int extra = bank * kUsers + u;
            XINPUT_VIBRATION now = {(WORD)motors, (WORD)(motors >> 16)};
            if (Map(data).player[u] == kNone) now = {};
            if (!memcmp(&now, &s_told[extra], sizeof(now))) continue;
            s_told[extra] = now;
            Seats::Rumble(extra, now);
        }
    }
}
