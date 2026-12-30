#include "Extra.h"

#include "common.h"
#include "input/TestPads.h"

#include <cstring>

// The thread that runs the game: the extra players' bodies.
namespace Halo3::Entry::Armor { void Redress(__int64 module, INDEX unit, const c_player_appearance& appearance); }

namespace Halo3::Entry::Extra {
    EntryFeature("Halo 3 extra players: players", OFFSET_HALO3_PF_PLAYER_NEW, OFFSET_HALO3_PF_PLAYER_BACK,
                 OFFSET_HALO3_PF_PLAYER_LEFT, OFFSET_HALO3_PF_PLAYER_SET_CONFIGURATION,
                 OFFSET_HALO3_PF_CONTROL_SET_UNIT, OFFSET_HALO3_PF_OUTPUT_SET_UNIT, OFFSET_HALO3_PF_FP_SET_UNIT);
    static const bool s_part = Part(entry_feature_offsets);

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
        auto players = array ? *(unsigned char**)(array + 0x48) : nullptr;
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

    // The options a player is made from, one for each in the game's globals.
    struct Options {
        short unknown;
        short user;
        int controller;
        unsigned char machine[8];
        long long id;
        c_player_configuration configuration;
    };
    static_assert(sizeof(Options) == 0xB8 && offsetof(Options, id) == 0x10 && offsetof(Options, configuration) == 0x18);

    static void Join(GameData data, int extra) {
        // As player 1, but for what the menus say. No user, no controller and no known machine: as one of the four's, the
        // game would give them the seat.
        Options options = *(Options*)(data[SlotGame] + 0x200);
        options.user = -1;
        options.controller = -1;
        memset(options.machine, 0, 6);
        Refresh(extra);
        Configure(extra, options.configuration);
        options.id = options.configuration.client.player_xuid;

        // the place they had in this match, or one the game doesn't use; the last is never anyone's (Banks.cpp's tag)
        int index = kNone;
        for (int i = kMaxPlayers - 2; i >= kUsers; --i)
            if (!PlayerAt(data, i).Here()) index = i;
        for (int i = kUsers; i < kMaxPlayers - 1; ++i)
            if (auto player = PlayerAt(data, i); player.Here() && player.Left() && player.Id() == options.id) index = i;
        if (index == kNone) return;
        auto player = PlayerAt(data, index);
        if (player.Here()) Call(OFFSET_HALO3_PF_PLAYER_BACK, player.Datum(index), (void*)&options, true);
        else Call<int>(OFFSET_HALO3_PF_PLAYER_NEW, index, (void*)&options, true);
        if (!player.Here()) return;
        memcpy(player.Machine(), PlayerAt(data, 0).Machine(), 6); // present
        s_player[extra] = player.Datum(index);
        s_acts[extra] = false;
        if (int bank = extra / kUsers; !g_used[bank]) memcpy(&g_banks[bank], &s_fresh, sizeof(Bank)); // not a former player's
        LOG_INFO("Halo 3: player {} joins, as the game's player {}", kUsers + extra + 1, index);
    }

    static void Leave(GameData data, int extra) {
        if (Of(data, extra).at) {
            Call(OFFSET_HALO3_PF_PLAYER_LEFT, s_player[extra]); // their body goes
            LOG_INFO("Halo 3: player {} leaves", kUsers + extra + 1);
        }
        s_player[extra] = kNone;
        s_acts[extra] = false;
    }

    // The menus changed something about a player in the match: the game's own way to have them take it, and their body
    // is dressed again.
    static void Update(GameData data, int extra) {
        auto player = Of(data, extra);
        if (!player.at || !Refresh(extra)) return;
        c_player_configuration configuration = player.Configuration();
        Configure(extra, configuration);
        if (!memcmp(&configuration, &player.Configuration(), sizeof(configuration))) return;
        bool looks = memcmp(&configuration.client.player_appearance, &player.Configuration().client.player_appearance,
                            sizeof(c_player_appearance)) != 0;
        Call(OFFSET_HALO3_PF_PLAYER_SET_CONFIGURATION, s_player[extra], (const c_player_configuration*)&configuration);
        if (looks && player.Unit() != kNone)
            Armor::Redress(Module(), (INDEX)player.Unit(), configuration.client.player_appearance);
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
                    Call(OFFSET_HALO3_PF_CONTROL_SET_UNIT, u, unit);
                    Call(OFFSET_HALO3_PF_OUTPUT_SET_UNIT, u, unit);
                    Call<bool>(OFFSET_HALO3_PF_FP_SET_UNIT, u, unit, true);
                }
            });
        }
    }

    Halo3Entry(entry_update, OFFSET_HALO3_PF_PLAYERS_UPDATE, void, players_update, unsigned char* update) {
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
        if (auto test = AlphaRing::Input::TestPads::Get()) memcpy(test->action, update + 0x10, sizeof(test->action));
#endif
        original(update);
        Sit(data); // bodies may have come or gone
        ChangeBodies(data);
    }
}
