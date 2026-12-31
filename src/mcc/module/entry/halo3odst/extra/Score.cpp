#include "Extra.h"

#include <cstring>

// Firefight keeps score of eight players, and doesn't check everywhere that it does: without a record of their own the
// first kill or death of a ninth stops the game. They get theirs from here.
namespace Halo3ODST::Entry::Extra {
    EntryFeature("ODST extra players: score", OFFSET_HALO3ODST_PF_SCORE_RECORD, OFFSET_HALO3ODST_PF_SCORE_POINTS,
                 OFFSET_HALO3ODST_PF_SCORE_TOTAL);
    static const bool s_part = Part(entry_feature_offsets);

    constexpr int kRecordSize = 0x340, kPointsSize = 0x110; // each begins with the player's id
    constexpr int kSlotScore = 0xB0;                        // the game's eight records, then what they come to
    constexpr int kTotalDone = 0x1C9CC, kMultiplier = 0x1C9D0, kTotal = 0x1C9D4;
    constexpr int kEarned = 0x10, kBonus = 0x1C, kLost = 0x14; // the last in the points

    template<int Size> struct Spares {
        alignas(16) unsigned char records[16][Size]; // by the player's index

        // The player's spare record. A new one only if the game has no room, which found says.
        unsigned char* Find(GameData data, int player, bool make, unsigned char* found) {
            auto at = PlayerAt(data, player & 0xFFFF);
            auto record = records[player & 15];
            if (!memcmp(record, at.at + kPlayerId, 8)) return record;
            if (found || !make) return found;
            memset(record, 0, Size);
            memcpy(record, at.at + kPlayerId, 8);
            return record;
        }
    };
    static Spares<kRecordSize> s_records;
    static Spares<kPointsSize> s_points;

    void ForgetScores() {
        memset(&s_records, 0, sizeof(s_records));
        memset(&s_points, 0, sizeof(s_points));
    }

    static bool Ours(GameData data, int player) {
        return player != kNone && Available() && Multiplayer(data) && PlayerAt(data, player & 0xFFFF).Here();
    }

    // The index stays none for a spare: it only says what other machines are to be told about.
    Halo3ODSTEntry(entry_record, OFFSET_HALO3ODST_PF_SCORE_RECORD, unsigned char*, score_record, void* records, int player,
                   bool make, int* index, bool* made) {
        auto record = ((score_record_t)entry_record.m_pOriginal)(records, player, make, index, made);
        auto data = Data();
        return Ours(data, player) ? s_records.Find(data, player, make, record) : record;
    }

    Halo3ODSTEntry(entry_points, OFFSET_HALO3ODST_PF_SCORE_POINTS, unsigned char*, score_points, void* unused, int player,
                   bool make, int* index, bool* made) {
        auto points = ((score_points_t)entry_points.m_pOriginal)(unused, player, make, index, made);
        auto data = Data();
        return Ours(data, player) ? s_points.Find(data, player, make, points) : points;
    }

    Halo3ODSTEntry(entry_total, OFFSET_HALO3ODST_PF_SCORE_TOTAL, void, score_total, bool timed) {
        auto data = Data();
        auto score = data[kSlotScore];
        bool done = *(int*)(score + kTotalDone) & 4;
        ((score_total_t)entry_total.m_pOriginal)(timed);
        if (done || !Available() || !Multiplayer(data)) return;
        for (int i = 0; i < 16; ++i) {
            auto record = s_records.records[i], points = s_points.records[i];
            int sum = *(int*)(record + kEarned) + *(int*)(record + kBonus) - *(int*)(points + kLost);
            *(float*)(score + kTotal) += (float)(int)(sum * *(float*)(score + kMultiplier));
        }
    }
}
