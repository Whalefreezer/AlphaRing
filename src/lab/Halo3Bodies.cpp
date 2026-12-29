#include "Lab.h"

#ifdef ALPHARING_LAB

// Step 2: players beyond the four seats. The simulation holds 16, and each tick it is handed one `update` with an action
// (look, move, buttons) for every player: the local four's, and those of players on other machines. A player made here
// belongs to no seat, as if on another machine, and gets an action from a pad the game doesn't know about.
#include <cmath>
#include "mcc/module/entry/halo3/halo3.h"

namespace Lab { Body g_bodies[4]; }

namespace Halo3::Entry::LabBodies {
    DefOffset(OFFSET_PLAYERS_UPDATE, 0xE444C)
    DefOffset(OFFSET_PLAYER_NEW, 0xE20DC)

    constexpr int kSeats = 4, kPlayerSize = 0x2F8, kActionSize = 0x88, kOptionsSize = 0xB8;

    static float Axis(short value) {
        float v = value / 32767.0f;
        return fabsf(v) < 0.2f ? 0.0f : v;
    }

    Halo3Entry(entry_update, OFFSET_PLAYERS_UPDATE, void, players_update, unsigned char* update) {
        auto lab = Lab::Get();
        __int64 module = entry_update.m_target - entry_update.m_offset;
        auto tls = *(unsigned char**)(__readgsqword(0x58) + 8ull * *(unsigned*)(module + 0xA39F9C));
        if (!lab || !tls) return ((players_update_t)entry_update.m_pOriginal)(update);

        auto players = *(unsigned char**)(*(unsigned char**)(tls + 0x10) + 0x48);
        auto options = *(unsigned char**)(tls + 0x48) + 0x200;
        for (int i = 0; i < 4; ++i) {
            int index = kSeats + i;
            auto player = players + index * kPlayerSize;
            auto& body = Lab::g_bodies[i];
            bool exists = *(short*)player != 0;
            if (!exists && i < lab->bodies && *(short*)players) {
                // player 2's options (their armor, no gamertag) with a name and an id of their own, on no known machine
                unsigned char mine[kOptionsSize];
                memcpy(mine, options + kOptionsSize, kOptionsSize);
                *(short*)(mine + 2) = -1; // no local user, no controller
                *(int*)(mine + 4) = -1;
                memset(mine + 8, 0, 6);
                *(long long*)(mine + 0x10) += 0x100 + i;
                for (int at : {0x18, 0x90}) ((wchar_t*)(mine + at))[7] = L'5' + i; // "Player 2"
                int made = ((int (*)(int, void*, bool))(module + OFFSET_PLAYER_NEW))(index, mine, true);
                lab->log[0] = made, ++lab->log[1];
                exists = *(short*)player != 0;
                // present: the simulation drops players whose machine it doesn't know. No machine index: no seat.
                if (exists) memcpy(player + 0x14, players + 0x14, 6);
            }
            body.here = exists;
            if (!exists) continue;

            memcpy(body.eye, player + 0x4C, 12);
            body.eye[2] += 0.2575f;
            int unit = *(int*)(player + 0x28);
            lab->log[8 + i * 2] = unit, lab->log[9 + i * 2] = *(unsigned*)(player + 4);
            if (unit == -1) continue;
            auto objects = *(unsigned char**)(*(unsigned char**)(tls + 0x38) + 0x48);
            auto object = *(unsigned char**)(objects + (unsigned short)unit * 0x18 + 0x10);
            if (!object) continue;

            static int s_unit[4] = {-1, -1, -1, -1};
            static WORD s_last[4];
            auto& pad = lab->pad[index];
            WORD held = pad.wButtons, pressed = held & ~s_last[i];
            s_last[i] = held;
            if (s_unit[i] != unit) { // just spawned: face the way the game put them
                auto aim = (float*)(object + 0x194);
                s_unit[i] = unit, body.yaw = atan2f(aim[1], aim[0]), body.pitch = 0;
            }
            body.yaw -= Axis(pad.sThumbRX) * 0.05f;
            body.yaw = fmodf(body.yaw + 6.2831853f, 6.2831853f);
            body.pitch = fmaxf(-1.4f, fminf(1.4f, body.pitch + Axis(pad.sThumbRY) * 0.03f));

            auto action = update + 0x10 + index * kActionSize;
            action[0] = 1, action[1] = object[0x20C];
            *(float*)(action + 0x10) = body.yaw;
            *(float*)(action + 0x14) = body.pitch;
            *(float*)(action + 0x18) = Axis(pad.sThumbLY);
            *(float*)(action + 0x1C) = -Axis(pad.sThumbLX);
            // The bits the game sets for player 1's default layout, read from their action.
            unsigned control = 0, act = 0;
            if (held & XINPUT_GAMEPAD_LEFT_THUMB) control |= 0x1; // crouch
            if (held & XINPUT_GAMEPAD_A) control |= 0x2, *(float*)(action + 0x38) = 1;
            if (pad.bRightTrigger > 60) control |= 0x80040, *(float*)(action + 0x30) = 1;
            if (pad.bLeftTrigger > 60) control |= 0x21100800, *(float*)(action + 0x34) = 1; // grenade
            if (pressed & XINPUT_GAMEPAD_B) act |= 0x30;     // melee
            if (pressed & XINPUT_GAMEPAD_X) act |= 0x3033;   // reload
            *(unsigned*)(action + 0x8) = control;
            *(unsigned*)(action + 0x40) = act;
            memcpy(action + 0x44, object + 0x264, 4); // weapon set, primary, secondary: an action with both the same is refused
            if (pressed & XINPUT_GAMEPAD_Y) {
                char other = action[0x46] == 0 ? 1 : 0;
                if (*(int*)(object + 0x268 + other * 4) != -1) action[0x46] = other, *(unsigned*)(action + 0x40) |= 0x300;
            }
            *(short*)(action + 0x48) = (char)object[0x293];
            *(short*)(action + 0x4A) = -1;
            memset(action + 0x50, 0xFF, 0x14); // nothing to interact with, no one to lunge at or aim at
            *(int*)(update + 8) |= 1 << index;
        }
        memcpy(lab->action, update + 0x10, sizeof(lab->action));
        lab->log[2] = *(int*)(update + 8), ++lab->log[3];
        ((players_update_t)entry_update.m_pOriginal)(update);
    }
}

#endif
