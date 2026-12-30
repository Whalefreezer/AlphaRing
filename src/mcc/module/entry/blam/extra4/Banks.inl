namespace EXTRA_NAMESPACE {
    EntryFeature(EXTRA_NAME " extra players: banks", AT(DAT_TLS_INDEX));
    static const bool s_part = Part(entry_feature_offsets);
}

#define EXTRA_TLS_INDEX AT(DAT_TLS_INDEX)
#include "mcc/module/entry/blam/extra/Banks.inl"
