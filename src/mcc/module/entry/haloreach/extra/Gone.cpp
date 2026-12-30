#include "Extra.h"

namespace HaloReach::Entry::Extra {
    EntryFeature("Reach extra players: gone", OFFSET_HALOREACH_PF_PLAYERS_OBJECT_GONE, OFFSET_HALOREACH_PF_DIRECTOR_OBJECT_GONE,
                 OFFSET_HALOREACH_PF_RUMBLE_OBJECT_GONE);
    static const bool s_part = Part(entry_feature_offsets);
}

#define EXTRA_GONE_PLAYERS OFFSET_HALOREACH_PF_PLAYERS_OBJECT_GONE
#define EXTRA_GONE_DIRECTOR OFFSET_HALOREACH_PF_DIRECTOR_OBJECT_GONE
#define EXTRA_GONE_RUMBLE OFFSET_HALOREACH_PF_RUMBLE_OBJECT_GONE
#include "mcc/module/entry/blam/extra/Gone.inl"
