#include "halo1.h"

#include <offset_halo1.h>

#include "mcc/CGameManager.h"
#include "mcc/splitscreen/Seats.h"

// Halo CE leaves everyone without an Xbox id out of the results MCC gets as a match ends, which is all but player 1 on
// one screen. While it writes them, they have the ids the other games know them by.
namespace Halo1::Entry::Results {
    EntryFeature("Halo CE results for every split-screen player");

    static thread_local int s_player = -1; // whose results are being written

    Halo1Entry(id_entry, OFFSET_HALO1_PF_PLAYER_XBOX_ID, __int64, XboxId, void* player) {
        auto id = ((XboxId_t)id_entry.m_pOriginal)(player);
        return id == 0 && s_player > 0 ? CGameManager::get_xuid(s_player) : id;
    }

    Halo1Entry(write_entry, OFFSET_HALO1_PF_WRITE_PLAYER_RESULTS, void, WritePlayer, void* results, int player, void* data,
               bool left, char place, short score, char team_place, short team_score) {
        int index = (short)player;
        s_player = index < MCC::Splitscreen::kGameSeats ? index : -1;
        ((WritePlayer_t)write_entry.m_pOriginal)(results, player, data, left, place, score, team_place, team_score);
        s_player = -1;
    }
}
