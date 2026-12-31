#include "Extra.h"

// The thread that runs the game: the last things a tick and a frame do for each user, done for each bank as well.
namespace Halo3ODST::Entry::Extra {
    EntryFeature("ODST extra players: frame", OFFSET_HALO3ODST_PF_DIRECTOR, OFFSET_HALO3ODST_PF_OBSERVER, OFFSET_HALO3ODST_PF_HUD_USER,
                 OFFSET_HALO3ODST_PF_FP_FRAME_USER, OFFSET_HALO3ODST_PF_FP_TICK_USER, OFFSET_HALO3ODST_PF_FP_SET_UNIT,
                 OFFSET_HALO3ODST_PV_FP_DIRTY);
    static const bool s_part = Part(entry_feature_offsets);

    Halo3ODSTEntry(entry_tick, OFFSET_HALO3ODST_PF_TICK_EFFECTS, void, tick_effects) {
        auto original = (tick_effects_t)entry_tick.m_pOriginal;
        original();
        auto data = Data();
        if (!Available() || !Multiplayer(data)) return;
        Sit(data);
        InEach(data, [&](int) {
            for (int u = 0; u < kUsers; ++u)
                if (Call<bool>(OFFSET_HALO3ODST_PF_FP_SET_UNIT, u, Map(data).view_unit[u], false))
                    Call(OFFSET_HALO3ODST_PF_FP_TICK_USER, u);
            original();
        });
    }

    Halo3ODSTEntry(entry_frame, OFFSET_HALO3ODST_PF_FP_FRAME, void, frame_fp) {
        auto original = (frame_fp_t)entry_frame.m_pOriginal;
        auto dirty = At<char>(OFFSET_HALO3ODST_PV_FP_DIRTY);
        char was = *dirty; // the game's clears it
        original();
        auto data = Data();
        if (!Available() || !Multiplayer(data)) return;
        Seats::Host();
        Sit(data);
        ClearEars();
        bool any = false;
        float dt = FrameTime();
        InEach(data, [&](int bank) {
            PreferencesScope preferences(bank);
            any = true;
            Call(OFFSET_HALO3ODST_PF_DIRECTOR, dt);
            Call(OFFSET_HALO3ODST_PF_OBSERVER, dt);
            for (int u = 0; u < kUsers; ++u)
                if (Map(data).view_player[u] != kNone)
                    Call(OFFSET_HALO3ODST_PF_HUD_USER, (void*)(data[SlotHud] + u * kHudSize), u, dt);
            for (int u = 0; u < kUsers; ++u) Call(OFFSET_HALO3ODST_PF_FP_FRAME_USER, u);
            for (int u = 0; u < kUsers; ++u)
                if (Map(data).view_player[u] != kNone) Listen(bank * kUsers + u, data[SlotObservers] + u * kObserverSize);
            Rumble(data, bank, dt);
            *dirty = was;
            original();
        });
        Publish(data, any);
    }
}
