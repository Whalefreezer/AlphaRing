#include "Halo3Banks.h"

#ifdef ALPHARING_LAB

#include <cmath>
#include <cstring>
#include <mutex>
#include "mcc/module/entry/halo3/halo3.h"

namespace Lab { Body g_bodies[kExtras]; }

namespace Lab::Banks {
    static constexpr int Total() {
        int size = 0;
        for (auto& block : kBlocks) size += block.size;
        return size;
    }
    static_assert(Total() <= kSize);

    static constexpr int At(int slot) { // where a block is in a bank
        int at = 0;
        for (auto& block : kBlocks) {
            if (block.slot == slot) return at;
            at += block.size;
        }
        return -1;
    }

    thread_local int t_bank = -1;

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
    static Bank s_kept[kKept][kBanks];
    static unsigned char s_tags[kKept];

    bool Drawn(unsigned char* tls, Bank (&banks)[kBanks]) {
        unsigned char tag = (*(unsigned char**)(tls + kBlocks[0].slot))[kTag];
        std::lock_guard<std::mutex> lock(s_mutex);
        if (!tag || s_tags[tag % kKept] != tag) {
            if (auto lab = Lab::Get()) lab->log[13] = tag, lab->log[14] = s_tags[tag % kKept];
            return false;
        }
        memcpy(banks, s_kept[tag % kKept], sizeof(banks));
        return true;
    }

