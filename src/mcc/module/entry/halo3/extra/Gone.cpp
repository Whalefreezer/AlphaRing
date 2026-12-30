#include "Extra.h"

namespace Halo3::Entry::Extra {
    EntryFeature("Halo 3 extra players: gone", OFFSET_HALO3_PF_PLAYERS_OBJECT_GONE, OFFSET_HALO3_PF_DIRECTOR_OBJECT_GONE);
    static const bool s_part = Part(entry_feature_offsets);
}

#define EXTRA_GONE_PLAYERS OFFSET_HALO3_PF_PLAYERS_OBJECT_GONE
#define EXTRA_GONE_DIRECTOR OFFSET_HALO3_PF_DIRECTOR_OBJECT_GONE
#include "mcc/module/entry/blam/extra/Gone.inl"
