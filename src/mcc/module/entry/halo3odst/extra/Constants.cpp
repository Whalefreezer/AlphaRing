#include "Extra.h"

namespace Halo3ODST::Entry::Extra {
    EntryFeature("ODST extra players: constants", OFFSET_HALO3ODST_PV_CONSTANT_BUFFERS, OFFSET_HALO3ODST_PF_CONSTANTS_WRITE,
                 OFFSET_HALO3ODST_PF_CONSTANTS_SEND);
    static const bool s_part = Part(entry_feature_offsets);
}

#define EXTRA_CONSTANTS_WRITE OFFSET_HALO3ODST_PF_CONSTANTS_WRITE
#define EXTRA_CONSTANTS_SEND OFFSET_HALO3ODST_PF_CONSTANTS_SEND
#define EXTRA_CONSTANT_BUFFERS OFFSET_HALO3ODST_PV_CONSTANT_BUFFERS
#include "mcc/module/entry/blam/extra/Constants.inl"