    static void Publish(unsigned char* tls, const Bank* banks) { // all of them
        static unsigned char s_tag = 0;
        auto& tag = (*(unsigned char**)(tls + kBlocks[0].slot))[kTag];
        if (!banks) { tag = 0; return; }
        if (!++s_tag) ++s_tag;
        std::lock_guard<std::mutex> lock(s_mutex);
        memcpy(s_kept[s_tag % kKept], banks, sizeof(s_kept[0]));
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
    DefOffset(OFFSET_FP_EVENT, 0x2C1E60)             // void (unit, ?, int event, int hand): fire, reload, melee...
    DefOffset(OFFSET_FP_HIDE, 0x2C1D70)              // void (unit, bool)
    DefOffset(OFFSET_FP_GONE, 0x2C1A5C)              // void (object): a weapon or unit is deleted
    DefOffset(OFFSET_POSE, 0x184B08)                 // bool (user, weapon, hand, node**, int* count): arms between two ticks
    DefOffset(OFFSET_SWAY, 0x184D64)                 // bool (user, node*): what they do to the camera
    // called only
    constexpr int kPlayerNew = 0xE20DC, kInputRead = 0x1871BC, kControlUser = 0xF66AC, kControlAction = 0xF7178,
                  kControlDone = 0xF9634, kDirector = 0x130E64, kObserver = 0x17E608, kHudUser = 0x2CF7F8,
                  kFpFrame = 0x2C2C58, kFpUnit = 0x2C4990, kFpTick = 0x2C2D14,
                  kControlUnit = 0xF76E4, kOutputUnit = 0xF7810;
    constexpr int kInput = 0x2229B54, kInputSize = 0x518, kInputBound = 0xC0, kInputBoundSize = 0x43 * 4,
                  kInputFlags = 0x2228BC0 + 0x23FC, kFpDirty = 0x46BBBB8;

    constexpr int kPlayerSize = 0x2F8, kActionSize = 0x88, kOptionsSize = 0xB8;

    static Bank s_first, s_bank[kBanks], s_fresh; // the seats' while swapped out; the others'; and as a match begins
    static bool s_has_fresh = false, s_any = false, s_on[kBanks], s_new = false;
    static unsigned char s_action[Lab::kExtras][kActionSize];
    static bool s_has_action[Lab::kExtras];
    static float s_dt = 0;
    static unsigned char s_input[kBanks][kSeats * kInputSize];

    // MCC draws more often than the game ticks, and puts the arms somewhere between their poses of the last two ticks. It
    // keeps those by user, outside the game's state, for four: players beyond them need their own, or everyone's arms look
    // like the last one's. A tick writes only the newest of the four generations and starts by clearing it.
    namespace Poses {
        constexpr int kStore = 0xA5D358, kGeneration = 0x1A23EF4, kArms = 0x1A09E84, kUser = 0x67AC, kHand = 0x33D4,
                      kSways = 0x1A23D34 - kArms, kSway = 0x70, kSize = kGeneration - kArms, kNode = 0x34, kNodes = 0xF0,
                      kSmooth = 0x8A2E71, kBlend = 0x183DC0; // void (node* from, node* to, float, node* out)
        static unsigned char s_first[kSize], s_own[kBanks][4][kSize];
        static int s_begun[kBanks] = {-1, -1};

        // The generation being written, or none.
        static unsigned char* Now(__int64 module, unsigned char* tls, int& generation) {
            auto store = *(unsigned char**)(module + kStore);
            auto which = *(unsigned char**)(tls + 0x88);
            if (!store || !which || !tls[0x5D8] || which[0] > 3) return nullptr;
            return store + (generation = which[0]) * (long long)kGeneration + kArms;
        }

        static void Enter(__int64 module, unsigned char* tls, int bank) {
            int g;
            auto now = Now(module, tls, g);
            if (!now) return;
            if (s_begun[bank] != g) {
                s_begun[bank] = g;
                auto own = s_own[bank][g];
                for (int u = 0; u < kSeats; ++u) {
                    for (int h = 0; h < 2; ++h) *(int*)(own + u * kUser + h * kHand) = -1, *(int*)(own + u * kUser + h * kHand + 4) = 0;
                    *(float*)(own + u * kUser + 0x67A8) = 1;
                }
                memset(own + kSways, 0, kSize - kSways);
            }
            memcpy(s_first, now, kSize), memcpy(now, s_own[bank][g], kSize);
        }

        static void Leave(__int64 module, unsigned char* tls, int bank) {
            int g;
            if (auto now = Now(module, tls, g)) memcpy(s_own[bank][g], now, kSize), memcpy(now, s_first, kSize);
        }

        using blend_t = void (*)(const void*, const void*, float, void*);

        // The two last ticks', and how far between them. False: as they are, the game says.
        static bool Between(__int64 module, const unsigned char*& from, const unsigned char*& to, float& t) {
            auto tls = GameData(module);
            auto which = *(unsigned char**)(tls + 0x88);
            if (!*(char*)(module + kSmooth) || tls[0x5D8] || which[0] > 3 || which[1] > 3) return false;
            from = s_own[t_bank][which[1]], to = s_own[t_bank][which[0]], t = *(float*)(which + 4);
            return true;
        }
    }

    // Runs with a bank in place (-1: the game's own), from within another's too.
    template <class F> static void In(__int64 module, unsigned char* tls, int bank, F&& run) {
        int was = t_bank;
        if (was == bank) return run();
        auto change = [&](int from, int to) {
            Save(tls, from < 0 ? s_first : s_bank[from]);
            if (from >= 0) Poses::Leave(module, tls, from);
            Load(tls, to < 0 ? s_first : s_bank[to]);
            if (to >= 0) Poses::Enter(module, tls, to);
            t_bank = to;
        };
        if (was >= 0 && bank >= 0) change(was, -1), change(-1, bank);
        else change(was, bank);
        run();
        if (was >= 0 && bank >= 0) change(bank, -1), change(-1, was);
        else change(bank, was);
    }

    template <class F> static void InEach(__int64 module, unsigned char* tls, F&& run) {
        for (int b = 0; b < kBanks; ++b) if (s_on[b]) In(module, tls, b, [&] { run(b); });
    }

    // Multiplayer only: a campaign is left alone.
    static bool Multiplayer(unsigned char* tls) {
        auto game = tls ? *(unsigned char**)(tls + 0x48) : nullptr;
        return game && game[0x10] == 2;
    }

    static unsigned char* Players(unsigned char* tls) { return *(unsigned char**)(*(unsigned char**)(tls + 0x10) + 0x48); }

    // Who sits in the banks' seats. The mapping block comes first in a bank. Asked before every use of a bank: another
    // match may have begun, or a map be loading, since the last tick.
    static void Seat(unsigned char* tls) {
        s_any = false;
        for (bool& on : s_on) on = false;
        auto players = Players(tls);
        if (!players) return;
        for (int b = 0; b < kBanks; ++b) {
            auto map = s_bank[b].data;
            memset(map, 0xFF, 0xE8);
            *(int*)map = 0, *(int*)(map + 0xB4) = 0;
            memset(map + 0xD8, 0, 0x10);
            for (int u = 0; u < kSeats; ++u) {
                int extra = b * kSeats + u, index = kSeats + extra;
                auto player = players + index * kPlayerSize;
                Lab::g_bodies[extra].here = *(short*)player != 0;
                if (!Lab::g_bodies[extra].here) continue;
                int datum = *(unsigned short*)player << 16 | index, unit = *(int*)(player + 0x28);
                *(int*)(map + 0x04 + u * 4) = *(int*)(map + 0x24 + u * 4) = *(int*)(map + 0xB8 + u * 4) = datum;
                *(int*)(map + 0x14 + u * 4) = *(int*)(map + 0xC8 + u * 4) = unit;
                *(int*)(map + 0x34 + index * 4) = *(int*)(map + 0x74 + index * 4) = u;
                map[0xD8 + index] = 1 << u;
                ++*(short*)map, ++*(short*)(map + 2);
                s_any = s_on[b] = true;
            }
            if (s_on[b]) *(short*)(map + 0xB4) = kSeats; // views: with four the HUD is laid out for a quarter, a cell's shape
        }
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
        if (!s_any) return;
        InEach(module, tls, [&](int b) {
            auto input = (unsigned char*)(module + kInput);
            unsigned char first[sizeof(s_input[0])], flags[4];
            memcpy(first, input, sizeof(first)), memcpy(flags, (void*)(module + kInputFlags), 4);
            static bool s_has_input = false;
            if (!s_has_input) { // 16 buttons, each {ms, frames, handled, how far, asked for, taken by (none: FF)}
                memset(s_input, 0, sizeof(s_input));
                for (auto& bank : s_input) for (int u = 0; u < kSeats; ++u) for (int i = 0; i < 16; ++i)
                    bank[u * kInputSize + i * 12 + 9] = 0xFF;
                s_has_input = true;
            }
            for (int u = 0; u < kSeats; ++u) // what each button does: as player 1's (an empty seat has only the default)
                memcpy(s_input[b] + u * kInputSize + kInputBound, first + kInputBound, kInputBoundSize);
            memcpy(input, s_input[b], sizeof(s_input[b]));
            auto map = *(unsigned char**)(tls + 0x110);
            for (int u = 0; u < kSeats; ++u) {
                int extra = b * kSeats + u;
                s_has_action[extra] = false;
                int player = *(int*)(map + 4 + u * 4);
                if (player == -1) continue;
                static unsigned char s_raw[Lab::kExtras][0x3C];
                Raw(lab->pad[kSeats + extra], s_raw[extra]);
                ((bool (*)(int, void*, bool))(module + kInputRead))(u, s_raw[extra], false);
                ((void (*)(int, int, int, float, float))(module + kControlUser))(player, u, u, dt, game_dt);
                ((void (*)(int, void*))(module + kControlAction))(u, s_action[extra]);
                ((void (*)(int))(module + kControlDone))(u);
                s_has_action[extra] = true;
            }
            memcpy(s_input[b], input, sizeof(s_input[b]));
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
            for (auto& bank : s_bank) memcpy(&bank, &s_fresh, sizeof(bank));
            lab->log[4] = time, ++lab->log[5];
            if (!s_new) Lab::NewMatch(), s_new = true;
        } else {
            s_new = false;
        }

        auto players = Players(tls);
        auto options = *(unsigned char**)(tls + 0x48) + 0x200;
        for (int u = 0; u < Lab::kExtras && u < lab->bodies && *(short*)players; ++u) {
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
            wchar_t name[] = L"Player 1";
            name[7] += (lab->seats > 0 && lab->seats < kSeats ? lab->seats : kSeats) + u;
            for (int at : {0x18, 0x90}) memcpy(mine + at, name, sizeof(name));
            lab->log[0] = ((int (*)(int, void*, bool))(module + kPlayerNew))(index, mine, true), ++lab->log[1];
            // present: the simulation drops players whose machine it doesn't know. No machine index: no seat.
            if (*(short*)player) memcpy(player + 0x14, players + 0x14, 6);
        }
        Seat(tls);
        for (int u = 0; u < Lab::kExtras; ++u) {
            if (!Lab::g_bodies[u].here || !s_has_action[u]) continue;
            memcpy(update + 0x10 + (kSeats + u) * kActionSize, s_action[u], kActionSize);
            *(int*)(update + 8) |= 1 << (kSeats + u);
        }
        memcpy(lab->action, update + 0x10, sizeof(lab->action));
        lab->log[2] = *(int*)(update + 8), ++lab->log[3], lab->log[6] = GetCurrentThreadId();
        ((players_update_t)entry_update.m_pOriginal)(update);
        Seat(tls); // bodies may have come or gone

        // What the game does when a seat gets another body, or loses it.
        auto held = [](int b, int u) { return *(int*)(s_bank[b].data + At(0xC0) + u * 0x110 + 0xC0); };
        auto unit = [](int b, int u) { return *(int*)(s_bank[b].data + 0x14 + u * 4); };
        for (int b = 0; b < kBanks; ++b) {
            bool changed = false;
            for (int u = 0; u < kSeats; ++u) changed |= held(b, u) != unit(b, u);
            if (changed) In(module, tls, b, [&] {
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
    }

    Halo3Entry(entry_tick, OFFSET_TICK_EFFECTS, void, tick_effects) {
        ((tick_effects_t)entry_tick.m_pOriginal)();
        __int64 module = entry_tick.m_target - entry_tick.m_offset;
        auto tls = GameData(module);
        if (!Multiplayer(tls)) return;
        Seat(tls);
        InEach(module, tls, [&](int) {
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
        Lab::Sound::Frame(module);
        if (!s_any) return Publish(tls, nullptr);
        LARGE_INTEGER a, b;
        QueryPerformanceCounter(&a);
        InEach(module, tls, [&](int b) {
            auto map = *(unsigned char**)(tls + 0x110);
            ((void (*)(float))(module + kDirector))(s_dt);
            ((void (*)(float))(module + kObserver))(s_dt);
            for (int u = 0; u < kSeats; ++u) {
                if (*(int*)(map + 0xB8 + u * 4) == -1) continue;
                ((void (*)(void*, int, float))(module + kHudUser))(*(unsigned char**)(tls + 0xF0) + u * 0x28C8, u, s_dt);
            }
            for (int u = 0; u < kSeats; ++u) ((void (*)(int))(module + kFpFrame))(u);
            for (int u = 0; u < kSeats; ++u)
                Lab::Sound::Listen(module, b * kSeats + u, *(int*)(map + 0xB8 + u * 4) == -1 ? nullptr :
                                   *(unsigned char**)(tls + 0x578) + u * 0x3D0);
            *dirty = was;
            ((frame_fp_t)entry_frame.m_pOriginal)();
        });
        Publish(tls, s_bank);
        QueryPerformanceCounter(&b);
        if (auto lab = Lab::Get()) lab->log[7] = b.QuadPart - a.QuadPart;
    }

    // Arms are told what their body does by looking for the body among the four users: with the banks out of sight, a
    // player beyond the seats would fire, reload and strike without their arms moving.
    static int Holder(const unsigned char* arms, int id, bool weapon) {
        for (int u = 0; u < kSeats; ++u, arms += 0x2430)
            if (*(int*)(arms + 4) == id || weapon && (*(int*)(arms + 0x3C) == id || *(int*)(arms + 0x3C + 0x11BC) == id)) return u;
        return -1;
    }

    template <class F> static void InHolders(__int64 module, int id, bool weapon, F&& run) {
        auto tls = GameData(module);
        if (id == -1 || !s_any || GetCurrentThreadId() != (DWORD)Lab::Get()->log[6] || !Multiplayer(tls)) return run();
        auto arms = [&](int b) {
            return b == t_bank ? *(unsigned char**)(tls + 0x568) : (b < 0 ? s_first : s_bank[b]).data + At(0x568);
        };
        int home = t_bank;
        bool ran = false;
        for (int b = -1; b < kBanks; ++b)
            if ((b < 0 || s_on[b]) && b != home && Holder(arms(b), id, weapon) >= 0) In(module, tls, b, run), ran = true;
        if (!ran || Holder(arms(home), id, weapon) >= 0) run();
    }

    Halo3Entry(entry_event, OFFSET_FP_EVENT, void, fp_event, int unit, int what, int event, int hand) {
        InHolders(entry_event.m_target - entry_event.m_offset, unit, false,
                  [&] { ((fp_event_t)entry_event.m_pOriginal)(unit, what, event, hand); });
    }

    Halo3Entry(entry_hide, OFFSET_FP_HIDE, void, fp_hide, int unit, bool hide) {
        InHolders(entry_hide.m_target - entry_hide.m_offset, unit, false,
                  [&] { ((fp_hide_t)entry_hide.m_pOriginal)(unit, hide); });
    }

    Halo3Entry(entry_gone, OFFSET_FP_GONE, void, fp_gone, int object) {
        InHolders(entry_gone.m_target - entry_gone.m_offset, object, true,
                  [&] { ((fp_gone_t)entry_gone.m_pOriginal)(object); });
    }

    // As the game's, from the bank's own poses.
    Halo3Entry(entry_pose, OFFSET_POSE, bool, pose, int user, int weapon, int hand, unsigned char** nodes, int* count) {
        if (t_bank < 0) return ((pose_t)entry_pose.m_pOriginal)(user, weapon, hand, nodes, count);
        __int64 module = entry_pose.m_target - entry_pose.m_offset;
        const unsigned char *from, *to;
        float t;
        if (user < 0 || user >= kSeats || hand < 0 || hand > 1 || !Poses::Between(module, from, to, t)) return false;
        int at = user * Poses::kUser + hand * Poses::kHand, n = *(int*)(to + at + 4);
        if (*(int*)(to + at) != weapon || *(int*)(from + at) != weapon || n <= 0 || n > Poses::kNodes || *(int*)(from + at + 4) != n)
            return false;
        static thread_local unsigned char* s_out = nullptr;
        if (!s_out) s_out = new unsigned char[kSeats * 2 * Poses::kHand];
        auto out = s_out + (user * 2 + hand) * Poses::kHand;
        for (int i = 0; i < n; ++i)
            ((Poses::blend_t)(module + Poses::kBlend))(from + at + 8 + i * Poses::kNode, to + at + 8 + i * Poses::kNode, t,
                                                      out + i * Poses::kNode);
        *nodes = out, *count = n;
        return true;
    }

    Halo3Entry(entry_sway, OFFSET_SWAY, bool, sway, int user, void* out) {
        if (t_bank < 0) return ((sway_t)entry_sway.m_pOriginal)(user, out);
        __int64 module = entry_sway.m_target - entry_sway.m_offset;
        const unsigned char *from, *to;
        float t;
        if (user < 0 || user >= kSeats || !Poses::Between(module, from, to, t)) return false;
        int at = Poses::kSways + user * Poses::kSway + 0x38;
        if (!to[at] || to[at] != from[at]) return false;
        ((Poses::blend_t)(module + Poses::kBlend))(from + at + 4, to + at + 4, t, out);
        return true;
    }
}

#endif
