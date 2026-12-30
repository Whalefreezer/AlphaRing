#include "Extra.h"

#include <cstring>

namespace HaloReach::Entry::Extra {
    EntryFeature("Reach extra players: sound", OFFSET_HALOREACH_PV_SOUND_STATE, OFFSET_HALOREACH_PF_SOUND_DISTANCE,
                 OFFSET_HALOREACH_PV_SOUND_PLACES, OFFSET_HALOREACH_PV_ACTIVE_BSPS, OFFSET_HALOREACH_PF_AXES,
                 OFFSET_HALOREACH_PF_TO_LOCAL, OFFSET_HALOREACH_PF_SOUND_NEAREST, OFFSET_HALOREACH_PF_SOUND_PLACE);
    static const bool s_part = Part(entry_feature_offsets);

    struct Ear {
        int first;
        unsigned char bsp, cluster; // where on the map
        short pad;
        float axes[10], position[3], velocity[3];
        int last;
        bool there, under_water;
        short pad2;
        int unknown;
    };
    static_assert(sizeof(Ear) == 0x54 && offsetof(Ear, axes) == 8 && offsetof(Ear, position) == 0x30 && offsetof(Ear, there) == 0x4C);
    constexpr int kStateSize = 0x44C, kEars = 0xBC, kPlaceEar = 0x14;

    // The numbers up to 10 would lie in the state. They also pick one of four floats in a 28 byte entry (how much a moving
    // source's pitch shifts): with these it's one of the four in an entry further on.
    static constexpr int Number(int extra) { return extra < 4 ? 14 + extra : 17 + extra; }

    static void MoveEar(Ear& ear, const unsigned char* observer) {
        auto camera = observer + kObserverCamera;
        ear.first = 'lshd', ear.last = 'lsft';
        ear.bsp = camera[0xC], ear.cluster = camera[0xD];
        ear.under_water = false;
        Call(OFFSET_HALOREACH_PF_AXES, (void*)ear.axes, (const void*)(camera + 0x28), (const void*)(camera + 0x34));
        memcpy(ear.position, camera, sizeof(ear.position));
        Call(OFFSET_HALOREACH_PF_TO_LOCAL, (const void*)ear.axes, (const void*)(camera + 0x10), (void*)ear.velocity);
    }

    static bool Reaches(const unsigned char* source, const Ear& ear, float distance, float farthest) {
        if (!(*(const unsigned short*)source & 0x240) && distance > farthest) return false;
        if (source[0] & 1) return true;
        auto bsp = source[0x34];
        return bsp < 16 && ear.bsp != 0xFF && *At<unsigned>(OFFSET_HALOREACH_PV_ACTIVE_BSPS) >> bsp & 1;
    }
}

#define EXTRA_SOUND_STATE OFFSET_HALOREACH_PV_SOUND_STATE
#define EXTRA_SOUND_NEAREST OFFSET_HALOREACH_PF_SOUND_NEAREST
#define EXTRA_SOUND_DISTANCE OFFSET_HALOREACH_PF_SOUND_DISTANCE
#define EXTRA_SOUND_PLACE OFFSET_HALOREACH_PF_SOUND_PLACE
#define EXTRA_SOUND_PLACES OFFSET_HALOREACH_PV_SOUND_PLACES
#include "mcc/module/entry/blam/extra/Sound.inl"
