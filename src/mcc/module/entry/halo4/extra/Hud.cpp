#include "Extra.h"

#include <cstring>
#include <intrin.h>

// The extra players' HUDs. The game has one set of them, a HUD's screens for each of its users, behind one pointer; each
// bank has a set of its own, filled and laid out with the bank in place, and drawn in its views.
namespace Halo4::Entry::Extra {
    EntryFeature("Halo 4 extra players: HUD", OFFSET_HALO4_PV_HUDS, OFFSET_HALO4_PF_HUD_USER_NEW,
                 OFFSET_HALO4_PF_HUD_USER_DELETE, OFFSET_HALO4_PF_HUD_STEP, OFFSET_HALO4_PF_HUD_KEEP, OFFSET_HALO4_PF_HUD_SCREENS,
                 OFFSET_HALO4_PF_HUD_UPDATE, OFFSET_HALO4_PF_HUD_RENDER, OFFSET_HALO4_PF_UI_LIST_REMOVE,
                 OFFSET_HALO4_PF_UI_COMMANDS_CLEAR, OFFSET_HALO4_PV_HUD_FADES, OFFSET_HALO4_PF_IN_GAME,
                 OFFSET_HALO4_UI_POOL_NEW_RETURN);
    static const bool s_part = Part(entry_feature_offsets);

    // A set: when it was last updated, then one for each user and two that are nobody's.
    constexpr int kHudFirst = 8, kHuds = 6, kHudSize = 0x1038;
    constexpr int kHudScreens = 0x128, kHudScreenCount = 0x1A8; // of a user's
    constexpr int kHudLayers = 0x6E0 - kHudFirst, kHudLayerSize = 0x4A0; // what to draw; from the set, as the game counts
    constexpr int kFades = 0x20; // timers for each user, outside the sets
    struct Set {
        alignas(16) unsigned char data[kHudFirst + kHuds * kHudSize];
        unsigned char fades[kFades];
        alignas(16) unsigned char keeper[0xA8]; // sees to it that each user has a HUD
        unsigned char* User(int user) { return data + kHudFirst + user * kHudSize; }
    };
    static Set s_sets[kBanks];
    static bool s_made = false;

    // What the UI makes comes from a pool of 13 MB, of which four HUDs take 11.
    constexpr size_t kPool = 0x4000000;

    Halo4SplitscreenEntry(entry_pool, OFFSET_HALO4_PF_POOL_NEW, void*, pool_new, const char* name, size_t size, void* c,
                          void* allocator) {
        auto original = (pool_new_t)entry_pool.m_pOriginal;
        if ((__int64)_ReturnAddress() == Module() + OFFSET_HALO4_UI_POOL_NEW_RETURN && size < kPool && Available())
            if (auto pool = original(name, kPool, c, allocator)) return pool;
        return original(name, size, c, allocator);
    }

    static void DeleteSets() {
        if (!s_made) return;
        for (auto& set : s_sets) for (int u = kHuds - 1; u >= 0; --u) Call(OFFSET_HALO4_PF_HUD_USER_DELETE, (void*)set.User(u));
        s_made = false;
    }

    Halo4SplitscreenEntry(entry_new, OFFSET_HALO4_PF_UI_NEW, void, ui_new) {
        ((ui_new_t)entry_new.m_pOriginal)();
        if (!Available()) return;
        for (auto& set : s_sets) {
            memset(&set, 0, sizeof(set));
            for (int u = 0; u < kHuds; ++u) Call(OFFSET_HALO4_PF_HUD_USER_NEW, (void*)set.User(u));
        }
        s_made = true;
    }

    Halo4SplitscreenEntry(entry_delete, OFFSET_HALO4_PF_UI_DELETE, void, ui_delete) {
        DeleteSets();
        ((ui_delete_t)entry_delete.m_pOriginal)();
    }

