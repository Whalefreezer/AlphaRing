#include "Extra.h"

// What a player's own weapon gives off (muzzle flash, smoke, tracers) is made twice: at the weapon in their first person
// arms, for their eyes only, and at the one in their body's hands, for everyone else's. Whose eyes is a mask of eight
// bits, a user each, of which the game uses four. Players 5 to 7 get the next three: "user" 4 to 6 here. The last bit
// can't be had: the mask is read as a signed number, so whoever is in third person, whom the game counts as user 31,
// would have it too. Players 8 and 9 see their own weapon's as everyone else does, a little beside it.
namespace Halo3::Entry::Extra {
    EntryFeature("Halo 3 extra players: effects", OFFSET_HALO3_PF_CAMERA_OF_USER, OFFSET_HALO3_PV_SORTING_CAMERA);
    static const bool s_part = Part(entry_feature_offsets);

    constexpr int kEyes = 7;

    // ---- on the thread that runs the game: an effect is made, and moves with the arms

    // While one lives, reading a user's arms reads a bank's (-1: the game's own). Only reading: nothing is copied.
    struct Peek {
        GameData data;
        int was = t_bank;
        unsigned char *arms, *orientations;
        Peek(GameData data, int bank) : data(data), arms(data[SlotArms]), orientations(data[SlotOrientations]) {
            if (bank == was) return;
            auto& from = bank < 0 ? g_own : g_banks[bank];
            Point(from.Of(SlotArms), from.Of(SlotOrientations));
            t_bank = bank;
        }
        ~Peek() { Point(arms, orientations), t_bank = was; }
        void Point(unsigned char* a, unsigned char* o) {
            *(unsigned char**)(data.base + SlotArms) = a, *(unsigned char**)(data.base + SlotOrientations) = o;
        }
    };

    static int UserHolding(const unsigned char* arms, int weapon) {
        for (int u = 0; u < kUsers; ++u)
            for (int hand = 0; hand < 2; ++hand)
                if (*(const int*)(arms + u * kArmsSize + kArmsWeapon + hand * kArmsHandSize) == weapon) return u;
        return kNone;
    }

    static bool s_peeking = false; // in fp_markers: the question is about the arms in sight alone
    static bool Applies() { return (g_used[0] || t_bank >= 0) && OnGameThread(); } // else it's all the game's own

    // In whose arms a weapon is: 0 to 3, the game's users; then the banks'.
    static int Holder(int weapon) {
        auto live = Data()[SlotArms];
        for (int b = -1; b < kBanks; ++b) {
            if (b >= 0 && b != t_bank && !g_used[b]) continue;
            int user = UserHolding(b == t_bank ? live : (b < 0 ? g_own : g_banks[b]).Of(SlotArms), weapon);
            if (user != kNone) return (b + 1) * kUsers + user;
        }
        return kNone;
    }

    // The game's question, for whose eyes an effect it makes there is.
    Halo3Entry(entry_holder, OFFSET_HALO3_PF_FP_USER_WITH_WEAPON, int, fp_user_with_weapon, int weapon) {
        if (weapon == kNone || s_peeking || !Applies()) return ((fp_user_with_weapon_t)entry_holder.m_pOriginal)(weapon);
        int holder = Holder(weapon);
        return holder < kEyes ? holder : kNone;
    }

    // Where a marker (the muzzle) is on it. It asks the above, and takes the answer for one of four users.
    Halo3Entry(entry_marker, OFFSET_HALO3_PF_FP_MARKERS, short, fp_markers, int weapon, int marker, void* out, short most) {
        auto original = (fp_markers_t)entry_marker.m_pOriginal;
        if (weapon == kNone || !Applies()) return original(weapon, marker, out, most);
        int holder = Holder(weapon);
        if (holder == kNone) return 0;
        Peek peek(Data(), holder / kUsers - 1);
        s_peeking = true;
        short count = original(weapon, marker, out, most);
        s_peeking = false;
        return count;
    }

