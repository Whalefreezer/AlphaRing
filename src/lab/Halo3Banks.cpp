#include "Halo3Banks.h"

#ifdef ALPHARING_LAB

#include <cmath>
#include <cstring>
#include <mutex>
#include "mcc/module/entry/halo3/halo3.h"

namespace Lab { Body g_bodies[4]; }

namespace Lab::Banks {
    static constexpr int Total() {
        int size = 0;
        for (auto& block : kBlocks) size += block.size;
        return size;
    }
    static_assert(Total() <= kSize);

    unsigned char* GameData(__int64 module) {
        return *(unsigned char**)(__readgsqword(0x58) + 8ull * *(unsigned*)(module + 0xA39F9C));
    }

    void Save(unsigned char* tls, Bank& bank) {
        auto at = bank.data;
        for (auto& block : kBlocks) memcpy(at, *(unsigned char**)(tls + block.slot) + block.from, block.size), at += block.size;
    }

    void Load(unsigned char* tls, const Bank& bank) {
        auto at = bank.data;
        for (auto& block : kBlocks) memcpy(*(unsigned char**)(tls + block.slot) + block.from, at, block.size), at += block.size;
    }

    // The game hands its state to the thread that draws by copying it, once a frame. A bank must be drawn with the very
    // state it belongs to: arms holding a weapon that is gone crash the game. So each has a tag that goes along in the
    // copy, where the seats of the sixteenth player are (who never exists here).
    static constexpr int kTag = 0xD8 + 15, kKept = 8;
    static std::mutex s_mutex;
    static Bank s_kept[kKept];
    static unsigned char s_tags[kKept];

    bool Drawn(unsigned char* tls, Bank& bank) {
        unsigned char tag = (*(unsigned char**)(tls + kBlocks[0].slot))[kTag];
        std::lock_guard<std::mutex> lock(s_mutex);
        if (!tag || s_tags[tag % kKept] != tag) {
            if (auto lab = Lab::Get()) lab->log[13] = tag, lab->log[14] = s_tags[tag % kKept];
            return false;
        }
        memcpy(&bank, &s_kept[tag % kKept], sizeof(bank));
        return true;
    }

    static void Publish(unsigned char* tls, const Bank* bank) {
        static unsigned char s_tag = 0;
        auto& tag = (*(unsigned char**)(tls + kBlocks[0].slot))[kTag];
        if (!bank) { tag = 0; return; }
        if (!++s_tag) ++s_tag;
        std::lock_guard<std::mutex> lock(s_mutex);
        memcpy(&s_kept[s_tag % kKept], bank, sizeof(*bank));
        s_tags[s_tag % kKept] = tag = s_tag;
    }
}

// The thread that runs the game.
namespace Halo3::Entry::LabBanks {
    using namespace Lab::Banks;

    DefOffset(OFFSET_PLAYERS_UPDATE, 0xE444C)        // void (update*): hands each player their action for the tick
    DefOffset(OFFSET_CONTROL_UPDATE, 0xB414C)        // void (?, float dt, float game_dt): local players' input to actions
    DefOffset(OFFSET_TICK_EFFECTS, 0x1B331C)         // void (): in a tick, right after the first person weapons
    DefOffset(OFFSET_FRAME_FP, 0x2C0C5C)             // void (): the last per-player step of a frame
    // called only
    constexpr int kPlayerNew = 0xE20DC, kInputRead = 0x1871BC, kControlUser = 0xF66AC, kControlAction = 0xF7178,
                  kControlDone = 0xF9634, kDirector = 0x130E64, kObserver = 0x17E608, kHudUser = 0x2CF7F8,
                  kFpFrame = 0x2C2C58, kFpUnit = 0x2C4990, kFpTick = 0x2C2D14,
                  kControlUnit = 0xF76E4, kOutputUnit = 0xF7810;
    constexpr int kInput = 0x2229B54, kInputSize = 0x518, kInputBound = 0xC0, kInputBoundSize = 0x43 * 4,
                  kInputFlags = 0x2228BC0 + 0x23FC, kFpDirty = 0x46BBBB8;

    constexpr int kPlayerSize = 0x2F8, kActionSize = 0x88, kOptionsSize = 0xB8;

