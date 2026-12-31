// Part of a game's extra/Banks.cpp, after its Extra.h and with EXTRA_TLS_INDEX.

#include <cstring>
#include <mutex>
#include <vector>

#ifndef EXTRA_IS_MATCH
#define EXTRA_IS_MATCH(game) ((game)[kGameType] == kMultiplayer)
#endif

namespace EXTRA_NAMESPACE {
    static std::vector<const AlphaRing::Feature*>& Parts() { // the files' order of construction isn't known
        static std::vector<const AlphaRing::Feature*> s_parts;
        return s_parts;
    }

    bool Part(const AlphaRing::Feature& feature) {
        Parts().push_back(&feature);
        return true;
    }

    bool Available() {
        for (auto part : Parts())
            if (!part->Available()) return false;
        return true;
    }

    GameData Data() {
        return {*(unsigned char**)(__readgsqword(0x58) + 8ull * *At<unsigned>(EXTRA_TLS_INDEX))};
    }

    bool Multiplayer(GameData data) {
        auto game = data ? data[SlotGame] : nullptr;
        return game && EXTRA_IS_MATCH(game);
    }

    // ---- swapping

    thread_local int t_bank = -1;
    Bank g_banks[kBanks], g_own;
    bool g_used[kBanks];

    // Not every block is there on both threads: the one that draws has no rumble.
    template <class F> static void Each(GameData data, F&& block_at) {
        int at = 0;
        for (auto& block : kBlocks) {
            if (auto here = data[block.slot]) block_at(here + block.from, at, block.size);
            at += block.size;
        }
    }

    void Save(GameData data, Bank& bank) {
        Each(data, [&](unsigned char* here, int at, int size) { memcpy(bank.data + at, here, size); });
    }

    void Load(GameData data, const Bank& bank) {
        Each(data, [&](unsigned char* here, int at, int size) { memcpy(here, bank.data + at, size); });
    }

    void Swap(GameData data, int bank) {
        if (bank == t_bank) return;
        if (t_bank >= 0) {
            Save(data, g_banks[t_bank]);
            LeaveArms(data, t_bank);
        } else {
            Save(data, g_own);
        }
        // What isn't by user but follows from the blocks (arms' poses) is put back before the next takes its place.
        Load(data, bank < 0 ? g_own : g_banks[bank]);
        if (bank >= 0) EnterArms(data, bank);
        t_bank = bank;
    }

    // ---- to the thread that draws

    // The game hands its state over by copying it, once a frame. A bank must be drawn with the very state it belongs to:
    // arms holding a weapon that is gone crash the game. So each frame's banks have a tag that goes along in the copy,
    // where the users of the sixteenth player are (who never exists here: Players.cpp).
    static constexpr int kKept = 8;
    static std::mutex s_mutex;
    static Bank s_kept[kKept][kBanks];
    static unsigned char s_tags[kKept];

    static unsigned char& Tag(GameData data) { return Map(data).users_of[kMaxPlayers - 1]; }

    void Publish(GameData data, bool any) {
        static unsigned char s_tag = 0;
        if (!any) {
            Tag(data) = 0;
            return;
        }
        if (!++s_tag) ++s_tag;
        std::lock_guard<std::mutex> lock(s_mutex);
        memcpy(s_kept[s_tag % kKept], g_banks, sizeof(g_banks));
        s_tags[s_tag % kKept] = Tag(data) = s_tag;
    }

    Drawn Take(GameData data, Bank (&banks)[kBanks]) {
        auto tag = Tag(data);
        if (!tag) return Drawn::Nobody;
        std::lock_guard<std::mutex> lock(s_mutex);
        if (s_tags[tag % kKept] != tag) return Drawn::Late;
        memcpy(banks, s_kept[tag % kKept], sizeof(banks));
        return Drawn::Here;
    }
}
