#include "Extra.h"

namespace Halo4::Entry::Extra {
    EntryFeature("Halo 4 extra players: banks", OFFSET_HALO4_DAT_TLS_INDEX);
    static const bool s_part = Part(entry_feature_offsets);
}

#define EXTRA_TLS_INDEX OFFSET_HALO4_DAT_TLS_INDEX
#include "mcc/module/entry/blam/extra/Banks.inl"