    static Bank s_first, s_second, s_fresh;     // players 1-4 while swapped out; 5-8; and as a match begins, for the second
    static bool s_has_fresh = false, s_on = false, s_new = false;
    static unsigned char s_action[kSeats][kActionSize];
    static bool s_has_action[kSeats];
    static float s_dt = 0;
    static unsigned char s_input[kSeats * kInputSize];

    template <class F> static void WithSecond(unsigned char* tls, F&& run) {
        Save(tls, s_first);
        Load(tls, s_second);
        run();
        Save(tls, s_second);
        Load(tls, s_first);
    }

    // Multiplayer only: a campaign is left alone.
    static bool Multiplayer(unsigned char* tls) {
        auto game = tls ? *(unsigned char**)(tls + 0x48) : nullptr;
        return game && game[0x10] == 2;
    }

    static unsigned char* Players(unsigned char* tls) { return *(unsigned char**)(*(unsigned char**)(tls + 0x10) + 0x48); }

    // Who sits in the second bank's seats. The mapping block comes first in a bank. Asked before every use of the bank:
    // another match may have begun, or a map be loading, since the last tick.
    static void Seat(unsigned char* tls) {
        auto map = s_second.data;
        s_on = false;
        auto players = Players(tls);
        if (!players) return;
        memset(map, 0xFF, 0xE8);
        *(int*)map = 0, *(int*)(map + 0xB4) = 0;
        memset(map + 0xD8, 0, 0x10);
        for (int u = 0; u < kSeats; ++u) {
            int index = kSeats + u;
            auto player = players + index * kPlayerSize;
            Lab::g_bodies[u].here = *(short*)player != 0;
            if (!Lab::g_bodies[u].here) continue;
            int datum = *(unsigned short*)player << 16 | index, unit = *(int*)(player + 0x28);
            *(int*)(map + 0x04 + u * 4) = *(int*)(map + 0x24 + u * 4) = *(int*)(map + 0xB8 + u * 4) = datum;
            *(int*)(map + 0x14 + u * 4) = *(int*)(map + 0xC8 + u * 4) = unit;
            *(int*)(map + 0x34 + index * 4) = *(int*)(map + 0x74 + index * 4) = u;
            map[0xD8 + index] = 1 << u;
            ++*(short*)map, ++*(short*)(map + 2);
            s_on = true;
        }
        if (s_on) *(short*)(map + 0xB4) = kSeats; // views: with four the HUD is laid out for a quarter, the shape of a cell
    }

    // The game's own form of a controller's state.
    static void Raw(const XINPUT_GAMEPAD& pad, unsigned char (&raw)[0x3C]) {
        static const WORD kButtons[16] = {0, 0, XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_LEFT,
            XINPUT_GAMEPAD_DPAD_RIGHT, XINPUT_GAMEPAD_START, XINPUT_GAMEPAD_BACK, XINPUT_GAMEPAD_LEFT_THUMB,
            XINPUT_GAMEPAD_RIGHT_THUMB, XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y,
            XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER};
        raw[0] = pad.bLeftTrigger, raw[1] = pad.bRightTrigger;
        for (int b = 0; b < 16; ++b) {
            bool down = b == 0 ? pad.bLeftTrigger > 60 : b == 1 ? pad.bRightTrigger > 60 : (pad.wButtons & kButtons[b]) != 0;
            raw[4 + b] = down ? raw[4 + b] < 255 ? raw[4 + b] + 1 : 255 : 0;          // frames held
            auto ms = (unsigned short*)(raw + 0x14) + b;
            *ms = down ? *ms < 60000 ? *ms + 16 : 60000 : 0;
        }
        short sticks[4] = {pad.sThumbLX, pad.sThumbLY, pad.sThumbRX, pad.sThumbRY};
        for (int i = 0; i < 4; ++i) if (abs(sticks[i]) < 6000) sticks[i] = 0;
        memcpy(raw + 0x34, sticks, 8);
    }

