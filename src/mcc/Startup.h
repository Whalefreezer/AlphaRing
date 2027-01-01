#pragma once

#include "common.h"

#include <Xinput.h>

// From launch straight to MCC's main menu: without the logo videos, and with the title screen's "press start" answered.
// Nothing of the game's files changes, and with it off MCC starts as it always did. docs/STARTUP.md
namespace MCC::Startup {
    bool SkipChosen();
    void ChooseSkip(bool on); // saved with the menu settings; for the next launch

    void Initialize(); // as early as the settings are known: the videos start within the first seconds
    void Tick();       // on MCC's own thread, all the time (mcc/games/Launch.cpp)

    // What MCC reads from a controller: the title screen's button, for the moment it's pressed.
    void Press(XINPUT_GAMEPAD& gamepad);
}
