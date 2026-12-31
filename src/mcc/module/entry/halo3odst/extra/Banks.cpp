#include "Extra.h"

namespace Halo3ODST::Entry::Extra {
    EntryFeature("ODST extra players: banks", OFFSET_HALO3ODST_PV_TLS_INDEX);
    static const bool s_part = Part(entry_feature_offsets);
}

#define EXTRA_TLS_INDEX OFFSET_HALO3ODST_PV_TLS_INDEX
#include "mcc/module/entry/blam/extra/Banks.inl"
