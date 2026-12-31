#include "Extra.h"

#include <cstring>

namespace Halo3ODST::Entry::Extra {
    EntryFeature("ODST extra players: sound", OFFSET_HALO3ODST_PV_SOUND_STATE, OFFSET_HALO3ODST_PF_SOUND_DISTANCE,
                 OFFSET_HALO3ODST_PV_SOUND_PLACES, OFFSET_HALO3ODST_PF_SOUND_BSP, OFFSET_HALO3ODST_PF_SOUND_MUFFLED,
                 OFFSET_HALO3ODST_PV_SOUND_MUFFLED_MAX, OFFSET_HALO3ODST_PF_AXES, OFFSET_HALO3ODST_PF_TO_LOCAL,
                 OFFSET_HALO3ODST_PF_SOUND_NEAREST, OFFSET_HALO3ODST_PF_SOUND_PLACE);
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
    constexpr int kStateSize = 0x2B8, kEars = 0xAC, kPlaceEar = 0xC;

    // The numbers 0 to 3 are the users'; up to 6 would lie in the state. They also pick one of four floats in a 28 byte
    // entry (how much a moving source's pitch shifts): with these it's one of the four in an entry further on.
    static constexpr int Number(int extra) { return extra < 4 ? 7 + extra : 10 + extra; }

    static void MoveEar(Ear& ear, const unsigned char* observer) {
        ear.bsp = observer[0x128], ear.cluster = observer[0x129], ear.nowhere = -1;
        ear.under_water = false;
        Call(OFFSET_HALO3ODST_PF_AXES, (void*)ear.axes, (const void*)(observer + 0x144), (const void*)(observer + 0x150));
        memcpy(ear.position, observer + 0x11C, sizeof(ear.position));
        Call(OFFSET_HALO3ODST_PF_TO_LOCAL, (const void*)ear.axes, (const void*)(observer + 0x12C), (void*)ear.velocity);
    }

    static bool Reaches(const unsigned char* source, const Ear& ear, float distance, float farthest) {
        if (!(*(const unsigned short*)source & 0x900) && distance > farthest) return false;
        if (source[0] & 1) return true;
        auto bsp = source[0x34], cluster = source[0x35];
        if (bsp == 0xFF || ear.bsp == 0xFF) return false;
        if (bsp == ear.bsp && cluster == ear.cluster) return true;
        float muffled = 0;
        if (bsp == ear.bsp)
            muffled = Call<float>(OFFSET_HALO3ODST_PF_SOUND_MUFFLED, Call<void*>(OFFSET_HALO3ODST_PF_SOUND_BSP, (int)(signed char)bsp),
                                  ear.cluster, cluster);
        return *At<float>(OFFSET_HALO3ODST_PV_SOUND_MUFFLED_MAX) > muffled * (distance / farthest);
    }
}

#define EXTRA_SOUND_STATE OFFSET_HALO3ODST_PV_SOUND_STATE
#define EXTRA_SOUND_NEAREST OFFSET_HALO3ODST_PF_SOUND_NEAREST
#define EXTRA_SOUND_DISTANCE OFFSET_HALO3ODST_PF_SOUND_DISTANCE
#define EXTRA_SOUND_PLACE OFFSET_HALO3ODST_PF_SOUND_PLACE
#define EXTRA_SOUND_PLACES OFFSET_HALO3ODST_PV_SOUND_PLACES
#include "mcc/module/entry/blam/extra/Sound.inl"
