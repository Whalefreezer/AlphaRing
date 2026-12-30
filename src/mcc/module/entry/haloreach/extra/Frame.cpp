#include "Extra.h"

// The thread that runs the game: the last things a tick and a frame do for each user, done for each bank as well.
namespace HaloReach::Entry::Extra {
    EntryFeature("Reach extra players: frame", OFFSET_HALOREACH_PF_DIRECTOR_UPDATE, OFFSET_HALOREACH_PF_OBSERVER_UPDATE,
                 OFFSET_HALOREACH_PF_HUD_USER, OFFSET_HALOREACH_PF_FP_TICK_USER, OFFSET_HALOREACH_PF_FP_SET_UNIT,
                 OFFSET_HALOREACH_PV_FP_DIRTY);
    static const bool s_part = Part(entry_feature_offsets);

    HaloReachEntry(entry_tick, OFFSET_HALOREACH_PF_TICK_EFFECTS, void, tick_effects) {
        ((tick_effects_t)entry_tick.m_pOriginal)(); // all 16 players' effects
        auto data = Data();
        if (!Available() || !Multiplayer(data)) return;
        Sit(data);
        InEach(data, [&](int) {
            for (int u = 0; u < kUsers; ++u)
                if (Call<bool>(OFFSET_HALOREACH_PF_FP_SET_UNIT, u, Map(data).view_unit[u], false))
                    Call(OFFSET_HALOREACH_PF_FP_TICK_USER, u);
        });
    }

    HaloReachEntry(entry_frame, OFFSET_HALOREACH_PF_FP_FRAME, void, frame_fp) {
        auto original = (frame_fp_t)entry_frame.m_pOriginal;
        auto dirty = At<char>(OFFSET_HALOREACH_PV_FP_DIRTY);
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
            Call(OFFSET_HALOREACH_PF_DIRECTOR_UPDATE, dt);
            Call(OFFSET_HALOREACH_PF_OBSERVER_UPDATE, dt);
            for (int u = 0; u < kUsers; ++u)
                if (Map(data).view_player[u] != kNone)
                    Call(OFFSET_HALOREACH_PF_HUD_USER, (void*)(data[SlotHud] + u * kHudSize), dt, true);
            for (int u = 0; u < kUsers; ++u)
                if (Map(data).view_player[u] != kNone) Listen(bank * kUsers + u, data[SlotObservers] + u * kObserverSize);
            Rumble(data, bank, dt);
            *dirty = was;
            original(); // each user's arms
        });
        Publish(data, any);
    }
}
