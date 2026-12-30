#include "Extra.h"

#include <intrin.h>

namespace Halo3::Entry::Extra {
    // Where the loops ask for the next one. (Others ask too: whether a player has a user at all, or which is the first.)
    static const AlphaRing::Offset* const kLoops[] = {
        &OFFSET_HALO3_NEXT_USER_RETURN_EFFECT, &OFFSET_HALO3_NEXT_USER_RETURN_DAMAGE,
        &OFFSET_HALO3_NEXT_USER_RETURN_ZOOM, &OFFSET_HALO3_NEXT_USER_RETURN_PULL, &OFFSET_HALO3_NEXT_USER_RETURN_HUD,
        &OFFSET_HALO3_NEXT_USER_RETURN_MUZZLE,
    };
    EntryFeature("Halo 3 extra players: users", OFFSET_HALO3_NEXT_USER_RETURN_EFFECT, OFFSET_HALO3_NEXT_USER_RETURN_DAMAGE,
                 OFFSET_HALO3_NEXT_USER_RETURN_ZOOM, OFFSET_HALO3_NEXT_USER_RETURN_PULL, OFFSET_HALO3_NEXT_USER_RETURN_HUD,
                 OFFSET_HALO3_NEXT_USER_RETURN_MUZZLE);
    static const bool s_part = Part(entry_feature_offsets);

    enum class Loop { Not, Bank, Any };
    static Loop LoopAt(__int64 caller) {
        for (auto loop : kLoops) if (caller == (int)*loop) return Loop::Bank;
        return Loop::Not;
    }
}

#include "mcc/module/entry/blam/extra/Users.inl"

namespace Halo3::Entry::Extra {
    Halo3Entry(entry_next, OFFSET_HALO3_PF_NEXT_USER, bool, next_user, Walk* walk) {
        return NextUser(walk, (__int64)_ReturnAddress() - Module(), (next_user_t)entry_next.m_pOriginal);
    }
}
