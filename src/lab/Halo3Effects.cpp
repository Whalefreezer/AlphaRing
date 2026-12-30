#include "Halo3Banks.h"

#ifdef ALPHARING_LAB

// What a player's own weapon gives off (muzzle flash, smoke) has the user whose eyes alone it is for, a bit each. Players
// beyond the seats are drawn as users 0 to 3, so whenever player 1 fired, the weapons of those drawn as user 0 flashed
// too. For them these ask as no one, as the game does for a view from outside: they get what everybody else sees of it.
#include "mcc/module/entry/halo3/halo3.h"

namespace Halo3::Entry::LabEffects {
    DefOffset(OFFSET_PARTICLES, 0x223C2C) // void (int user, int pass)
    DefOffset(OFFSET_SORT, 0x222694)      // void (int user): which particles the view has, by pass
    DefOffset(OFFSET_BEAMS, 0x22663C)
    DefOffset(OFFSET_TRAILS, 0x2279B0)

    constexpr int kCamera = 0x17EB20, kSorting = 0x46BB6B8;

    static int Asker(int user) { return Lab::Banks::t_bank >= 0 ? -1 : user; }

    Halo3Entry(entry_particles, OFFSET_PARTICLES, void, particles, int user, int pass) {
        ((particles_t)entry_particles.m_pOriginal)(Asker(user), pass);
    }
    Halo3Entry(entry_sort, OFFSET_SORT, void, sort, int user) {
        ((sort_t)entry_sort.m_pOriginal)(Asker(user));
        if (Lab::Banks::t_bank < 0) return;
        __int64 module = entry_sort.m_target - entry_sort.m_offset; // it also notes the view's camera, by user
        if (auto camera = ((void* (*)(int))(module + kCamera))(user)) *(void**)(module + kSorting) = camera;
    }
    Halo3Entry(entry_beams, OFFSET_BEAMS, void, beams, int user, int pass) {
        ((beams_t)entry_beams.m_pOriginal)(Asker(user), pass);
    }
    Halo3Entry(entry_trails, OFFSET_TRAILS, void, trails, int user, int pass) {
        ((trails_t)entry_trails.m_pOriginal)(Asker(user), pass);
    }
}

#endif