    // A weapon comes into a user's arms, or leaves them: effects it has already change eyes.
    Halo3Entry(entry_eyes, OFFSET_HALO3_PF_EFFECTS_FP_WEAPON, void, effects_fp_weapon, int user, int weapon, bool comes) {
        if (t_bank >= 0) user += kUsers * (t_bank + 1);
        if (user < kEyes) ((effects_fp_weapon_t)entry_eyes.m_pOriginal)(user, weapon, comes);
    }

    // The place on the arms an effect is at. It has the mask, and the first user in it.
    template <class F> static void InArmsOf(signed char* effect, F&& run) {
        auto& user = effect[0x43];
        if (!effect[0x42] || user < 0 || !Applies()) return run();
        auto was = user;
        Peek peek(Data(), was / kUsers - 1);
        user = (signed char)(was % kUsers);
        run();
        user = was;
    }
    Halo3Entry(entry_node, OFFSET_HALO3_PF_EFFECT_NODE, void, effect_node, signed char* effect, short node, void* out) {
        InArmsOf(effect, [&] { ((effect_node_t)entry_node.m_pOriginal)(effect, node, out); });
    }
    Halo3Entry(entry_node_now, OFFSET_HALO3_PF_EFFECT_NODE_NOW, void, effect_node_now, signed char* effect, short node, void* out,
               bool now) {
        InArmsOf(effect, [&] { ((effect_node_now_t)entry_node_now.m_pOriginal)(effect, node, out, now); });
    }

    // ---- on the thread that draws: for whose eyes

    // Draws for the eyes of a bank's user. What the game looks up of the user behind them (two leaf functions, 0x155158 and
    // 0xF8B04, which can't be hooked: their callers count on registers they leave alone) is lent to it where it looks.
    // Nobody else reads there: this state is this thread's.
    template <class F> static void WithEyes(int user, F&& draw) {
        if (t_bank < 0 || user < 0) return draw(user);
        int eyes = (t_bank + 1) * kUsers + user;
        if (eyes >= kEyes) return draw(kNone);
        auto data = Data();
        auto perspective = (int*)(data[SlotDirector] + 0x604);       // 0: first person; every 12 bytes
        auto zoom = (short*)(data[SlotControl] + 0x53A);             // every 0x80 bytes
        int own_perspective = perspective[eyes * 3];
        short own_zoom = zoom[eyes * 0x40];
        perspective[eyes * 3] = perspective[user * 3], zoom[eyes * 0x40] = zoom[user * 0x40];
        draw(eyes);
        perspective[eyes * 3] = own_perspective, zoom[eyes * 0x40] = own_zoom;
    }

    Halo3Entry(entry_sort, OFFSET_HALO3_PF_PARTICLES_SORT, void, particles_sort, int user) {
        WithEyes(user, [](int eyes) { ((particles_sort_t)entry_sort.m_pOriginal)(eyes); });
        if (t_bank < 0) return;
        // it also notes the view's camera, by user
        if (auto camera = Call<void*>(OFFSET_HALO3_PF_CAMERA_OF_USER, user)) *At<void*>(OFFSET_HALO3_PV_SORTING_CAMERA) = camera;
    }
    Halo3Entry(entry_particles, OFFSET_HALO3_PF_PARTICLES_DRAW, void, particles_draw, int user, int pass) {
        WithEyes(user, [=](int eyes) { ((particles_draw_t)entry_particles.m_pOriginal)(eyes, pass); });
    }
    Halo3Entry(entry_beams, OFFSET_HALO3_PF_BEAMS_DRAW, void, beams_draw, int user, int pass) {
        WithEyes(user, [=](int eyes) { ((beams_draw_t)entry_beams.m_pOriginal)(eyes, pass); });
    }
    Halo3Entry(entry_trails, OFFSET_HALO3_PF_TRAILS_DRAW, void, trails_draw, int user, int pass) {
        WithEyes(user, [=](int eyes) { ((trails_draw_t)entry_trails.m_pOriginal)(eyes, pass); });
    }
}
