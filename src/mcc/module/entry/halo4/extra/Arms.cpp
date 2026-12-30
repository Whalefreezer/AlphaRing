#include "Extra.h"

#include "mcc/module/entry/PreservingThunk.h"

namespace Halo4::Entry::Extra {
    EntryFeature("Halo 4 extra players: arms", OFFSET_HALO4_PV_INTERPOLATION,
                 OFFSET_HALO4_PF_NODE_BLEND, OFFSET_HALO4_PF_FP_POSE, OFFSET_HALO4_PF_FP_SWAY,
                 OFFSET_HALO4_PF_FP_EVENT, OFFSET_HALO4_PF_FP_HIDE, OFFSET_HALO4_PF_FP_OBJECT_GONE);
    static const bool s_part = Part(entry_feature_offsets);

    constexpr int kGenerationSize = 0x1A2F834, kPoses = 0x1A15604;
    constexpr int kSwaySize = 0xE0, kSwayNode = 0x38; // four each; the last two are directions, not nodes
    static bool InTick(GameData data) { return data[SlotTick][3]; }
}

#define EXTRA_INTERPOLATION OFFSET_HALO4_PV_INTERPOLATION
#define EXTRA_INTERPOLATE data[SlotTick][2]
#define EXTRA_NODE_BLEND OFFSET_HALO4_PF_NODE_BLEND
#define EXTRA_FP_POSE OFFSET_HALO4_PF_FP_POSE
#define EXTRA_FP_SWAY OFFSET_HALO4_PF_FP_SWAY
#define EXTRA_FP_EVENT OFFSET_HALO4_PF_FP_EVENT
#define EXTRA_FP_HIDE OFFSET_HALO4_PF_FP_HIDE
#define EXTRA_FP_OBJECT_GONE OFFSET_HALO4_PF_FP_OBJECT_GONE
#include "mcc/module/entry/blam/extra/Arms.inl"

namespace Halo4::Entry::Extra {
    // The smoothed directions, likewise. (A leaf function, whose callers count on it leaving registers alone.)
    PreservedEntry(entry_direction, Halo4SplitscreenEntrySet(), OFFSET_HALO4_PF_FP_DIRECTION, direction, void* user, void* which,
                   void* out, void*, __int64) {
        int u = (int)(long long)user, w = (int)(long long)which;
        if (t_bank < 0) return ((bool(*)(int, int, void*))entry_direction.m_pOriginal)(u, w, out);
        const unsigned char *from, *to;
        float t;
        if (u < 0 || u >= kUsers || !Between(from, to, t)) return false;
        int at = kSways + u * kSwaySize + w * 0x38;
        if (!to[at] || to[at] != from[at]) return false;
        if (out) for (int i = 0; i < 3; ++i)
            ((float*)out)[i] = ((float*)(from + at + 0x2C))[i] * (1 - t) + ((float*)(to + at + 0x2C))[i] * t;
        return true;
    }
}
