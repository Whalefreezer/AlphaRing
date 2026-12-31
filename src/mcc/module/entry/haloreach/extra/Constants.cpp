#include "Extra.h"

namespace HaloReach::Entry::Extra {
    EntryFeature("Reach extra players: constants", OFFSET_HALOREACH_PV_CONSTANT_BUFFERS,
                 OFFSET_HALOREACH_PF_CONSTANTS_WRITE,
                 OFFSET_HALOREACH_PF_CONSTANTS_SEND);
    static const bool s_part = Part(entry_feature_offsets);
}

#define EXTRA_CONSTANTS_WRITE OFFSET_HALOREACH_PF_CONSTANTS_WRITE
#define EXTRA_CONSTANTS_SEND OFFSET_HALOREACH_PF_CONSTANTS_SEND
#define EXTRA_CONSTANT_BUFFERS OFFSET_HALOREACH_PV_CONSTANT_BUFFERS
#include "mcc/module/entry/blam/extra/Constants.inl"
