#include "Lab.h"

#ifdef ALPHARING_LAB

#include <cstdlib>
#include <cstring>
#include "input/Input.h"

namespace Lab {
    static bool s_file = false;
    static GetState_t s_real = nullptr;

    Shared* Get() {
        static Shared* s_shared = [] () -> Shared* {
            char path[512];
            if (!GetEnvironmentVariableA("ALPHARING_LAB", path, sizeof(path))) // Steam starts it: a file by the DLL
                strcpy_s(path, "alpha_ring_lab.bin");
            HANDLE file = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                      OPEN_EXISTING, 0, nullptr);
            HANDLE map = file == INVALID_HANDLE_VALUE ? nullptr : CreateFileMappingA(file, nullptr, PAGE_READWRITE, 0, 4096, nullptr);
            auto shared = map ? (Shared*)MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, 4096) : nullptr;
            s_file = shared != nullptr;
            static Shared s_own;
            if (!shared) shared = &s_own;
            shared->magic = 0x3142414C;
            return shared;
        }();
        return s_shared;
    }

    bool ByHand() { return !s_file || (Get()->flags & 1); }

    void SetReal(GetState_t get_state) { s_real = get_state; }

    static DWORD Read(DWORD pad, XINPUT_GAMEPAD& now) {
        auto shared = Get();
        if (s_file) {
            now = shared->pad[pad];
            return shared->pads & (1u << pad) ? ERROR_SUCCESS : ERROR_DEVICE_NOT_CONNECTED;
        }
        XINPUT_STATE state;
        DWORD result = s_real ? s_real(pad, &state) : ERROR_DEVICE_NOT_CONNECTED;
        if (result == ERROR_SUCCESS) now = state.Gamepad;
        return result;
    }

    static SRWLOCK s_lock = SRWLOCK_INIT;
    static int s_drives[4] = {0, 1, 2, 3}; // the player each controller plays: a seat 0-3, or from 4 beyond them
    static bool s_down[4];
    static bool s_lent[4];      // seats a controller moved to in this match
    static DWORD s_missed[4];   // when the seat's own controller was last found missing

    void NewMatch() {
        if (!ByHand()) return;
        auto lab = Get();
        AcquireSRWLockExclusive(&s_lock);
        lab->bodies = lab->extras = lab->grid = 0;
        for (int i = 0; i < 4; ++i) s_drives[i] = i, s_lent[i] = false;
        memset(lab->pad + 4, 0, sizeof(XINPUT_GAMEPAD) * kExtras);
        ReleaseSRWLockExclusive(&s_lock);
    }

    bool Lent(int pad) { return pad >= 0 && pad < 4 && s_lent[pad] && GetTickCount() - Get()->seen < 3000; }

    // The two combos, and the state for the player each controller plays.
    static void Drive(DWORD pad, XINPUT_GAMEPAD& now) {
        constexpr WORD kHold = XINPUT_GAMEPAD_LEFT_SHOULDER | XINPUT_GAMEPAD_RIGHT_SHOULDER;
        constexpr WORD kArrows = XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_RIGHT;
        auto lab = Get();
        bool held = (now.wButtons & kHold) == kHold && GetTickCount() - lab->seen < 1000;
        bool down = held && (now.wButtons & kArrows);
        if (down && !s_down[pad]) {
            int seats = lab->seats, total = seats + lab->bodies;
            if ((now.wButtons & XINPUT_GAMEPAD_DPAD_UP) && lab->bodies < kExtras && total < kPlayers) {
                lab->extras = ++lab->bodies;
                lab->grid = total + 1 <= 4 ? 2 : 3;
            } else if (now.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT) {
                int at = s_drives[pad];
                if (at >= 4) lab->pad[at] = {};
                at = (at >= 4 ? seats + at - 4 : at) + 1;
                if (at >= total) at = 0;
                s_drives[pad] = at < seats ? at : 4 + at - seats;
                if (at < seats && at != (int)pad) s_lent[at] = true, AlphaRing::Input::RequestPadRescan();
            }
        }
        s_down[pad] = down;
        if (held) now.wButtons &= ~(kHold | kArrows);
    }

    DWORD WINAPI GetState(DWORD pad, XINPUT_STATE* state) noexcept {
        if (!state || pad >= 4) return ERROR_DEVICE_NOT_CONNECTED;
        XINPUT_GAMEPAD now{};
        // A seat without a controller of its own, lent to one that moved there: it counts as having one, at rest when
        // nobody plays it, for as long as the match is drawn. (One that came and went would be a controller unplugged.)
        // Its own is asked for only now and then: asking for one that isn't there takes long.
        DWORD ticks = GetTickCount();
        bool lent = Lent(pad);
        DWORD result = lent && ticks - s_missed[pad] < 1000 ? ERROR_DEVICE_NOT_CONNECTED : Read(pad, now);
        if (result != ERROR_SUCCESS) {
            if (!lent) return result;
            if (ticks - s_missed[pad] >= 1000) s_missed[pad] = ticks;
            now = {};
        }

        AcquireSRWLockExclusive(&s_lock);
        if (ByHand()) {
            Drive(pad, now);
            if (s_drives[pad] >= 4) Get()->pad[s_drives[pad]] = now;
            if (s_drives[pad] != (int)pad) now = {};
            for (DWORD other = 0; other < 4; ++other) { // someone else plays this seat
                XINPUT_GAMEPAD theirs;
                if (other == pad || s_drives[other] != (int)pad || Read(other, theirs) != ERROR_SUCCESS) continue;
                Drive(other, theirs);
                if (s_drives[other] == (int)pad) now = theirs;
            }
        }
        static XINPUT_GAMEPAD s_last[4];
        static DWORD s_packet[4];
        if (memcmp(&now, &s_last[pad], sizeof(now))) s_last[pad] = now, ++s_packet[pad];
        state->dwPacketNumber = s_packet[pad];
        state->Gamepad = now;
        ReleaseSRWLockExclusive(&s_lock);
        return ERROR_SUCCESS;
    }

    bool PaintGrid(void (*fill)(short*, unsigned), int width, int height) {
        auto lab = Get();
        int columns = Columns(*lab), total = lab->seats + lab->extras;
        if (!columns) return false;
        for (int cell = total; cell < columns * columns; ++cell) { // nobody's: else what was last there stays
            int x = cell % columns, y = cell / columns;
            short rect[4] = {(short)(height * y / columns), (short)(width * x / columns),
                             (short)(height * (y + 1) / columns), (short)(width * (x + 1) / columns)};
            fill(rect, 0xFF000000);
        }
        for (int i = 1; i < columns; ++i) {
            short x = (short)(width * i / columns), y = (short)(height * i / columns);
            short down[4] = {0, (short)(x - 1), (short)height, (short)(x + 1)};
            short across[4] = {(short)(y - 1), 0, (short)(y + 1), (short)width};
            fill(down, 0xFF000000), fill(across, 0xFF000000);
        }
        return true;
    }
}

#endif
