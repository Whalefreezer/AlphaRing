// Part of a game's extra/Constants.cpp, after its Extra.h and with EXTRA_CONSTANTS_WRITE, _CONSTANTS_SEND and _CONSTANT_BUFFERS.

#include <cstddef>
#include <cstring>

// With nine views the thread that draws is what limits the frame rate, and over a third of its time went into asking for
// fresh memory for shader constants (Map with WRITE_DISCARD): once for each buffer written to since the last draw, also
// when what was written is what it held already. Those writes are left out. It helps any number of players.
namespace EXTRA_NAMESPACE {
    struct ConstantBuffer {
        int largest, size; // how much of it is sent, which differs from draw to draw
        unsigned char* contents;
        char unknown;
        bool changed;      // to be sent before the next draw that uses it
        void* made;        // the ID3D11Buffer, one of a few of different sizes
        void* unknown2[2];
    };
    static_assert(sizeof(ConstantBuffer) == 0x30 && offsetof(ConstantBuffer, changed) == 0x11);

    EXTRA_ENTRY(entry_constants, EXTRA_CONSTANTS_WRITE, void, constants_write, ConstantBuffer* buffer, int offset,
               const void* data, int size) {
        if (buffer->contents && !memcmp(buffer->contents + offset, data, size)) return;
        ((constants_write_t)entry_constants.m_pOriginal)(buffer, offset, data, size);
    }

    // Sends what a shader uses, if it's changed. That the contents are as they were doesn't mean the D3D buffer has them:
    // it may be another one now, or have been sent with less in it.
    struct ConstantList { int count; unsigned char buffers[1]; }; // 0xFF: none
    EXTRA_ENTRY(entry_send, EXTRA_CONSTANTS_SEND, bool, constants_send, ConstantList* list) {
        static struct { void* made; int size; } s_sent[0x100];
        auto buffers = At<ConstantBuffer>(EXTRA_CONSTANT_BUFFERS);
        for (int i = 0; i < list->count; ++i) {
            if (list->buffers[i] == 0xFF) continue;
            auto& buffer = buffers[list->buffers[i]];
            auto& sent = s_sent[list->buffers[i]];
            if (sent.made != buffer.made || sent.size < buffer.size) buffer.changed = true;
            if (buffer.changed) sent = {buffer.made, buffer.size};
        }
        return ((constants_send_t)entry_send.m_pOriginal)(list);
    }
}
