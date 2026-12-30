#include "Extra.h"

#include "mcc/module/entry/PreservingThunk.h"

namespace HaloReach::Entry::Extra {
    // Where the loops ask for the first and the next one.
    struct Asker { const AlphaRing::Offset* loop; bool any; };
    static const Asker kLoops[] = {
        {&OFFSET_HALOREACH_NEXT_USER_RETURN_SPAWN_1}, {&OFFSET_HALOREACH_NEXT_USER_RETURN_SPAWN_2},
        {&OFFSET_HALOREACH_NEXT_USER_RETURN_HUD}, {&OFFSET_HALOREACH_NEXT_USER_RETURN_CAMERA},
        {&OFFSET_HALOREACH_NEXT_USER_RETURN_MESSAGE}, {&OFFSET_HALOREACH_NEXT_USER_RETURN_DEATH},
        {&OFFSET_HALOREACH_NEXT_USER_RETURN_EFFECT_1}, {&OFFSET_HALOREACH_NEXT_USER_RETURN_EFFECT_2},
        {&OFFSET_HALOREACH_NEXT_USER_RETURN_SHAKE_1}, {&OFFSET_HALOREACH_NEXT_USER_RETURN_SHAKE_2},
        {&OFFSET_HALOREACH_NEXT_USER_RETURN_RUMBLE_1}, {&OFFSET_HALOREACH_NEXT_USER_RETURN_RUMBLE_2},
        {&OFFSET_HALOREACH_NEXT_USER_RETURN_HURT, true},
    };
    EntryFeature("Reach extra players: users",
                 OFFSET_HALOREACH_NEXT_USER_RETURN_SPAWN_1, OFFSET_HALOREACH_NEXT_USER_RETURN_SPAWN_2,
                 OFFSET_HALOREACH_NEXT_USER_RETURN_HUD, OFFSET_HALOREACH_NEXT_USER_RETURN_CAMERA,
                 OFFSET_HALOREACH_NEXT_USER_RETURN_MESSAGE, OFFSET_HALOREACH_NEXT_USER_RETURN_DEATH,
                 OFFSET_HALOREACH_NEXT_USER_RETURN_EFFECT_1, OFFSET_HALOREACH_NEXT_USER_RETURN_EFFECT_2,
                 OFFSET_HALOREACH_NEXT_USER_RETURN_SHAKE_1, OFFSET_HALOREACH_NEXT_USER_RETURN_SHAKE_2,
                 OFFSET_HALOREACH_NEXT_USER_RETURN_RUMBLE_1, OFFSET_HALOREACH_NEXT_USER_RETURN_RUMBLE_2,
                 OFFSET_HALOREACH_NEXT_USER_RETURN_HURT);
    static const bool s_part = Part(entry_feature_offsets);

    enum class Loop { Not, Bank, Any };
    static Loop LoopAt(__int64 caller) {
        for (auto& at : kLoops) if (caller == (int)*at.loop) return at.any ? Loop::Any : Loop::Bank;
        return Loop::Not;
    }
}

#include "mcc/module/entry/blam/extra/Users.inl"

namespace HaloReach::Entry::Extra {
    // Some of its callers keep numbers in registers across it.
    PreservedEntry(entry_next, HaloReachEntrySet(), OFFSET_HALOREACH_PF_NEXT_USER, next_user, void* walk, void*, void*, void*,
                   __int64 caller) {
        return NextUser((Walk*)walk, caller - Module(), (bool(*)(Walk*))entry_next.m_pOriginal);
    }

    static int PlayerOf(int unit) {
        auto data = Data();
        if (unit == kNone || !data || !data[SlotObjects]) return kNone;
        auto object = *(unsigned char**)(*(unsigned char**)(data[SlotObjects] + 0x50) + (unit & 0xFFFF) * 0x18ll + 0x10);
        return object ? *(int*)(object + 0x1CC) : kNone;
    }

    HaloReachEntry(entry_hurt, OFFSET_HALOREACH_PF_UNIT_HURT, void, unit_hurt, int unit, void* damage) {
        InBankOf(PlayerOf(unit), [&] { ((unit_hurt_t)entry_hurt.m_pOriginal)(unit, damage); });
    }
    HaloReachEntry(entry_zoom, OFFSET_HALOREACH_PF_UNIT_ZOOM_OFF, void, unit_zoom_off, int unit, bool quietly) {
        InBankOf(PlayerOf(unit), [&] { ((unit_zoom_off_t)entry_zoom.m_pOriginal)(unit, quietly); });
    }
    HaloReachEntry(entry_swap, OFFSET_HALOREACH_PF_PLAYER_SWAP_WEAPON, bool, player_swap_weapon, int player, void* swap) {
        return InBankOf(player, [&] { return ((player_swap_weapon_t)entry_swap.m_pOriginal)(player, swap); });
    }

    // Put somewhere, facing some way: a spawn point, a teleporter's other end.
    HaloReachEntry(entry_facing, OFFSET_HALOREACH_PF_PLAYER_PLACE, void, player_place, int player, const void* forward, const void* up) {
        InBankOf(player, [&] { ((player_place_t)entry_facing.m_pOriginal)(player, forward, up); });
    }
}