    Halo3Entry(entry_control, OFFSET_CONTROL_UPDATE, void, control_update, float a0, float dt, float game_dt) {
        ((control_update_t)entry_control.m_pOriginal)(a0, dt, game_dt);
        s_dt = dt;
        auto lab = Lab::Get();
        __int64 module = entry_control.m_target - entry_control.m_offset;
        auto tls = GameData(module);
        if (!lab || !Multiplayer(tls)) return;
        Seat(tls);
        if (!s_on) return;
        WithSecond(tls, [&] {
            auto input = (unsigned char*)(module + kInput);
            unsigned char first[sizeof(s_input)], flags[4];
            memcpy(first, input, sizeof(first)), memcpy(flags, (void*)(module + kInputFlags), 4);
            static bool s_has_input = false;
            if (!s_has_input) { // 16 buttons, each {ms, frames, handled, how far, asked for, taken by (none: FF)}
                memset(s_input, 0, sizeof(s_input));
                for (int u = 0; u < kSeats; ++u) for (int b = 0; b < 16; ++b) s_input[u * kInputSize + b * 12 + 9] = 0xFF;
                s_has_input = true;
            }
            for (int u = 0; u < kSeats; ++u) // what each button does: as player u's
                memcpy(s_input + u * kInputSize + kInputBound, first + u * kInputSize + kInputBound, kInputBoundSize);
            memcpy(input, s_input, sizeof(s_input));
            auto map = *(unsigned char**)(tls + 0x110);
            for (int u = 0; u < kSeats; ++u) {
                s_has_action[u] = false;
                int player = *(int*)(map + 4 + u * 4);
                if (player == -1) continue;
                static unsigned char s_raw[kSeats][0x3C];
                Raw(lab->pad[kSeats + u], s_raw[u]);
                ((bool (*)(int, void*, bool))(module + kInputRead))(u, s_raw[u], false);
                ((void (*)(int, int, int, float, float))(module + kControlUser))(player, u, u, dt, game_dt);
                ((void (*)(int, void*))(module + kControlAction))(u, s_action[u]);
                ((void (*)(int))(module + kControlDone))(u);
                s_has_action[u] = true;
            }
            memcpy(s_input, input, sizeof(s_input));
            memcpy(input, first, sizeof(first)), memcpy((void*)(module + kInputFlags), flags, 4);
        });
    }

    Halo3Entry(entry_update, OFFSET_PLAYERS_UPDATE, void, players_update, unsigned char* update) {
        auto lab = Lab::Get();
        __int64 module = entry_update.m_target - entry_update.m_offset;
        auto tls = GameData(module);
        if (!lab || !Multiplayer(tls)) return ((players_update_t)entry_update.m_pOriginal)(update);

        // A match's first tick: the seats' state before anyone has a body is what a new seat starts from.
        int time = *(int*)(*(unsigned char**)(tls + 0xC8) + 0xC);
        if (time < 2 || !s_has_fresh) {
            Save(tls, s_fresh), s_has_fresh = true;
            memcpy(&s_second, &s_fresh, sizeof(s_second));
            lab->log[4] = time, ++lab->log[5];
            if (!s_new) Lab::NewMatch(), s_new = true;
        } else {
            s_new = false;
        }

        auto players = Players(tls);
        auto options = *(unsigned char**)(tls + 0x48) + 0x200;
        for (int u = 0; u < kSeats && u < lab->bodies && *(short*)players; ++u) {
            int index = kSeats + u;
            auto player = players + index * kPlayerSize;
            if (*(short*)player) continue;
            // player 2's options (their armor, no gamertag), or player 1's, with a name and an id of their own, on no
            // known machine
            unsigned char mine[kOptionsSize];
            memcpy(mine, options + (*(short*)(players + kPlayerSize) ? kOptionsSize : 0), kOptionsSize);
            *(short*)(mine + 2) = -1; // no local user, no controller
            *(int*)(mine + 4) = -1;
            memset(mine + 8, 0, 6);
            *(long long*)(mine + 0x10) += 0x100 + u;
            wchar_t name[] = L"Player 5";
            name[7] += u;
            for (int at : {0x18, 0x90}) memcpy(mine + at, name, sizeof(name));
            lab->log[0] = ((int (*)(int, void*, bool))(module + kPlayerNew))(index, mine, true), ++lab->log[1];
            // present: the simulation drops players whose machine it doesn't know. No machine index: no seat.
            if (*(short*)player) memcpy(player + 0x14, players + 0x14, 6);
        }
        Seat(tls);
        for (int u = 0; u < kSeats; ++u) {
            if (!Lab::g_bodies[u].here || !s_has_action[u]) continue;
            memcpy(update + 0x10 + (kSeats + u) * kActionSize, s_action[u], kActionSize);
            *(int*)(update + 8) |= 1 << (kSeats + u);
        }
        memcpy(lab->action, update + 0x10, sizeof(lab->action));
        lab->log[2] = *(int*)(update + 8), ++lab->log[3], lab->log[6] = GetCurrentThreadId();
        ((players_update_t)entry_update.m_pOriginal)(update);
        Seat(tls); // bodies may have come or gone

        // What the game does when a seat gets another body, or loses it.
        auto held = [](int u) { return *(int*)(s_second.data + 0xE8 + u * 0x110 + 0xC0); };
        auto unit = [](int u) { return *(int*)(s_second.data + 0x14 + u * 4); };
        bool changed = false;
        for (int u = 0; u < kSeats; ++u) changed |= held(u) != unit(u);
        if (changed) WithSecond(tls, [&] {
            auto map = *(unsigned char**)(tls + 0x110);
            for (int u = 0; u < kSeats; ++u) {
                int now = *(int*)(map + 0x14 + u * 4);
                if (*(int*)(*(unsigned char**)(tls + 0xC0) + u * 0x110 + 0xC0) == now) continue;
                ((void (*)(int, int))(module + kControlUnit))(u, now);
                ((void (*)(int, int))(module + kOutputUnit))(u, now);
                ((bool (*)(int, int, bool))(module + kFpUnit))(u, now, true);
                lab->log[8] = now, ++lab->log[9];
            }
        });
    }

