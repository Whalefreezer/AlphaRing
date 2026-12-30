#include "Extra.h"

#include <cmath>
#include <cstring>

// The game has an ear for each user, at the user's camera, and plays a sound as the ear nearest to it hears it. What
// happened round the extra players would be as quiet as it is from where players 1 to 4 stand. All that is done with an
// ear goes by its number, into an array in the sound engine's state: so that state moves to where there is room after it,
// further ears are put there, and their numbers handed out like the others.
namespace Halo3::Entry::Extra {
    EntryFeature("Halo 3 extra players: sound", OFFSET_HALO3_PV_SOUND_STATE, OFFSET_HALO3_PF_SOUND_DISTANCE,
                 OFFSET_HALO3_PV_SOUND_PLACES, OFFSET_HALO3_PF_SOUND_BSP, OFFSET_HALO3_PF_SOUND_MUFFLED,
                 OFFSET_HALO3_PV_SOUND_MUFFLED_MAX, OFFSET_HALO3_PF_AXES, OFFSET_HALO3_PF_TO_LOCAL);
    static const bool s_part = Part(entry_feature_offsets);

    struct Ear {
        int unknown;
        unsigned char bsp, cluster; // where on the map
        short nowhere;
        bool there, under_water;
        short pad;
        float axes[10], position[3], velocity[3];
        int unknown2;
    };
    static_assert(sizeof(Ear) == 0x50 && offsetof(Ear, axes) == 0xC && offsetof(Ear, position) == 0x34);
    constexpr int kStateSize = 0x2A4, kEars = 0xAC;

    // The numbers 0 to 3 are the users'; up to 6 would lie in the state. They also pick one of four floats in a 28 byte
    // entry (how much a moving source's pitch shifts): with these it's one of the four in an entry further on.
    static constexpr int Number(int extra) { return extra < 4 ? 7 + extra : 10 + extra; }

    alignas(16) static unsigned char s_state[kEars + (Number(kExtras - 1) + 1) * sizeof(Ear)];
    static Ear& EarOf(int extra) { return ((Ear*)(s_state + kEars))[Number(extra)]; }

    void ClearEars() {
        auto& state = *At<unsigned char*>(OFFSET_HALO3_PV_SOUND_STATE);
        if (state && state != s_state) {
            memcpy(s_state, state, kStateSize);
            state = s_state;
        }
        for (int extra = 0; extra < kExtras; ++extra) EarOf(extra).there = false;
    }

    void Listen(int extra, const unsigned char* observer) {
        auto& ear = EarOf(extra);
        ear.bsp = observer[0x128], ear.cluster = observer[0x129], ear.nowhere = -1;
        ear.under_water = false;
        Call(OFFSET_HALO3_PF_AXES, (void*)ear.axes, (const void*)(observer + 0x144), (const void*)(observer + 0x150));
        memcpy(ear.position, observer + 0x11C, sizeof(ear.position));
        Call(OFFSET_HALO3_PF_TO_LOCAL, (const void*)ear.axes, (const void*)(observer + 0x12C), (void*)ear.velocity);
        ear.there = true;
    }

    // Whether a sound that starts at `source` gets to the ear, as the game decides it for its own.
    static bool Reaches(const unsigned char* source, const Ear& ear, float distance, float farthest) {
        if (!(*(const unsigned short*)source & 0x900) && distance > farthest) return false;
        if (source[0] & 1) return true;
        auto bsp = source[0x34], cluster = source[0x35];
        if (bsp == 0xFF || ear.bsp == 0xFF) return false;
        if (bsp == ear.bsp && cluster == ear.cluster) return true;
        float muffled = 0;
        if (bsp == ear.bsp)
            muffled = Call<float>(OFFSET_HALO3_PF_SOUND_MUFFLED, Call<void*>(OFFSET_HALO3_PF_SOUND_BSP, (int)(signed char)bsp),
                                  ear.cluster, cluster);
        return *At<float>(OFFSET_HALO3_PV_SOUND_MUFFLED_MAX) > muffled * (distance / farthest);
    }

    // The game's choice among the users' ears, then the same among the extra ones; the nearer of the two has it.
    Halo3Entry(entry_nearest, OFFSET_HALO3_PF_SOUND_NEAREST, int, sound_nearest, unsigned char* source, float from, float to,
               float* distance) {
        float nearest = 0;
        int ear = ((sound_nearest_t)entry_nearest.m_pOriginal)(source, from, to, &nearest);
        if ((source[3] & 0xF) == 1 && *At<unsigned char*>(OFFSET_HALO3_PV_SOUND_STATE) == s_state) {
            int best = -1;
            float squared = 3.4e38f;
            for (int extra = 0; extra < kExtras; ++extra) {
                if (!EarOf(extra).there) continue;
                float d = Call<float>(OFFSET_HALO3_PF_SOUND_DISTANCE, Number(extra), (void*)source);
                if (d >= from * from && d < squared) best = extra, squared = d;
            }
            if (float d = best < 0 ? 0 : sqrtf(squared); best >= 0 && (ear < 0 || d < nearest) && Reaches(source, EarOf(best), d, to))
                ear = Number(best), nearest = d;
        }
        if (distance) *distance = nearest;
        return ear;
    }

    // What plays the sounds knows four listeners, and drops what's for another. They're all the same one, at the origin
    // looking ahead, as the places are relative to the ear by now: so any of the four will do.
    Halo3Entry(entry_place, OFFSET_HALO3_PF_SOUND_PLACE, void, sound_place) {
        auto list = At<unsigned long long>(OFFSET_HALO3_PV_SOUND_PLACES); // an SLIST_HEADER
        for (auto at = (unsigned char*)(list[1] & ~15ull); at; at = *(unsigned char**)at)
            if (auto& ear = *(unsigned*)(at + 0xC); ear >= kUsers) ear %= kUsers;
        ((sound_place_t)entry_place.m_pOriginal)();
    }
}
