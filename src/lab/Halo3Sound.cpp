#include "Halo3Banks.h"

#ifdef ALPHARING_LAB

// The game has an ear for each seat, at the seat's camera, and plays a sound as the ear nearest to it hears it (0xABCEC
// picks). Players beyond the seats had none: what happened round them was as quiet as it is from where players 1-4 stand.
// All that is done with an ear goes by its number, into an array in the sound engine's state. So that state moves to where
// there is room after it, further ears are put there, and their numbers handed out like the others.
#include <cmath>
#include "mcc/module/entry/halo3/halo3.h"

namespace Lab::Sound {
    constexpr int kState = 0xA49150, kStateSize = 0x2A4, kEars = 0xAC, kEar = 0x50; // the state's pointer
    constexpr int kAxes = 0x11F958, kLocal = 0x120C9C;

    // The numbers 0-3 are the seats', up to 6 would lie in the state. They also pick one of four floats in a 28 byte entry
    // (how much a moving source's pitch shifts): with these it's one of the four in an entry further on.
    static int Number(int extra) { return extra < 4 ? 7 + extra : 10 + extra; }

    alignas(16) static unsigned char s_state[kEars + 18 * kEar];

    void Frame(__int64 module) {
        auto& state = *(unsigned char**)(module + kState);
        if (state && state != s_state) {
            memcpy(s_state, state, kStateSize);
            state = s_state;
        }
        for (int i = 0; i < kExtras; ++i) s_state[kEars + Number(i) * kEar + 8] = 0;
    }

    void Listen(__int64 module, int extra, const unsigned char* observer) {
        auto ear = s_state + kEars + Number(extra) * kEar;
        if (!observer) return;
        *(int*)(ear + 4) = 0xFFFF0000 | *(unsigned short*)(observer + 0x128); // where on the map; not under water
        ear[9] = 0;
        ((void (*)(void*, const void*, const void*))(module + kAxes))(ear + 0xC, observer + 0x144, observer + 0x150);
        memcpy(ear + 0x34, observer + 0x11C, 12);
        ((void (*)(const void*, const void*, void*))(module + kLocal))(ear + 0xC, observer + 0x12C, ear + 0x40);
        ear[8] = 1;
    }
}

namespace Halo3::Entry::LabSound {
    using namespace Lab::Sound;

    DefOffset(OFFSET_NEAREST, 0xABCEC) // int (source*, float nearest, float farthest, float* distance): an ear, or -1
    constexpr int kSquared = 0xABEB4, kBsp = 0x9BB88, kMuffled = 0x2315B8, kFar = 0x84742C;

    // The same choice as the game's, among the ears beyond the seats; the nearer of the two has it.
    Halo3Entry(entry_nearest, OFFSET_NEAREST, int, nearest, unsigned char* source, float from, float to, float* distance) {
        float theirs = 0;
        if (auto ears = *(unsigned char**)(entry_nearest.m_target - entry_nearest.m_offset + kState); ears && Lab::Get()->together)
            memcpy(ears + kEars + kEar, ears + kEars, kEar);
        int ear = ((nearest_t)entry_nearest.m_pOriginal)(source, from, to, &theirs);
        __int64 module = entry_nearest.m_target - entry_nearest.m_offset;
        if ((source[3] & 0xF) == 1 && *(unsigned char**)(module + kState) == s_state && !Lab::Get()->deaf) {
            int best = -1;
            float squared = 3.4e38f;
            for (int i = 0; i < Lab::kExtras; ++i) {
                if (!s_state[kEars + Number(i) * kEar + 8]) continue;
                float d = ((float (*)(int, void*))(module + kSquared))(Number(i), source);
                if (d >= from * from && d < squared) best = Number(i), squared = d;
            }
            float d = best < 0 ? 0 : sqrtf(squared);
            if (best >= 0 && !(source[0] & 1)) { // is there a way from there to here?
                auto here = s_state + kEars + best * kEar + 4, there = source + 0x34;
                if (there[0] == 0xFF || here[0] == 0xFF) best = -1;
                else if (*(short*)here != *(short*)there) {
                    float muffled = 0;
                    if (here[0] == there[0])
                        muffled = ((float (*)(void*, unsigned char, unsigned char))(module + kMuffled))(
                            ((void* (*)(int))(module + kBsp))((signed char)here[0]), here[1], there[1]);
                    if (!(*(float*)(module + kFar) > muffled * (d / to))) best = -1;
                }
            }
            if (!(*(unsigned short*)source & 0x900) && d > to) best = -1;
            if (best >= 0 && (ear < 0 || d < theirs)) ear = best, theirs = d, ++Lab::Get()->log[15];
            else ++Lab::Get()->log[16];
        }
        if (distance) *distance = theirs;
        return ear;
    }

    DefOffset(OFFSET_PLACE, 0xF9888) // void (): takes the list of sounds and where each is, seen from its ear
    constexpr int kPlaces = 0x2154680;

    // What plays the sounds knows four listeners, and drops what's for another. They're all the same one, at the origin
    // looking ahead, as the places are relative to the ear by now: so any of the four will do.
    Halo3Entry(entry_place, OFFSET_PLACE, void, place) {
        auto list = (unsigned long long*)(entry_place.m_target - entry_place.m_offset + kPlaces); // an SLIST_HEADER
        for (auto at = (unsigned char*)(list[1] & ~15ull); at; at = *(unsigned char**)at)
            if (auto& ear = *(unsigned*)(at + 0xC); ear > 3) ear &= 3, ++Lab::Get()->log[19];
        ((place_t)entry_place.m_pOriginal)();
    }
}

#endif
