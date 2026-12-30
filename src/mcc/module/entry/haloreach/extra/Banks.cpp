#include "Extra.h"

namespace HaloReach::Entry::Extra {
    EntryFeature("Reach extra players: banks", OFFSET_HALOREACH_DAT_TLS_INDEX);
    static const bool s_part = Part(entry_feature_offsets);
}

#define EXTRA_TLS_INDEX OFFSET_HALOREACH_DAT_TLS_INDEX
#include "mcc/module/entry/blam/extra/Banks.inl"
