#include "Lab.h"

#ifdef ALPHARING_LAB

// With nine views the game's drawing thread is what limits the frame rate, and over a third of its time went into asking
// for fresh memory for shader constants (Map with WRITE_DISCARD): once for each buffer written to since the last draw,
// also when what was written is what it held already. Those writes are left out.
#include <cstring>
#include "mcc/module/entry/halo3/halo3.h"

namespace Halo3::Entry::LabSpeed {
    DefOffset(OFFSET_CONSTANTS, 0x2AF248) // void (buffer*, int offset, data*, int size): into its copy, marked as changed
    constexpr int kBuffers = 0x2D3A470, kBufferSize = 0x30, kCount = 0x800;

    Halo3Entry(entry_constants, OFFSET_CONSTANTS, void, constants, unsigned char* buffer, int offset, const void* data, int size) {
        static void* s_filled[kCount]; // the D3D buffers that got their first contents from the copy
        auto lab = Lab::Get();
        __int64 module = entry_constants.m_target - entry_constants.m_offset;
        auto index = (buffer - (unsigned char*)(module + kBuffers)) / kBufferSize;
        auto copy = *(unsigned char**)(buffer + 8);
        void* made = *(void**)(buffer + 0x18);
        if (lab && copy && made && index >= 0 && index < kCount) {
            ++lab->log[17];
            if (s_filled[index] == made && !lab->wasteful && !memcmp(copy + offset, data, size)) {
                ++lab->log[18];
                return;
            }
            s_filled[index] = made;
        }
        ((constants_t)entry_constants.m_pOriginal)(buffer, offset, data, size);
    }
}

#endif