    Halo3Entry(entry_tick, OFFSET_TICK_EFFECTS, void, tick_effects) {
        ((tick_effects_t)entry_tick.m_pOriginal)();
        __int64 module = entry_tick.m_target - entry_tick.m_offset;
        auto tls = GameData(module);
        if (!Multiplayer(tls)) return;
        Seat(tls);
        if (!s_on) return;
        WithSecond(tls, [&] {
            auto map = *(unsigned char**)(tls + 0x110);
            for (int u = 0; u < kSeats; ++u)
                if (((bool (*)(int, int, bool))(module + kFpUnit))(u, *(int*)(map + 0xC8 + u * 4), false))
                    ((void (*)(int))(module + kFpTick))(u);
            ((tick_effects_t)entry_tick.m_pOriginal)();
        });
    }

    Halo3Entry(entry_frame, OFFSET_FRAME_FP, void, frame_fp) {
        __int64 module = entry_frame.m_target - entry_frame.m_offset;
        auto dirty = (char*)(module + kFpDirty);
        char was = *dirty;
        ((frame_fp_t)entry_frame.m_pOriginal)();
        auto tls = GameData(module);
        if (!Multiplayer(tls)) return;
        Seat(tls);
        if (!s_on) return Publish(tls, nullptr);
        LARGE_INTEGER a, b;
        QueryPerformanceCounter(&a);
        WithSecond(tls, [&] {
            auto map = *(unsigned char**)(tls + 0x110);
            ((void (*)(float))(module + kDirector))(s_dt);
            ((void (*)(float))(module + kObserver))(s_dt);
            for (int u = 0; u < kSeats; ++u) {
                if (*(int*)(map + 0xB8 + u * 4) == -1) continue;
                ((void (*)(void*, int, float))(module + kHudUser))(*(unsigned char**)(tls + 0xF0) + u * 0x28C8, u, s_dt);
            }
            for (int u = 0; u < kSeats; ++u) ((void (*)(int))(module + kFpFrame))(u);
            *dirty = was;
            ((frame_fp_t)entry_frame.m_pOriginal)();
        });
        Publish(tls, &s_second);
        QueryPerformanceCounter(&b);
        if (auto lab = Lab::Get()) lab->log[7] = b.QuadPart - a.QuadPart;
    }
}

#endif
