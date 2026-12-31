#pragma once

#include "Draw.h"

#include "mcc/splitscreen/Seats.h"

#include <Windows.h>

#include <string>
#include <vector>

// What the guide's pages share (Guide.cpp).
namespace MCC::Guide {
    enum Sound { SndOpen, SndClose, SndMove, SndPage, SndSelect, SndDenied, kSounds };
    void Play(Sound sound);
    void Notice(std::string text); // why something was refused, by the page's title

    // A direction held: one step at once, then repeated steps while held.
    struct Repeat {
        int dir = 0;
        ULONGLONG at = 0;
        int Step(int held, ULONGLONG now) {
            int step = 0;
            if (held != dir) { step = held; at = now + 380; }
            else if (held && now >= at) { step = held; at = now + 90; }
            dir = held;
            return step;
        }
    };

    struct Pad {
        bool connected = false, arrived = false; // arrived: connected since the last frame
        WORD held = 0, pressed = 0, released = 0;
        int x = 0, y = 0;         // steps this frame, repeats included
        int push = 0;             // left/right newly pushed this frame, no repeats
        ULONGLONG b_down = 0;     // B's press the seat acts on, 0 once used
        ULONGLONG lost_at = 0;    // when it was last there
        Repeat rx, ry;
    };

    // The keyboard plays player 1's part while the Players screen is open.
    constexpr int kKeyboard = MCC::Splitscreen::kMaxPads;

    float Ease(ULONGLONG since, ULONGLONG now, float time); // 0 to 1, slowing down
    ImU32 SeatColor(int seat);
    // Who's in a seat, small: their tag, or the seat's number, in their colour. `y` is its middle; returns its width.
    float BadgeWidth(float size, int seat);
    float Badge(ImDrawList* dl, float x, float y, float size, int seat, bool filled);
    const Draw::Gradient& TeamFill(int team);

    struct Hint { const char* buttons; const char* label; };
    float Hints(ImDrawList* dl, float x, float y, float size, float max_width, ImU32 color, const std::vector<Hint>& hints,
                bool centered);
    // The buttons as the dashboard placed them: Y over X at the left of the bottom band, B over A at the right, the
    // rest in between.
    struct Buttons { Hint y{}, x{}, b{}, a{}; std::vector<Hint> middle; };
}
