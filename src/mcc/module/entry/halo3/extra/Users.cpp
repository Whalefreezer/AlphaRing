#include "Extra.h"

#include <intrin.h>

// The thread that runs the game. What happens to a body and concerns the one who plays it (the red flash and shake of a
// hit, rumble, zoom lost) is done in a loop over the users who have it: `while (next(&walk)) ...`. It ends where the
// game's four do; here it goes on through the banks, each in place while the loop's body runs for its users.
namespace Halo3::Entry::Extra {
    struct Walk { int player, user; };

    // Where the loops ask for the next one. Only those that always go on to the end: one that stops half way would leave
    // a bank in place. (Others ask too: whether a player has a user at all, or which is the first.)
    static const AlphaRing::Offset* const kLoops[] = {
        &OFFSET_HALO3_NEXT_USER_RETURN_EFFECT, &OFFSET_HALO3_NEXT_USER_RETURN_DAMAGE,
        &OFFSET_HALO3_NEXT_USER_RETURN_ZOOM, &OFFSET_HALO3_NEXT_USER_RETURN_PULL, &OFFSET_HALO3_NEXT_USER_RETURN_HUD,
        &OFFSET_HALO3_NEXT_USER_RETURN_MUZZLE,
    };
    EntryFeature("Halo 3 extra players: users", OFFSET_HALO3_NEXT_USER_RETURN_EFFECT, OFFSET_HALO3_NEXT_USER_RETURN_DAMAGE,
                 OFFSET_HALO3_NEXT_USER_RETURN_ZOOM, OFFSET_HALO3_NEXT_USER_RETURN_PULL, OFFSET_HALO3_NEXT_USER_RETURN_HUD,
                 OFFSET_HALO3_NEXT_USER_RETURN_MUZZLE);
    static const bool s_part = Part(entry_feature_offsets);

    Halo3Entry(entry_next, OFFSET_HALO3_PF_NEXT_USER, bool, next_user, Walk* walk) {
        auto original = (next_user_t)entry_next.m_pOriginal;
        static const Walk* s_walk = nullptr; // the one that has brought a bank in
        auto caller = (__int64)_ReturnAddress() - Module();
        if (original(walk)) return true;
        if (walk->player == kNone || !OnGameThread() || (t_bank >= 0 && walk != s_walk)) return false;
        bool goes_on = false;
        for (auto loop : kLoops) goes_on |= caller == (int)*loop;
        if (!goes_on) return false;

        for (int b = t_bank + 1; b < kBanks; ++b) {
            if (!g_used[b] || !g_banks[b].Map().users_of[walk->player & 0xF]) continue;
            Swap(Data(), b);
            s_walk = walk;
            walk->user = kNone;
            if (original(walk)) return true;
        }
        if (walk == s_walk) Swap(Data(), -1), s_walk = nullptr;
        return false;
    }
}
