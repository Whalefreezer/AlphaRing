#include "mcc/module/entry/PreservingThunk.h"

namespace EXTRA_NAMESPACE {
    // Where the loops ask for the first and the next one.
    struct Asker { const AlphaRing::Offset* loop; };
    static const Asker kLoops[] = {
        {&AT(NEXT_USER_RETURN_SPAWN_1)}, {&AT(NEXT_USER_RETURN_SPAWN_2)},
        {&AT(NEXT_USER_RETURN_SPAWN_3)}, {&AT(NEXT_USER_RETURN_SPAWN_4)},
        {&AT(NEXT_USER_RETURN_HUD)}, {&AT(NEXT_USER_RETURN_CAMERA)},
        {&AT(NEXT_USER_RETURN_MESSAGE)}, {&AT(NEXT_USER_RETURN_DEATH)},
        {&AT(NEXT_USER_RETURN_EFFECT_1)}, {&AT(NEXT_USER_RETURN_EFFECT_2)},
        {&AT(NEXT_USER_RETURN_SHAKE_1)}, {&AT(NEXT_USER_RETURN_SHAKE_2)},
        {&AT(NEXT_USER_RETURN_RUMBLE_1)}, {&AT(NEXT_USER_RETURN_RUMBLE_2)},
    };
    EntryFeature(EXTRA_NAME " extra players: users",
                 AT(NEXT_USER_RETURN_SPAWN_1), AT(NEXT_USER_RETURN_SPAWN_2),
                 AT(NEXT_USER_RETURN_SPAWN_3), AT(NEXT_USER_RETURN_SPAWN_4),
                 AT(NEXT_USER_RETURN_HUD), AT(NEXT_USER_RETURN_CAMERA),
                 AT(NEXT_USER_RETURN_MESSAGE), AT(NEXT_USER_RETURN_DEATH),
                 AT(NEXT_USER_RETURN_EFFECT_1), AT(NEXT_USER_RETURN_EFFECT_2),
                 AT(NEXT_USER_RETURN_SHAKE_1), AT(NEXT_USER_RETURN_SHAKE_2),
                 AT(NEXT_USER_RETURN_RUMBLE_1), AT(NEXT_USER_RETURN_RUMBLE_2));
    static const bool s_part = Part(entry_feature_offsets);

    enum class Loop { Not, Bank, Any };
    static Loop LoopAt(__int64 caller) {
        for (auto& at : kLoops) if (caller == (int)*at.loop) return Loop::Bank;
        return Loop::Not;
    }
}

#include "mcc/module/entry/blam/extra/Users.inl"

namespace EXTRA_NAMESPACE {
    // Some of its callers keep numbers in registers across it.
    PreservedEntry(entry_next, EXTRA_ENTRIES, AT(PF_NEXT_USER), next_user, void* walk, void*, void*, void*,
                   __int64 caller) {
        return NextUser((Walk*)walk, caller - Module(), (bool(*)(Walk*))entry_next.m_pOriginal);
    }

    // Much here isn't a loop: it looks up a player's user, and does without if there's none. Those run with their bank in
    // place.
    template <class F> static auto InBankOf(int player, F&& run) {
        if (player != kNone && t_bank < 0 && OnGameThread())
            for (int b = 0; b < kBanks; ++b)
                if (g_used[b] && g_banks[b].Map().users_of[player & 0xF]) {
                    struct Home { ~Home() { Swap(Data(), -1); } } home;
                    Swap(Data(), b);
                    return run();
                }
        return run();
    }
    static int PlayerOf(int unit) {
        auto data = Data();
        if (unit == kNone || !data || !data[SlotObjects]) return kNone;
        auto object = *(unsigned char**)(*(unsigned char**)(data[SlotObjects] + 0x50) + (unit & 0xFFFF) * 0x18ll + 0x10);
        return object ? *(int*)(object + 0x49C) : kNone;
    }

    EXTRA_ENTRY(entry_hurt, AT(PF_UNIT_HURT), void, unit_hurt, int unit, void* damage) {
        InBankOf(PlayerOf(unit), [&] { ((unit_hurt_t)entry_hurt.m_pOriginal)(unit, damage); });
    }
    EXTRA_ENTRY(entry_zoom, AT(PF_UNIT_ZOOM_OFF), void, unit_zoom_off, int unit, bool quietly) {
        InBankOf(PlayerOf(unit), [&] { ((unit_zoom_off_t)entry_zoom.m_pOriginal)(unit, quietly); });
    }
    // Put somewhere, facing some way: a spawn point, a teleporter's other end.
    EXTRA_ENTRY(entry_place, AT(PF_PLAYER_PLACE), void, player_place, int player, const void* forward,
                          const void* up) {
        InBankOf(player, [&] { ((player_place_t)entry_place.m_pOriginal)(player, forward, up); });
    }
}
