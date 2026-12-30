#include "Extra.h"

namespace Halo3::Entry::Extra {
    EntryFeature("Halo 3 extra players: arms", OFFSET_HALO3_PV_INTERPOLATION, OFFSET_HALO3_PV_INTERPOLATE,
                 OFFSET_HALO3_PF_NODE_BLEND, OFFSET_HALO3_PF_FP_POSE, OFFSET_HALO3_PF_FP_SWAY,
                 OFFSET_HALO3_PF_FP_EVENT, OFFSET_HALO3_PF_FP_HIDE, OFFSET_HALO3_PF_FP_OBJECT_GONE);
    static const bool s_part = Part(entry_feature_offsets);

    constexpr int kGenerationSize = 0x1A23EF4, kPoses = 0x1A09E84;
    constexpr int kSwaySize = 0x70, kSwayNode = 0x38;
    static bool InTick(GameData data) { return data.base[kInTick]; }
}

#define EXTRA_INTERPOLATION OFFSET_HALO3_PV_INTERPOLATION
#define EXTRA_INTERPOLATE *At<char>(OFFSET_HALO3_PV_INTERPOLATE)
#define EXTRA_NODE_BLEND OFFSET_HALO3_PF_NODE_BLEND
#define EXTRA_FP_POSE OFFSET_HALO3_PF_FP_POSE
#define EXTRA_FP_SWAY OFFSET_HALO3_PF_FP_SWAY
#define EXTRA_FP_EVENT OFFSET_HALO3_PF_FP_EVENT
#define EXTRA_FP_HIDE OFFSET_HALO3_PF_FP_HIDE
#define EXTRA_FP_OBJECT_GONE OFFSET_HALO3_PF_FP_OBJECT_GONE
#include "mcc/module/entry/blam/extra/Arms.inl"
