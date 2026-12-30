#include "Extra.h"

#include <cstring>

// The thread that runs the game (and Pose and Sway on it alone): first person arms.
namespace Halo3::Entry::Extra {
    EntryFeature("Halo 3 extra players: arms", OFFSET_HALO3_PV_INTERPOLATION, OFFSET_HALO3_PV_INTERPOLATE,
                 OFFSET_HALO3_PF_NODE_BLEND);
    static const bool s_part = Part(entry_feature_offsets);

    // ---- between two ticks
    //
    // MCC draws more often than the game ticks, and puts the arms somewhere between their poses of the last two ticks. It
    // keeps those by user, outside the game state, for four: with those alone everyone's arms would look like the last
    // one's. A tick writes only the newest of the store's four generations, and starts by clearing it.
    constexpr int kGenerations = 4, kGenerationSize = 0x1A23EF4;
    constexpr int kNodeSize = 0x34, kMaxNodes = 0xF0;
    constexpr int kHandSize = 0x33D4;        // the weapon, how many nodes, the nodes
    constexpr int kUserSize = 0x67AC, kUserScale = 0x67A8;
    constexpr int kPoses = 0x1A09E84;        // in a generation: the users'
    constexpr int kSways = 0x1A23D34 - kPoses, kSwaySize = 0x70, kSwayNode = 0x38; // ... and after them this
    constexpr int kPart = kGenerationSize - kPoses;

    static unsigned char s_own[kPart], s_theirs[kBanks][kGenerations][kPart];
    static int s_begun[kBanks]; // the generation each bank wrote last, from 1

    // The part of the store being written now, or null.
    static unsigned char* Writing(GameData data, int& generation) {
        auto store = *At<unsigned char*>(OFFSET_HALO3_PV_INTERPOLATION);
        auto which = data[SlotTick];
        if (!store || !which || !data.base[kInTick] || which[0] >= kGenerations) return nullptr;
        generation = which[0];
        return store + generation * (long long)kGenerationSize + kPoses;
    }

    void EnterArms(GameData data, int bank) {
        int g;
        auto now = Writing(data, g);
        if (!now) return;
        auto theirs = s_theirs[bank][g];
        if (s_begun[bank] != g + 1) {
            s_begun[bank] = g + 1;
            for (int u = 0; u < kUsers; ++u) {
                auto user = theirs + u * kUserSize;
                for (int hand = 0; hand < 2; ++hand) *(int*)(user + hand * kHandSize) = kNone, *(int*)(user + hand * kHandSize + 4) = 0;
                *(float*)(user + kUserScale) = 1;
            }
            memset(theirs + kSways, 0, kPart - kSways);
        }
        memcpy(s_own, now, kPart), memcpy(now, theirs, kPart);
    }

    void LeaveArms(GameData data, int bank) {
        int g;
        if (auto now = Writing(data, g)) memcpy(s_theirs[bank][g], now, kPart), memcpy(now, s_own, kPart);
    }

    // The two last ticks' poses, and how far between them this frame is. False: the game shows them as they are.
    static bool Between(const unsigned char*& from, const unsigned char*& to, float& t) {
        auto data = Data();
        auto which = data[SlotTick];
        if (!*At<char>(OFFSET_HALO3_PV_INTERPOLATE) || data.base[kInTick] || which[0] >= kGenerations || which[1] >= kGenerations)
            return false;
        from = s_theirs[t_bank][which[1]], to = s_theirs[t_bank][which[0]], t = *(float*)(which + 4);
        return true;
    }

    // The next two as the game's do it, from the bank's own.
    Halo3Entry(entry_pose, OFFSET_HALO3_PF_FP_POSE, bool, pose, int user, int weapon, int hand, unsigned char** nodes, int* count) {
        if (t_bank < 0) return ((pose_t)entry_pose.m_pOriginal)(user, weapon, hand, nodes, count);
        const unsigned char *from, *to;
        float t;
        if (user < 0 || user >= kUsers || hand < 0 || hand > 1 || !Between(from, to, t)) return false;
        int at = user * kUserSize + hand * kHandSize, n = *(int*)(to + at + 4);
        if (*(int*)(to + at) != weapon || *(int*)(from + at) != weapon || n <= 0 || n > kMaxNodes || *(int*)(from + at + 4) != n)
            return false;
        static thread_local unsigned char* s_out = nullptr; // read after this returns
        if (!s_out) s_out = new unsigned char[kUsers * 2 * kHandSize];
        auto out = s_out + (user * 2 + hand) * kHandSize;
        for (int i = 0; i < n; ++i) {
            int node = at + 8 + i * kNodeSize;
            Call(OFFSET_HALO3_PF_NODE_BLEND, (const void*)(from + node), (const void*)(to + node), t, (void*)(out + i * kNodeSize));
        }
        *nodes = out, *count = n;
        return true;
    }

    Halo3Entry(entry_sway, OFFSET_HALO3_PF_FP_SWAY, bool, sway, int user, void* out) {
        if (t_bank < 0) return ((sway_t)entry_sway.m_pOriginal)(user, out);
        const unsigned char *from, *to;
        float t;
        if (user < 0 || user >= kUsers || !Between(from, to, t)) return false;
        int at = kSways + user * kSwaySize + kSwayNode;
        if (!to[at] || to[at] != from[at]) return false;
        Call(OFFSET_HALO3_PF_NODE_BLEND, (const void*)(from + at + 4), (const void*)(to + at + 4), t, out);
        return true;
    }

    // ---- events
    //
    // Arms are told what their body does (fire, reload, strike) by looking for the body among the four users. With the
    // banks out of sight the extra players' arms would never move, so it's told to each that has the body, or the weapon.

    static bool Holds(const unsigned char* arms, int id, bool weapon) {
        for (int u = 0; u < kUsers; ++u, arms += kArmsSize)
            if (*(int*)(arms + 4) == id ||
                weapon && (*(int*)(arms + kArmsWeapon) == id || *(int*)(arms + kArmsWeapon + kArmsHandSize) == id)) return true;
        return false;
    }

    template <class F> static void InHolders(int id, bool weapon, F&& run) {
        auto data = Data();
        bool any = false;
        for (bool used : g_used) any |= used;
        if (id == kNone || !any || !OnGameThread() || !Multiplayer(data)) return run();
        int home = t_bank;
        bool ran = false;
        for (int b = -1; b < kBanks; ++b)
            if ((b < 0 || g_used[b]) && b != home && Holds((b < 0 ? g_own : g_banks[b]).Of(SlotArms), id, weapon))
                In(data, b, run), ran = true;
        if (!ran || Holds(data[SlotArms], id, weapon)) run();
    }

    Halo3Entry(entry_event, OFFSET_HALO3_PF_FP_EVENT, void, fp_event, int unit, int what, int event, int hand) {
        InHolders(unit, false, [&] { ((fp_event_t)entry_event.m_pOriginal)(unit, what, event, hand); });
    }

    Halo3Entry(entry_hide, OFFSET_HALO3_PF_FP_HIDE, void, fp_hide, int unit, bool hide) {
        InHolders(unit, false, [&] { ((fp_hide_t)entry_hide.m_pOriginal)(unit, hide); });
    }

    Halo3Entry(entry_gone, OFFSET_HALO3_PF_FP_OBJECT_GONE, void, fp_gone, int object) {
        InHolders(object, true, [&] { ((fp_gone_t)entry_gone.m_pOriginal)(object); });
    }
}