    // What the game does once a frame after its users' HUDs: fades to and from black, for the whole screen.
    Halo4SplitscreenEntry(entry_fade, OFFSET_HALO4_PF_HUD_STEP_REST, void, hud_step_rest, float dt) {
        if (t_bank < 0) ((hud_step_rest_t)entry_fade.m_pOriginal)(dt);
    }

    // A user's screens: what's in them, then what to draw. The game does the first in jobs, while the match goes on.
    static void StepUser(Set& set, int user) {
        unsigned most = 0xFFBFFFF, last = 0x40000;
        if (Call<int>(OFFSET_HALO4_PF_HUD_SCREENS, (void*)set.data, user, (void*)&most, true) > 0)
            Call<int>(OFFSET_HALO4_PF_HUD_SCREENS, (void*)set.data, user, (void*)&last, false);
        auto screens = (unsigned char**)(set.User(user) + kHudScreens);
        auto& count = *(unsigned*)(set.User(user) + kHudScreenCount);
        for (unsigned i = 0; i < count;) { // those that are over
            auto screen = screens[i];
            if (!(*(unsigned*)(screen + 0x88) >> 14 & 1)) ++i;
            else if (!Call<bool>(OFFSET_HALO4_PF_UI_LIST_REMOVE, (void*)screens, (void*)screen)) ++i;
            else (*(void (***)(void*))(screen + 8))[4](screen);
        }
        Call(OFFSET_HALO4_PF_HUD_UPDATE, (void*)set.data, user);
    }

    Halo4SplitscreenEntry(entry_huds, OFFSET_HALO4_PF_HUDS, void, huds) {
        ((huds_t)entry_huds.m_pOriginal)();
        auto data = Data();
        if (!s_made || !Available() || !Multiplayer(data)) return;
        auto& pointer = *At<unsigned char*>(OFFSET_HALO4_PV_HUDS);
        auto own = pointer;
        if (!own) return;
        auto fades = At<unsigned char>(OFFSET_HALO4_PV_HUD_FADES);
        unsigned char own_fades[kFades];
        memcpy(own_fades, fades, kFades);
        InEach(data, [&](int bank) {
            PreferencesScope preferences(bank);
            auto& set = s_sets[bank];
            memcpy(set.data, own, sizeof(int));
            memcpy(fades, set.fades, kFades);
            pointer = set.data;
            Call(OFFSET_HALO4_PF_HUD_STEP, FrameTime());
            Call(OFFSET_HALO4_PF_HUD_KEEP, (void*)set.keeper);
            for (int u = 0; u < kUsers; ++u) StepUser(set, u);
            pointer = own;
            memcpy(set.fades, fades, kFades);
        });
        memcpy(fades, own_fades, kFades);
    }

    // The thread that draws: the newest there is of one of a user's layers, as the game's own does it.
    Halo4SplitscreenEntry(entry_draw, OFFSET_HALO4_PF_HUD_DRAW, void, hud_draw, unsigned char* ui, int target, int user,
                          int layer, void** result, bool c) {
        if (t_bank < 0 || user >= kUsers) return ((hud_draw_t)entry_draw.m_pOriginal)(ui, target, user, layer, result, c);
        if (!s_made || !Call<bool>(OFFSET_HALO4_PF_IN_GAME)) return;
        auto at = (void* volatile*)(s_sets[t_bank].User(user) + kHudLayers + layer * kHudLayerSize);
        auto &free = at[0], &fresh = at[2], &shown = at[3];
        if (auto next = InterlockedExchangePointer(&fresh, nullptr)) {
            auto old = shown;
            shown = next;
            if (old) {
                Call(OFFSET_HALO4_PF_UI_COMMANDS_CLEAR, (void*)old);
                InterlockedCompareExchangePointer(&free, old, nullptr);
            }
        }
        auto commands = (unsigned char*)shown;
        if (commands && commands[0x34]) Call(OFFSET_HALO4_PF_HUD_RENDER, target, user, (void*)commands, (void*)result, c);
        if (result) *(void**)(ui + 4 + user * 8) = *result;
    }
}
