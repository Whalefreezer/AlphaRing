#include "Extra.h"

// What a player's own weapon gives off (muzzle flash, smoke, tracers) is made twice: at the weapon in their first person
// arms, for their eyes only, and at the one in their body's hands, for everyone else's. Whose eyes is a mask of four bits
// here (Halo 3 has eight, and three to spare): players 5 and up see their own weapon's as everyone else does.
namespace Halo3ODST::Entry::Extra {
    EntryFeature("ODST extra players: effects", OFFSET_HALO3ODST_PF_CAMERA_OF_USER, OFFSET_HALO3ODST_PV_SORTING_CAMERA);
    static const bool s_part = Part(entry_feature_offsets);

    // ---- on the thread that runs the game

    static bool s_marking = false; // in fp_markers: the question is just whether it's in the arms in sight

    // For whose eyes an effect the game makes there is. (With a bank in place it's looking at the bank's arms.)
    Halo3ODSTEntry(entry_holder, OFFSET_HALO3ODST_PF_FP_USER_WITH_WEAPON, int, fp_user_with_weapon, int weapon) {
        if (t_bank >= 0 && !s_marking && OnGameThread()) return kNone;
        return ((fp_user_with_weapon_t)entry_holder.m_pOriginal)(weapon);
    }

    // Where a marker (the muzzle) is on it. It asks the above.
    Halo3ODSTEntry(entry_marker, OFFSET_HALO3ODST_PF_FP_MARKERS, short, fp_markers, int weapon, int marker, void* out, short most) {
        auto original = (fp_markers_t)entry_marker.m_pOriginal;
        if (t_bank < 0 || !OnGameThread()) return original(weapon, marker, out, most);
        s_marking = true;
        short count = original(weapon, marker, out, most);
        s_marking = false;
        return count;
    }

    // A weapon comes into a user's arms, or leaves them: effects it has already change eyes.
    Halo3ODSTEntry(entry_eyes, OFFSET_HALO3ODST_PF_EFFECTS_FP_WEAPON, void, effects_fp_weapon, int user, int weapon, bool comes) {
        if (t_bank < 0) ((effects_fp_weapon_t)entry_eyes.m_pOriginal)(user, weapon, comes);
    }

    // ---- on the thread that draws: a bank's user is nobody in particular

    static int Eyes(int user) { return t_bank < 0 ? user : kNone; }

    Halo3ODSTEntry(entry_sort, OFFSET_HALO3ODST_PF_PARTICLES_SORT, void, particles_sort, int user) {
        ((particles_sort_t)entry_sort.m_pOriginal)(Eyes(user));
        if (t_bank < 0) return;
        // it also notes the view's camera, by user
        if (auto camera = Call<void*>(OFFSET_HALO3ODST_PF_CAMERA_OF_USER, user))
            *At<void*>(OFFSET_HALO3ODST_PV_SORTING_CAMERA) = camera;
    }
    Halo3ODSTEntry(entry_particles, OFFSET_HALO3ODST_PF_PARTICLES_DRAW, void, particles_draw, int user, int pass) {
        ((particles_draw_t)entry_particles.m_pOriginal)(Eyes(user), pass);
    }
    Halo3ODSTEntry(entry_beams, OFFSET_HALO3ODST_PF_BEAMS_DRAW, void, beams_draw, int user, int pass) {
        ((beams_draw_t)entry_beams.m_pOriginal)(Eyes(user), pass);
    }
    Halo3ODSTEntry(entry_trails, OFFSET_HALO3ODST_PF_TRAILS_DRAW, void, trails_draw, int user, int pass) {
        ((trails_draw_t)entry_trails.m_pOriginal)(Eyes(user), pass);
    }
}
