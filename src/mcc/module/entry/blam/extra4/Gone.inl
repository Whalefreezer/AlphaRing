namespace EXTRA_NAMESPACE {
    EntryFeature(EXTRA_NAME " extra players: gone", AT(PF_PLAYERS_OBJECT_GONE), AT(PF_DIRECTOR_OBJECT_GONE),
                 AT(PF_RUMBLE_OBJECT_GONE));
    static const bool s_part = Part(entry_feature_offsets);
}

#define EXTRA_GONE_PLAYERS AT(PF_PLAYERS_OBJECT_GONE)
#define EXTRA_GONE_DIRECTOR AT(PF_DIRECTOR_OBJECT_GONE)
#define EXTRA_GONE_RUMBLE AT(PF_RUMBLE_OBJECT_GONE)
#include "mcc/module/entry/blam/extra/Gone.inl"
