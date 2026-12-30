#include <cstring>
#include <intrin.h>

// The extra players' HUDs. The game has one set of them, a HUD's screens for each of its users, behind one pointer; each
// bank has a set of its own, filled and laid out with the bank in place, and drawn in its views.
namespace EXTRA_NAMESPACE {
    EntryFeature(EXTRA_NAME " extra players: HUD", AT(PV_HUDS), AT(PF_HUD_USER_NEW),
                 AT(PF_HUD_USER_DELETE), AT(PF_HUD_STEP), AT(PF_HUD_KEEP), AT(PF_HUD_SCREENS),
                 AT(PF_HUD_UPDATE), AT(PF_HUD_RENDER), AT(PF_UI_LIST_REMOVE),
                 AT(PF_UI_COMMANDS_CLEAR), AT(PV_HUD_FADES), AT(PF_IN_GAME),
                 AT(UI_POOL_NEW_RETURN));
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

    // What the UI makes comes from a pool of 13 MB (in Halo 4), of which four HUDs take 11.
    constexpr size_t kPool = 0x4000000;

    EXTRA_ENTRY(entry_pool, AT(PF_POOL_NEW), void*, pool_new, const char* name, size_t size, void* c,
                          void* allocator) {
        auto original = (pool_new_t)entry_pool.m_pOriginal;
        if ((__int64)_ReturnAddress() == Module() + AT(UI_POOL_NEW_RETURN) && size < kPool && Available())
            if (auto pool = original(name, kPool, c, allocator)) return pool;
        return original(name, size, c, allocator);
    }

    static void DeleteSets() {
        if (!s_made) return;
        for (auto& set : s_sets) for (int u = kHuds - 1; u >= 0; --u) Call(AT(PF_HUD_USER_DELETE), (void*)set.User(u));
        s_made = false;
    }

    EXTRA_ENTRY(entry_new, AT(PF_UI_NEW), void, ui_new) {
        ((ui_new_t)entry_new.m_pOriginal)();
        if (!Available()) return;
        for (auto& set : s_sets) {
            memset(&set, 0, sizeof(set));
            for (int u = 0; u < kHuds; ++u) Call(AT(PF_HUD_USER_NEW), (void*)set.User(u));
        }
        s_made = true;
    }

    EXTRA_ENTRY(entry_delete, AT(PF_UI_DELETE), void, ui_delete) {
        DeleteSets();
        ((ui_delete_t)entry_delete.m_pOriginal)();
    }

    // What the game does once a frame after its users' HUDs: fades to and from black, for the whole screen.
    EXTRA_ENTRY(entry_fade, AT(PF_HUD_STEP_REST), void, hud_step_rest, float dt) {
        if (t_bank < 0) ((hud_step_rest_t)entry_fade.m_pOriginal)(dt);
    }

    // A user's screens: what's in them, then what to draw. The game does the first in jobs, while the match goes on.
    static void StepUser(Set& set, int user) {
        unsigned most = 0xFFBFFFF, last = 0x40000;
        if (Call<int>(AT(PF_HUD_SCREENS), (void*)set.data, user, (void*)&most, true) > 0)
            Call<int>(AT(PF_HUD_SCREENS), (void*)set.data, user, (void*)&last, false);
        auto screens = (unsigned char**)(set.User(user) + kHudScreens);
        auto& count = *(unsigned*)(set.User(user) + kHudScreenCount);
        for (unsigned i = 0; i < count;) { // those that are over
            auto screen = screens[i];
            if (!(*(unsigned*)(screen + kHudScreenFlags) >> 14 & 1)) ++i;
            else if (!Call<bool>(AT(PF_UI_LIST_REMOVE), (void*)screens, (void*)screen)) ++i;
            else (*(void (***)(void*))(screen + 8))[4](screen);
        }
        Call(AT(PF_HUD_UPDATE), (void*)set.data, user);
    }

    EXTRA_ENTRY(entry_huds, AT(PF_HUDS), void, huds) {
        ((huds_t)entry_huds.m_pOriginal)();
        auto data = Data();
        if (!s_made || !Available() || !Multiplayer(data)) return;
        auto& pointer = *At<unsigned char*>(AT(PV_HUDS));
        auto own = pointer;
        if (!own) return;
        auto fades = At<unsigned char>(AT(PV_HUD_FADES));
        unsigned char own_fades[kFades];
        memcpy(own_fades, fades, kFades);
        InEach(data, [&](int bank) {
            PreferencesScope preferences(bank);
            auto& set = s_sets[bank];
            memcpy(set.data, own, sizeof(int));
            memcpy(fades, set.fades, kFades);
            pointer = set.data;
            Call(AT(PF_HUD_STEP), FrameTime());
            Call(AT(PF_HUD_KEEP), (void*)set.keeper);
            for (int u = 0; u < kUsers; ++u) StepUser(set, u);
            pointer = own;
            memcpy(set.fades, fades, kFades);
        });
        memcpy(fades, own_fades, kFades);
    }

    // The thread that draws: the newest there is of one of a user's layers, as the game's own does it.
    EXTRA_ENTRY(entry_draw, AT(PF_HUD_DRAW), void, hud_draw, unsigned char* ui, int target, int user,
                          int layer, void** result, bool c) {
        if (t_bank < 0 || user >= kUsers) return ((hud_draw_t)entry_draw.m_pOriginal)(ui, target, user, layer, result, c);
        if (!s_made || !Call<bool>(AT(PF_IN_GAME))) return;
        auto at = (void* volatile*)(s_sets[t_bank].User(user) + kHudLayers + layer * kHudLayerSize);
        auto &free = at[0], &fresh = at[2], &shown = at[3];
        if (auto next = InterlockedExchangePointer(&fresh, nullptr)) {
            auto old = shown;
            shown = next;
            if (old) {
                Call(AT(PF_UI_COMMANDS_CLEAR), (void*)old);
                InterlockedCompareExchangePointer(&free, old, nullptr);
            }
        }
        auto commands = (unsigned char*)shown;
        if (commands && commands[0x34]) Call(AT(PF_HUD_RENDER), target, user, (void*)commands, (void*)result, c);
        if (result) *(void**)(ui + 4 + user * 8) = *result;
    }
}
