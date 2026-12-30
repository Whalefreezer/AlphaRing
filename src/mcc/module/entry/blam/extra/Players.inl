// Part of a game's extra/Players.cpp, after its Extra.h and with EXTRA_PLAYERS_UPDATE.

#include "common.h"
#include "input/TestPads.h"

#include <cstring>

// The thread that runs the game: the extra players' bodies.
namespace EXTRA_NAMESPACE {
    static int s_player[kExtras] = {kNone, kNone, kNone, kNone, kNone}; // their players' datums
    static_assert(kExtras == 5, "s_player starts as nobody");
    static unsigned char s_action[kExtras][kActionSize];
    static bool s_acts[kExtras];
    static DWORD s_thread = 0;
    static Bank s_fresh; // the game's blocks as a match begins, before anyone has a body: what a new player starts from
    static bool s_has_fresh = false, s_began = false;

    bool OnGameThread() { return GetCurrentThreadId() == s_thread; }
    unsigned char* Action(int extra) { return s_action[extra]; }
    void SetActs(int extra, bool acts) { s_acts[extra] = acts; }

    Player PlayerAt(GameData data, int index) {
        auto array = data[SlotPlayers];
        auto players = array ? *(unsigned char**)(array + kPlayerArray) : nullptr;
        return {players ? players + index * kPlayerSize : nullptr};
    }

    // Their player, if it's still in the match.
    static Player Of(GameData data, int extra) {
        if (s_player[extra] == kNone) return {nullptr};
        int index = s_player[extra] & 0xFFFF;
        auto player = PlayerAt(data, index);
        return player.at && player.Here() && player.Datum(index) == s_player[extra] && !player.Left() ? player : Player{nullptr};
    }

    // Asked before every use of a bank: another match may have begun, or a map be loading, since the last tick.
    void Sit(GameData data) {
        for (int b = 0; b < kBanks; ++b) {
            auto& map = g_banks[b].Map();
            memset(&map, 0xFF, sizeof(map));
            map.users = map.users_too = map.views = map.views_pad = 0;
            memset(map.users_of, 0, sizeof(map.users_of));
            for (int u = 0; u < kUsers && b * kUsers + u < kExtras; ++u) {
                int extra = b * kUsers + u;
                auto player = Of(data, extra);
                if (!player.at) continue;
                int index = s_player[extra] & 0xFFFF;
                map.player[u] = map.player_of_controller[u] = map.view_player[u] = s_player[extra];
                map.unit[u] = map.view_unit[u] = player.Unit();
                map.user_of[index] = map.user_of_too[index] = u;
                map.users_of[index] = (unsigned char)(1 << u);
                ++map.users, ++map.users_too;
            }
            g_used[b] = map.users > 0;
            if (g_used[b]) map.views = kUsers; // the HUD is then laid out for a quarter, which is a grid cell's shape
        }
    }

    static void Join(GameData data, int extra) {
        // As player 1, but for what the menus say. No user, no controller and no known machine: as one of the four's, the
        // game would give them the seat.
        Options options = *(Options*)(data[SlotGame] + kOptions);
        options.user = -1;
        options.controller = -1;
        memset(options.machine, 0, 6);
        Refresh(extra);
        Configure(extra, options.configuration);
        options.id = IdOf(extra);

        // the place they had in this match, or one the game doesn't use; the last is never anyone's (Banks.cpp's tag)
        int index = kNone;
        for (int i = kMaxPlayers - 2; i >= kUsers; --i)
            if (!PlayerAt(data, i).Here()) index = i;
        for (int i = kUsers; i < kMaxPlayers - 1; ++i)
            if (auto player = PlayerAt(data, i); player.Here() && player.Left() && player.Id() == options.id) index = i;
        if (index == kNone) return;
        auto player = PlayerAt(data, index);
        if (player.Here()) PlayerBack(data, player.Datum(index), options);
        else NewPlayer(index, options);
        if (!player.Here()) return;
        memcpy(player.Machine(), PlayerAt(data, 0).Machine(), kPlayerMachineSize); // present
        s_player[extra] = player.Datum(index);
        s_acts[extra] = false;
        if (int bank = extra / kUsers; !g_used[bank]) memcpy(&g_banks[bank], &s_fresh, sizeof(Bank)); // not a former player's
        LOG_INFO(EXTRA_NAME ": player {} joins, as the game's player {}", kUsers + extra + 1, index);
    }

