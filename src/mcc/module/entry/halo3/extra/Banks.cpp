#include "Extra.h"

namespace Halo3::Entry::Extra {
    EntryFeature("Halo 3 extra players: banks", OFFSET_HALO3_PV_TLS_INDEX);
    static const bool s_part = Part(entry_feature_offsets);
}

#define EXTRA_TLS_INDEX OFFSET_HALO3_PV_TLS_INDEX
#include "mcc/module/entry/blam/extra/Banks.inl"
