#include "Extra.h"

namespace Halo3ODST::Entry::Extra {
    EntryFeature("ODST extra players: gone", OFFSET_HALO3ODST_PF_PLAYERS_OBJECT_GONE, OFFSET_HALO3ODST_PF_DIRECTOR_OBJECT_GONE);
    static const bool s_part = Part(entry_feature_offsets);
}

#define EXTRA_GONE_PLAYERS OFFSET_HALO3ODST_PF_PLAYERS_OBJECT_GONE
#define EXTRA_GONE_DIRECTOR OFFSET_HALO3ODST_PF_DIRECTOR_OBJECT_GONE
#include "mcc/module/entry/blam/extra/Gone.inl"
