// Part of a game's extra/Gone.cpp, after its Extra.h. That gives:
//   EXTRA_GONE_PLAYERS, _DIRECTOR and, where it has one by user, _RUMBLE   offsets of void (int object)

// The game tells each of its systems when an object is deleted, and those that hold on to one let go: a camera on a body,
// what a player aims at, an effect that shakes their controller. The ones that do so for the four users are told for the
// other banks too; a camera left on a body that's gone crashes the game. (Arms.inl does this for the arms.)
namespace EXTRA_NAMESPACE {
    // Most objects are nobody's, and swapping takes a while.
    static bool Mentions(Bank& bank, int object) {
        for (int slot : {SlotControl, SlotDirector, SlotRumble}) {
            auto at = (const int*)bank.Of(slot);
            for (auto& block : kBlocks)
                if (block.slot == slot)
                    for (int i = 0; i < block.size / 4; ++i) if (at[i] == object) return true;
        }
        return false;
    }

    template <class F> static void InMentioning(int object, F&& run) {
        run();
        if (object == kNone || !OnGameThread()) return;
        auto data = Data();
        if (!Multiplayer(data)) return;
        int home = t_bank;
        for (int b = -1; b < kBanks; ++b)
            if (b != home && (b < 0 || g_used[b]) && Mentions(b < 0 ? g_own : g_banks[b], object)) In(data, b, run);
    }

    EXTRA_ENTRY(entry_players, EXTRA_GONE_PLAYERS, void, players_gone, int object) {
        InMentioning(object, [&] { ((players_gone_t)entry_players.m_pOriginal)(object); });
    }
    EXTRA_ENTRY(entry_director, EXTRA_GONE_DIRECTOR, void, director_gone, int object) {
        InMentioning(object, [&] { ((director_gone_t)entry_director.m_pOriginal)(object); });
    }
#ifdef EXTRA_GONE_RUMBLE
    EXTRA_ENTRY(entry_rumble, EXTRA_GONE_RUMBLE, void, rumble_gone, int object) {
        InMentioning(object, [&] { ((rumble_gone_t)entry_rumble.m_pOriginal)(object); });
    }
#endif
}
