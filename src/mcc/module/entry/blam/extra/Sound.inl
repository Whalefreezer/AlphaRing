// Part of a game's extra/Sound.cpp, after its Extra.h. That gives:
//   struct Ear                     with .there, .position; kStateSize, kEars: the sound state's size and where they are in it
//   int Number(int extra)          an extra player's ear's; the game's are 0 to 3
//   void MoveEar(Ear&, const unsigned char* observer)   to a user's camera
//   bool Reaches(source, ear, distance, farthest)       whether a sound that starts at `source` gets to it, as the game
//                                                       decides it for its own
//   kPlaceEar                      where a sound's ear is in the list EXTRA_SOUND_PLACES
//   EXTRA_SOUND_STATE, _NEAREST, _DISTANCE, _PLACE, _PLACES   offsets

#include <cmath>
#include <cstring>

// The game has an ear for each user, at the user's camera, and plays a sound as the ear nearest to it hears it. What
// happened round the extra players would be as quiet as it is from where players 1 to 4 stand. All that is done with an
// ear goes by its number, into an array in the sound engine's state: so that state moves to where there is room after it,
// further ears are put there, and their numbers handed out like the others.
namespace EXTRA_NAMESPACE {
    alignas(16) static unsigned char s_state[kEars + (Number(kExtras - 1) + 1) * sizeof(Ear)];
    static Ear& EarOf(int extra) { return ((Ear*)(s_state + kEars))[Number(extra)]; }

    void ClearEars() {
        auto& state = *At<unsigned char*>(EXTRA_SOUND_STATE);
        if (state && state != s_state) {
            memcpy(s_state, state, kStateSize);
            state = s_state;
        }
        for (int extra = 0; extra < kExtras; ++extra) EarOf(extra).there = false;
    }

    void Listen(int extra, const unsigned char* observer) {
        auto& ear = EarOf(extra);
        MoveEar(ear, observer);
        ear.there = true;
    }

    // The game's choice among the users' ears, then the same among the extra ones; the nearer of the two has it.
    EXTRA_ENTRY(entry_nearest, EXTRA_SOUND_NEAREST, int, sound_nearest, unsigned char* source, float from, float to,
               float* distance) {
        float nearest = 0;
        int ear = ((sound_nearest_t)entry_nearest.m_pOriginal)(source, from, to, &nearest);
        if ((source[3] & 0xF) == 1 && *At<unsigned char*>(EXTRA_SOUND_STATE) == s_state) {
            int best = -1;
            float squared = 3.4e38f;
            for (int extra = 0; extra < kExtras; ++extra) {
                if (!EarOf(extra).there) continue;
                float d = Call<float>(EXTRA_SOUND_DISTANCE, Number(extra), (void*)source);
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
    EXTRA_ENTRY(entry_place, EXTRA_SOUND_PLACE, void, sound_place) {
        auto list = At<unsigned long long>(EXTRA_SOUND_PLACES); // an SLIST_HEADER
        for (auto at = (unsigned char*)(list[1] & ~15ull); at; at = *(unsigned char**)at)
            if (auto& ear = *(unsigned*)(at + kPlaceEar); ear >= kUsers) ear %= kUsers;
        ((sound_place_t)entry_place.m_pOriginal)();
    }
}
