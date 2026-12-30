// Part of a game's extra/Users.cpp, after its Extra.h. That gives:
//   enum class Loop { Not, Bank, Any }; Loop LoopAt(__int64 caller)
//       whether the walk that asks from there (its return address in the module) is a loop over a player's users that
//       always goes on to the end (one that stops half way would leave a bank in place), and may be under way with a bank
//       in place already (Any)
//   and calls NextUser from its hook of the game's own.

// The thread that runs the game. What happens to a body and concerns the one who plays it (the red flash and shake of a
// hit, rumble, zoom lost) is done in a loop over the users who have it: `while (next(&walk)) ...`. It ends where the
// game's four do; here it goes on through the banks, each in place while the loop's body runs for its users.
namespace EXTRA_NAMESPACE {
    struct Walk { int player, user; };

    template <class F> static bool NextUser(Walk* walk, __int64 caller, F&& original) {
        static const Walk* s_walk = nullptr; // the one that has brought a bank in ...
        static int s_home = -1;              // ... and what was in place before
        if (original(walk)) return true;
        if (walk->player == kNone || !OnGameThread()) return false;
        auto loop = LoopAt(caller);
        if (loop == Loop::Not) return false;
        int next = t_bank + 1;
        if (walk != s_walk) {
            if (s_walk || t_bank >= 0 && loop != Loop::Any) return false;
            s_home = t_bank, next = -1;
        }
        for (int b = next; b < kBanks; ++b) {
            if (b == s_home || b >= 0 && !g_used[b]) continue;
            if (!(b < 0 ? g_own : g_banks[b]).Map().users_of[walk->player & 0xF]) continue;
            Swap(Data(), b);
            s_walk = walk;
            walk->user = kNone;
            if (original(walk)) return true;
        }
        if (walk == s_walk) Swap(Data(), s_home), s_walk = nullptr;
        return false;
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
}
