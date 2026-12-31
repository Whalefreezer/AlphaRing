#pragma once

#include "Draw.h"

#include <vector>

// The look of the Xbox 360's first dashboard (2005-2008), drawn from captures of it: blades that run off the top and
// bottom of the screen, silver but for the open one, their edges bowed in toward the page, each with its name in a tab
// cut out of it; the page in its blade's colour, between a darker band for the title and one for the buttons.
namespace MCC::Guide::Draw {
    struct Skin { ImU32 top, middle, bottom, glow, band, tab; };

    constexpr Skin kGamesGreen{IM_COL32(112, 186, 84, 255), IM_COL32(92, 190, 58, 255), IM_COL32(106, 178, 84, 255),
                               IM_COL32(150, 236, 92, 255), IM_COL32(34, 112, 24, 255), IM_COL32(112, 208, 66, 255)};
    constexpr Skin kLiveOrange{IM_COL32(214, 158, 100, 255), IM_COL32(232, 162, 58, 255), IM_COL32(222, 178, 108, 255),
                               IM_COL32(250, 208, 92, 255), IM_COL32(196, 104, 24, 255), IM_COL32(236, 170, 70, 255)};
    constexpr Skin kMediaBlue{IM_COL32(104, 160, 208, 255), IM_COL32(74, 146, 212, 255), IM_COL32(112, 166, 210, 255),
                              IM_COL32(140, 200, 246, 255), IM_COL32(22, 78, 138, 255), IM_COL32(100, 166, 222, 255)};
    constexpr Skin kSystemPurple{IM_COL32(168, 142, 212, 255), IM_COL32(152, 118, 218, 255), IM_COL32(180, 156, 222, 255),
                                 IM_COL32(204, 180, 252, 255), IM_COL32(88, 52, 152, 255), IM_COL32(168, 136, 226, 255)};
    constexpr Skin kGraphite{IM_COL32(150, 160, 166, 255), IM_COL32(128, 140, 148, 255), IM_COL32(156, 164, 170, 255),
                             IM_COL32(190, 202, 208, 255), IM_COL32(56, 66, 74, 255), IM_COL32(146, 158, 166, 255)};

    struct BladeTab { const char* name; const Skin* skin; };

    struct Blades {
        Box area;                 // all of it, top to bottom
        std::vector<BladeTab> tabs;
        int open = 0;             // the blade whose page shows
        int before = 0;           // the one that showed before, while turning
        float turn = 1;           // 0: still at `before`, 1: at `open`
        float unit = 1;           // pixels per pixel of a 1080p screen, for lines and text
        float step = 68;          // a blade's width, in units
        float left = 60, right = 60; // silver beyond the first and last blade, in units; 0: the page's edge is bare
        float header = 0.117f, footer = 0.167f; // the bands' share of the height
        float apart = 0;          // how far the two stacks still are from their places, in pixels, as it opens
    };

    struct Page { Box header, body, footer; }; // where text can go, clear of the bowed edges

    Page DrawBlades(ImDrawList* dl, const Blades& blades);

    // A glossy plate on a page: the chosen row, a box. And the engraved line between rows.
    void Plate(ImDrawList* dl, const Box& box, float radius, float unit, bool lit = true);
    void Groove(ImDrawList* dl, float x0, float x1, float y, float unit);
    // White text with the dashboard's dark edge below it.
    float Engraved(ImDrawList* dl, float x, float y, float size, const std::string& text, Align align = Left, float width = 0);
}
