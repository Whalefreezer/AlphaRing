#include "Games.h"

#include "common.h"
#include "mcc/CGameManager.h"
#include "mcc/splitscreen/Seats.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#ifdef ALPHARING_TEST
#include <fstream>
#endif

namespace MCC::Games {
    static std::mutex s_mutex;
    static Results s_results;
    static std::atomic<bool> s_vote_after{false};

    bool VoteAfter() { return s_vote_after; }
    void SetVoteAfter(bool on) { s_vote_after = on; }

    Results LastResults() {
        std::lock_guard lock(s_mutex);
        return s_results;
    }
    void ForgetResults() {
        std::lock_guard lock(s_mutex);
        s_results = {};
    }

    // What every game hands MCC as a match ends, laid out the same by all: 16 players, then their statistics.
    static constexpr int kPlayers = 16;
    static constexpr size_t kSize = 0x5D138;
    static constexpr size_t kPlayer = 0x20, kPlayerSize = 0x1C8;       // a byte: there is one
    static constexpr size_t kId = 0x8, kTeam = 0x2C, kPlace = 0x30, kScore = 0x34; // team -1: none
    static constexpr size_t kStats = 0x1CA0, kStatsSize = 0x5448;
    static constexpr size_t kKills = 0x64, kAssists = 0x68, kDeaths = 0x6C;
    static_assert(kStats == kPlayer + kPlayers * kPlayerSize && kStats + kPlayers * kStatsSize <= kSize);

    static int SeatOf(__int64 id) {
        for (int seat = 0; seat < MCC::Splitscreen::kMaxSeats; ++seat)
            if (CGameManager::get_xuid(seat) == id) return seat;
        return -1;
    }

    void OnResults(const void* results) {
        auto data = (const char*)results;
        if (!data) return;
#ifdef ALPHARING_TEST
        static int n = 0;
        std::ofstream("Z:\\home\\robert\\dev\\alpharing-fork\\build\\lab\\results_" + std::to_string(n++) + ".bin", std::ios::binary)
            .write(data, kSize);
#endif
        Results out;
        for (int i = 0; i < kPlayers; ++i) {
            const char* player = data + kPlayer + i * kPlayerSize;
            const char* stats = data + kStats + i * kStatsSize;
            if (!*player) continue;
            Score score;
            score.seat = SeatOf(*(const __int64*)(player + kId));
            score.team = *(const int*)(player + kTeam);
            score.place = *(const unsigned char*)(player + kPlace);
            score.score = *(const int*)(player + kScore);
            score.kills = *(const int*)(stats + kKills);
            score.assists = *(const int*)(stats + kAssists);
            score.deaths = *(const int*)(stats + kDeaths);
            out.scores.push_back(score);
            LOG_INFO("[Games] result: seat {} team {} place {} score {} kills {} assists {} deaths {}", score.seat, score.team,
                     score.place, score.score, score.kills, score.assists, score.deaths);
        }
        // Halo 2 has everyone on a team of their own in a match without teams, and Halo 4 plays with up to eight.
        bool two = !out.scores.empty(), shared = false;
        for (auto& a : out.scores) {
            two = two && (a.team == 0 || a.team == 1);
            for (auto& b : out.scores) shared = shared || (&a != &b && a.team == b.team);
        }
        out.teams = two && (shared || Title(Current().title).number != 1);
        std::stable_sort(out.scores.begin(), out.scores.end(),
                         [](const Score& a, const Score& b) { return a.place < b.place; });
        std::lock_guard lock(s_mutex);
        s_results = std::move(out);
    }
}
