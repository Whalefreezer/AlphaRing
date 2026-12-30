#include "mcc/module/entry/PreservingThunk.h"

namespace EXTRA_NAMESPACE {
    EntryFeature(EXTRA_NAME " extra players: arms", AT(PV_INTERPOLATION),
                 AT(PF_NODE_BLEND), AT(PF_FP_POSE), AT(PF_FP_SWAY),
                 AT(PF_FP_EVENT), AT(PF_FP_HIDE), AT(PF_FP_OBJECT_GONE));
    static const bool s_part = Part(entry_feature_offsets);

    constexpr int kSwaySize = 0xE0, kSwayNode = 0x38; // four each; the last two are directions, not nodes
    static bool InTick(GameData data) { return data[SlotTick][3]; }
}

#define EXTRA_INTERPOLATION AT(PV_INTERPOLATION)
#define EXTRA_INTERPOLATE data[SlotTick][2]
#define EXTRA_NODE_BLEND AT(PF_NODE_BLEND)
#define EXTRA_FP_POSE AT(PF_FP_POSE)
#define EXTRA_FP_SWAY AT(PF_FP_SWAY)
#define EXTRA_FP_EVENT AT(PF_FP_EVENT)
#define EXTRA_FP_HIDE AT(PF_FP_HIDE)
#define EXTRA_FP_OBJECT_GONE AT(PF_FP_OBJECT_GONE)
#include "mcc/module/entry/blam/extra/Arms.inl"

namespace EXTRA_NAMESPACE {
    // The smoothed directions, likewise. (A leaf function, whose callers count on it leaving registers alone.)
    PreservedEntry(entry_direction, EXTRA_ENTRIES, AT(PF_FP_DIRECTION), direction, void* user, void* which,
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
