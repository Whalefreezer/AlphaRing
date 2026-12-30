// The thread that runs the game: the last things a tick and a frame do for each user, done for each bank as well.
namespace EXTRA_NAMESPACE {
    EntryFeature(EXTRA_NAME " extra players: frame", AT(PF_DIRECTOR_UPDATE), AT(PF_OBSERVER_UPDATE),
                 AT(PF_FP_TICK_USER), AT(PF_FP_SET_UNIT),
                 AT(PV_FP_DIRTY));
    static const bool s_part = Part(entry_feature_offsets);

    EXTRA_ENTRY(entry_tick, AT(PF_TICK_EFFECTS), void, tick_effects) {
        ((tick_effects_t)entry_tick.m_pOriginal)(); // all 16 players' effects
        auto data = Data();
        if (!Available() || !Multiplayer(data)) return;
        Sit(data);
        InEach(data, [&](int) {
            for (int u = 0; u < kUsers; ++u)
                if (Call<bool>(AT(PF_FP_SET_UNIT), u, Map(data).view_unit[u], false))
                    Call(AT(PF_FP_TICK_USER), u);
        });
    }

    EXTRA_ENTRY(entry_frame, AT(PF_FP_FRAME), void, frame_fp) {
        auto original = (frame_fp_t)entry_frame.m_pOriginal;
        auto dirty = At<char>(AT(PV_FP_DIRTY));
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
            Call(AT(PF_DIRECTOR_UPDATE), dt);
            Call(AT(PF_OBSERVER_UPDATE), dt);
            for (int u = 0; u < kUsers; ++u)
                if (Map(data).view_player[u] != kNone) Listen(bank * kUsers + u, data[SlotObservers] + u * kObserverSize);
            Rumble(data, bank, dt);
            *dirty = was;
            original(); // each user's arms
        });
        Publish(data, any);
    }
}
