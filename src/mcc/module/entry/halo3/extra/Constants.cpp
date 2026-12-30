#include "Extra.h"

#include <cstring>
#include <iterator>

// With nine views the thread that draws is what limits the frame rate, and over a third of its time went into asking for
// fresh memory for shader constants (Map with WRITE_DISCARD): once for each buffer written to since the last draw, also
// when what was written is what it held already. Those writes are left out. It helps any number of players.
namespace Halo3::Entry::Extra {
    EntryFeature("Halo 3 extra players: constants", OFFSET_HALO3_PV_CONSTANT_BUFFERS);
    static const bool s_part = Part(entry_feature_offsets);

    struct ConstantBuffer {
        void* unknown;
        unsigned char* contents;
        void* unknown2;
        void* made; // the ID3D11Buffer
        void* unknown3[2];
    };
    static_assert(sizeof(ConstantBuffer) == 0x30);

    Halo3Entry(entry_constants, OFFSET_HALO3_PF_CONSTANTS_WRITE, void, constants_write, ConstantBuffer* buffer, int offset,
               const void* data, int size) {
        static void* s_filled[0x800]; // the D3D buffers that got their first contents
        auto index = buffer - At<ConstantBuffer>(OFFSET_HALO3_PV_CONSTANT_BUFFERS);
        if (buffer->contents && buffer->made && index >= 0 && index < (long long)std::size(s_filled)) {
            if (s_filled[index] == buffer->made && !memcmp(buffer->contents + offset, data, size)) return;
            s_filled[index] = buffer->made;
        }
        ((constants_write_t)entry_constants.m_pOriginal)(buffer, offset, data, size);
    }
}
