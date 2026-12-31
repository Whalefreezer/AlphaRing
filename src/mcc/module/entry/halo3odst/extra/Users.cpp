#include "Extra.h"

#include <intrin.h>

namespace Halo3ODST::Entry::Extra {
    // Where the loops ask for the next one. (Others ask too: whether a player has a user at all, or which is the first.)
    static const AlphaRing::Offset* const kLoops[] = {
        &OFFSET_HALO3ODST_NEXT_USER_RETURN_EFFECT, &OFFSET_HALO3ODST_NEXT_USER_RETURN_DAMAGE,
        &OFFSET_HALO3ODST_NEXT_USER_RETURN_ZOOM, &OFFSET_HALO3ODST_NEXT_USER_RETURN_PULL, &OFFSET_HALO3ODST_NEXT_USER_RETURN_HUD,
        &OFFSET_HALO3ODST_NEXT_USER_RETURN_MUZZLE, &OFFSET_HALO3ODST_NEXT_USER_RETURN_HUD_OFF,
        &OFFSET_HALO3ODST_NEXT_USER_RETURN_HUD_ON,
    };
    EntryFeature("ODST extra players: users", OFFSET_HALO3ODST_NEXT_USER_RETURN_EFFECT, OFFSET_HALO3ODST_NEXT_USER_RETURN_DAMAGE,
                 OFFSET_HALO3ODST_NEXT_USER_RETURN_ZOOM, OFFSET_HALO3ODST_NEXT_USER_RETURN_PULL, OFFSET_HALO3ODST_NEXT_USER_RETURN_HUD,
                 OFFSET_HALO3ODST_NEXT_USER_RETURN_MUZZLE, OFFSET_HALO3ODST_NEXT_USER_RETURN_HUD_OFF,
                 OFFSET_HALO3ODST_NEXT_USER_RETURN_HUD_ON);
    static const bool s_part = Part(entry_feature_offsets);

    enum class Loop { Not, Bank, Any };
    static Loop LoopAt(__int64 caller) {
        for (auto loop : kLoops) if (caller == (int)*loop) return Loop::Bank;
        return Loop::Not;
    }
}

#include "mcc/module/entry/blam/extra/Users.inl"

namespace Halo3ODST::Entry::Extra {
    Halo3ODSTEntry(entry_next, OFFSET_HALO3ODST_PF_NEXT_USER, bool, next_user, Walk* walk) {
        return NextUser(walk, (__int64)_ReturnAddress() - Module(), (next_user_t)entry_next.m_pOriginal);
    }

    // Put somewhere, facing some way: a spawn point, a teleporter's other end.
    Halo3ODSTEntry(entry_facing, OFFSET_HALO3ODST_PF_PLAYER_PLACE, void, player_place, int player, const void* forward) {
        InBankOf(player, [&] { ((player_place_t)entry_facing.m_pOriginal)(player, forward); });
    }
}