    static void Leave(GameData data, int extra) {
        if (Of(data, extra).at) {
            PlayerLeft(s_player[extra]); // their body goes
            LOG_INFO(EXTRA_NAME ": player {} leaves", kUsers + extra + 1);
        }
        s_player[extra] = kNone;
        s_acts[extra] = false;
    }

    // The menus changed something about a player in the match: the game's own way to have them take it, and their body
    // is dressed again.
    static void Update(GameData data, int extra) {
        auto player = Of(data, extra);
        if (!player.at || !Refresh(extra)) return;
        Configuration configuration = player.Configured();
        Configure(extra, configuration);
        if (!memcmp(&configuration, &player.Configured(), sizeof(configuration))) return;
        bool looks = !SameLooks(configuration, player.Configured());
        SetConfiguration(s_player[extra], configuration);
        if (looks && player.Unit() != kNone) Redress(player.Unit(), configuration);
    }

    // What the game does when a user gets another body, or loses it.
    static void ChangeBodies(GameData data) {
        for (int b = 0; b < kBanks; ++b) {
            auto held = [](const unsigned char* control, int u) { return *(const int*)(control + u * kControlSize + kControlUnit); };
            bool changed = false;
            for (int u = 0; u < kUsers; ++u)
                changed |= held(g_banks[b].Of(SlotControl), u) != g_banks[b].Map().unit[u];
            if (!changed) continue;
            In(data, b, [&] {
                for (int u = 0; u < kUsers; ++u) {
                    int unit = Map(data).unit[u];
                    if (held(data[SlotControl], u) == unit) continue;
                    SetUnit(u, unit);
                }
            });
        }
    }

    EXTRA_ENTRY(entry_update, EXTRA_PLAYERS_UPDATE, void, players_update, unsigned char* update) {
        auto original = (players_update_t)entry_update.m_pOriginal;
        auto data = Data();
        if (!Available() || !Multiplayer(data)) return original(update);
        s_thread = GetCurrentThreadId();

        if (*(int*)(data[SlotTime] + 0xC) < 2 || !s_has_fresh) {
            Save(data, s_fresh);
            s_has_fresh = true;
            for (auto& bank : g_banks) memcpy(&bank, &s_fresh, sizeof(bank));
            if (!s_began) {
                for (int& player : s_player) player = kNone;
                NewMatch();
                s_began = true;
            }
        } else {
            s_began = false;
        }

        if (auto first = PlayerAt(data, 0); first.at && first.Here()) {
            int wanted = Seats::Wanted();
            for (int extra = 0; extra < kExtras; ++extra) {
                bool here = Of(data, extra).at != nullptr;
                if (extra >= wanted) { if (here) Leave(data, extra); }
                else if (!here) Join(data, extra);
                else Update(data, extra);
            }
        }
        Sit(data);
        for (int extra = 0; extra < kExtras; ++extra) {
            if (!s_acts[extra] || !Of(data, extra).at) continue;
            int index = s_player[extra] & 0xFFFF;
            memcpy(update + 0x10 + index * kActionSize, s_action[extra], kActionSize);
            *(int*)(update + 8) |= 1 << index;
        }
#ifdef ALPHARING_TEST
        if (auto test = AlphaRing::Input::TestPads::Get()) test->Actions(update + 0x10, kActionSize);
#endif
        original(update);
        Sit(data); // bodies may have come or gone
        ChangeBodies(data);
    }
}
