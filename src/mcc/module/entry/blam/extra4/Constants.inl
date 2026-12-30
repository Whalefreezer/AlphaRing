namespace EXTRA_NAMESPACE {
    EntryFeature(EXTRA_NAME " extra players: constants", AT(PV_CONSTANT_BUFFERS),
                 AT(PF_CONSTANTS_WRITE));
    static const bool s_part = Part(entry_feature_offsets);
}

#define EXTRA_CONSTANTS_WRITE AT(PF_CONSTANTS_WRITE)
#define EXTRA_CONSTANT_BUFFERS AT(PV_CONSTANT_BUFFERS)
#include "mcc/module/entry/blam/extra/Constants.inl"
