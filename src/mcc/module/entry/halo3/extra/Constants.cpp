#include "Extra.h"

namespace Halo3::Entry::Extra {
    EntryFeature("Halo 3 extra players: constants", OFFSET_HALO3_PV_CONSTANT_BUFFERS, OFFSET_HALO3_PF_CONSTANTS_WRITE,
                 OFFSET_HALO3_PF_CONSTANTS_SEND);
    static const bool s_part = Part(entry_feature_offsets);
}

#define EXTRA_CONSTANTS_WRITE OFFSET_HALO3_PF_CONSTANTS_WRITE
#define EXTRA_CONSTANTS_SEND OFFSET_HALO3_PF_CONSTANTS_SEND
#define EXTRA_CONSTANT_BUFFERS OFFSET_HALO3_PV_CONSTANT_BUFFERS
#include "mcc/module/entry/blam/extra/Constants.inl"
