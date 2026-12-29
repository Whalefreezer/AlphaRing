#include "Lab.h"

#ifdef ALPHARING_LAB

#include <cstdlib>
#include <cstring>

namespace Lab {
    Shared* Get() {
        static Shared* s_shared = [] () -> Shared* {
            char path[512];
            if (!GetEnvironmentVariableA("ALPHARING_LAB", path, sizeof(path))) // Steam starts it: a file by the DLL
                strcpy_s(path, "alpha_ring_lab.bin");
            HANDLE file = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                      OPEN_EXISTING, 0, nullptr);
            if (file == INVALID_HANDLE_VALUE) return nullptr;
            HANDLE map = CreateFileMappingA(file, nullptr, PAGE_READWRITE, 0, 4096, nullptr);
            auto shared = map ? (Shared*)MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, 4096) : nullptr;
            if (shared) shared->magic = 0x3142414C;
            return shared;
        }();
        return s_shared;
    }

    DWORD WINAPI GetState(DWORD pad, XINPUT_STATE* state) noexcept {
        auto shared = Get();
        if (!shared || !state || pad >= 4 || !(shared->pads & (1u << pad))) return ERROR_DEVICE_NOT_CONNECTED;
        static XINPUT_GAMEPAD s_last[4];
        static DWORD s_packet[4];
        XINPUT_GAMEPAD now = shared->pad[pad];
        if (memcmp(&now, &s_last[pad], sizeof(now))) s_last[pad] = now, ++s_packet[pad];
        state->dwPacketNumber = s_packet[pad];
        state->Gamepad = now;
        return ERROR_SUCCESS;
    }
}

#endif
