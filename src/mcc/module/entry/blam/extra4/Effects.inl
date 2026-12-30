#include "mcc/module/entry/PreservingThunk.h"

// What a player's own weapon gives off (muzzle flash, smoke) is made twice: at the weapon in their first person arms, for
// their eyes only, and at the one in their body's hands, for everyone else's. Whose eyes is a mask of four bits here, a
// user each: there's none for more players. They see their own weapon's as everyone else does, a little beside it.
namespace EXTRA_NAMESPACE {
    EntryFeature(EXTRA_NAME " extra players: effects", AT(PF_CAMERA_OF_USER), AT(PV_SORTING_CAMERA),
                 AT(FP_MARKERS_HOLDER_RETURN));
    static const bool s_part = Part(entry_feature_offsets);

    // The game's question, for whose eyes an effect it makes there is. (Another asker wants the arms themselves.)
    PreservedEntry(entry_holder, EXTRA_ENTRIES, AT(PF_FP_USER_WITH_WEAPON), fp_user_with_weapon, void* weapon,
                   void* which, void*, void*, __int64 caller) {
        if (t_bank >= 0 && caller - Module() != AT(FP_MARKERS_HOLDER_RETURN)) return kNone;
        return ((int(*)(void*, void*))entry_holder.m_pOriginal)(weapon, which);
    }

    // A weapon comes into a user's arms, or leaves them: effects it has already change eyes.
    EXTRA_ENTRY(entry_eyes, AT(PF_EFFECTS_FP_WEAPON), void, effects_fp_weapon, int user, int weapon, bool comes) {
        if (t_bank < 0) ((effects_fp_weapon_t)entry_eyes.m_pOriginal)(user, weapon, comes);
    }

    // ---- on the thread that draws: a bank's users are nobody in particular

    EXTRA_ENTRY(entry_sort, AT(PF_PARTICLES_SORT), void, particles_sort, int user) {
        ((particles_sort_t)entry_sort.m_pOriginal)(t_bank < 0 ? user : kNone);
        if (t_bank < 0) return;
        // it also notes the view's camera, by user
        if (auto camera = Call<void*>(AT(PF_CAMERA_OF_USER), user)) *At<void*>(AT(PV_SORTING_CAMERA)) = camera;
    }
    EXTRA_ENTRY(entry_effects_draw, AT(PF_EFFECTS_DRAW), void, effects_draw, int user, int pass) {
        ((effects_draw_t)entry_effects_draw.m_pOriginal)(t_bank < 0 ? user : kNone, pass);
    }
}
