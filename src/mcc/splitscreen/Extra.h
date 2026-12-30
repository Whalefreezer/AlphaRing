#pragma once

#include "Seats.h"

#include "mcc/CGamepadMapping.h"
#include "mcc/CUserProfile.h"

struct _XINPUT_GAMEPAD;
struct _XINPUT_VIBRATION;

// The players beyond a game's four local ones: seats kGameSeats and up. "Extra 0" is the fifth player.
//
// The menus decide who plays, with what controller and settings, and publish it here each frame; the game knows nothing
// of these players. A module that can keep them in its game (module/entry/halo3/extra) says so while its match runs, and
// takes everything about them from here.
namespace MCC::Splitscreen::Extra {
    // What the menus have set for a player, in the forms a game takes from MCC for the others.
    struct Settings {
        unsigned version = 0; // counts up with each change
        long long id = 0;     // stands in for an Xbox user id
        wchar_t name[16] = {};
        int team = 0;
        CUserProfile profile{};
        CGamepadMapping mapping{};
    };

    // ---- the menus' side
    void Publish();  // once a frame, under MenuSettings::Mutex()
    bool Hosted();   // the running game has them now
    int ShownSeats(); // the seats that have a view in the running game

    // ---- a game module's side, on any thread
    int Wanted();                                       // how many there should be now
    bool Read(int extra, _XINPUT_GAMEPAD& gamepad);     // their controller, as the game should see it; false: none
    void Rumble(int extra, const _XINPUT_VIBRATION& vibration);
    bool Changed(int extra, unsigned version, Settings& settings); // a copy, if it isn't `version` any more
    void Host();                                        // "my match is running, with room for them": at least every second
}
