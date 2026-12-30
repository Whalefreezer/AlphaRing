#pragma once

#include <Windows.h>
#include <Xinput.h>

// The controllers XInput has no room for. XInput stops at four; Steam gives every controller a virtual one with a
// number, and Proton's XInput has the first four of those under the same numbers. The rest are read here, the way
// Proton's XInput reads its four: from their HID devices, whose paths have the number ("...xi_04#...").
//
// Only with Steam Input under Proton. Elsewhere none are found, and the first four work as ever.
namespace AlphaRing::Input::SteamPads {
    constexpr int kFirst = XUSER_MAX_COUNT, kLast = 15;

    void Start(); // a thread of its own, for as long as the game runs
    bool Read(int pad, XINPUT_STATE* state); // false: not connected
    void Vibrate(int pad, const XINPUT_VIBRATION& vibration);
}
