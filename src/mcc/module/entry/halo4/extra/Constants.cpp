#include "Extra.h"

namespace Halo4::Entry::Extra {
    EntryFeature("Halo 4 extra players: constants", OFFSET_HALO4_PV_CONSTANT_BUFFERS,
                 OFFSET_HALO4_PF_CONSTANTS_WRITE);
    static const bool s_part = Part(entry_feature_offsets);
}

#define EXTRA_CONSTANTS_WRITE OFFSET_HALO4_PF_CONSTANTS_WRITE
#define EXTRA_CONSTANT_BUFFERS OFFSET_HALO4_PV_CONSTANT_BUFFERS
#include "mcc/module/entry/blam/extra/Constants.inl"
