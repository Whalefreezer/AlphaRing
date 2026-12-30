#include "TestPads.h"

#ifdef ALPHARING_TEST

#include <cstddef>
#include <cstring>
#include <iterator>

namespace AlphaRing::Input::TestPads {
    static_assert(offsetof(Shared, seats) == 0xC8 && offsetof(Shared, action) == 0x100 && offsetof(Shared, rumble) == 0x980);

    Shared* Get() {
        static Shared* s_shared = []() -> Shared* {
            HANDLE file = CreateFileA("alpha_ring_test.bin", GENERIC_READ | GENERIC_WRITE,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
            if (file == INVALID_HANDLE_VALUE) return nullptr;
            HANDLE map = CreateFileMappingA(file, nullptr, PAGE_READWRITE, 0, sizeof(Shared), nullptr);
            auto shared = map ? (Shared*)MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared)) : nullptr;
            if (shared) shared->magic = 0x31545241;
            return shared;
        }();
        return s_shared;
    }

    bool Plays() { return Get() && !(Get()->pads & kReal); }

    void Shared::Actions(const unsigned char* actions, int size) {
        for (int i = 0; i < 16; ++i)
            memcpy(action[i], actions + i * size, size < (int)sizeof(action[i]) ? size : sizeof(action[i]));
    }

    void Shared::Drew(int own, int beyond, long long start, long long at, const void* state) {
        static long long s_last;
        LARGE_INTEGER now, rate;
        QueryPerformanceCounter(&now), QueryPerformanceFrequency(&rate);
        seats = own, extras = beyond;
        ticks = now.QuadPart - s_last, s_last = now.QuadPart;
        extra_ticks = now.QuadPart - start, frequency = rate.QuadPart;
        module = at, tls = (long long)state;
        ++frames;
    }

    DWORD Read(DWORD pad, XINPUT_STATE* state) {
        static XINPUT_GAMEPAD s_last[MCC::Splitscreen::kMaxPads];
        static DWORD s_packet[MCC::Splitscreen::kMaxPads];
        auto shared = Get();
        if (pad >= std::size(s_last) || !(shared->pads & (1u << pad))) return ERROR_DEVICE_NOT_CONNECTED;
        state->Gamepad = shared->pad[pad];
        if (memcmp(&state->Gamepad, &s_last[pad], sizeof(s_last[pad]))) s_last[pad] = state->Gamepad, ++s_packet[pad];
        state->dwPacketNumber = s_packet[pad];
        return ERROR_SUCCESS;
    }
}

#endif
