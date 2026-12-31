#pragma once

#include <Windows.h>

// The splitscreen menus, in the look of the Xbox 360's blades. Every controller answers for its own player only:
//
// - The Players screen (Seats): everyone's seat side by side, over the whole screen. Any controller opens it with the
//   menu combo at MCC's menus, F4 anywhere. A free controller joins with A. More blades: Games (GamesPage.h),
//   Screen, Controls, Advanced.
// - The personal blade: in a game the menu combo opens a player's own settings in their own view, and the others play
//   on.
// - The prompt: in a game a controller nobody plays with is offered to drop in with A, or to take over from a player
//   whose controller is lost.
//
// Changes go into the menus' shared state (mcc/settings/MenuSettings) and the running game right away, and are saved a
// moment later. It all runs on the render thread; the functions marked so may be called from any.
namespace MCC::Guide {
    void Initialize(); // the sounds, once SDL's audio is open

    // Each frame: reads the controllers and acts on them.
    void Update();
    // Something of it is on screen: call Render inside an ImGui frame.
    bool Visible();
    void Render();

    void ToggleSeats();
    void CloseAll();

    // Any thread: the Players screen is open and has every controller; `player`'s personal blade is open; `pad` is
    // the guide's, for one or the other.
    bool SeatsOpen();
    bool BladeOpen(int player);
    bool HasPad(DWORD pad);
}
