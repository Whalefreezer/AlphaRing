#pragma once

#include <Windows.h>
#include <Xinput.h>

namespace AlphaRing {
    namespace Input {
        bool Init();
        bool Shutdown();
        bool Update();
        // Safe for per-frame polling: skips disconnected slots (cached
        // connected mask) to avoid XInputGetState's stall on empty slots,
        // and always zeroes *pState when returning false.
        bool GetXInputGetState(DWORD dwUserIndex, XINPUT_STATE* pState);
        // Full rescan of the controller slots on the next poll; called on
        // WM_DEVICECHANGE so hot-plug is detected at once.
        void RequestPadRescan();
        void SetState(DWORD dwUserIndex, XINPUT_VIBRATION* pVibration);
        // Keeps the Start of a menu combo from the game: `gamepad` as it should see it (Input.cpp).
        void HoldBackCombo(DWORD pad, XINPUT_GAMEPAD& gamepad);
        // The guide (mcc/guide) has controller `pad`: while its menu is open, and after it closes until what was held then
        // (the A or B that closed it) is let go, so the game and MCC's menus see the pad released.
        bool PadTakenByMenu(DWORD pad, const XINPUT_GAMEPAD& gamepad);
        // The Players screen is open: the game and MCC's menus get no input.
        bool XboxMenuOpen();
    };
}