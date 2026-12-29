#pragma once

#include "imgui.h"

#include <functional>
#include <string>

// Drawing for the guide: glossy gradient shapes with curved sides, controller buttons and text, as ImGui draw-list
// calls. Sizes are in pixels; callers scale them.
namespace MCC::Guide::Draw {
    struct Gradient { ImU32 top, middle, bottom; }; // the middle colour sits at 45% of the height

    constexpr Gradient kGreen{IM_COL32(165, 207, 60, 255), IM_COL32(95, 154, 18, 255), IM_COL32(59, 109, 8, 255)};
    constexpr Gradient kOrange{IM_COL32(249, 181, 74, 255), IM_COL32(224, 125, 16, 255), IM_COL32(166, 84, 4, 255)};
    constexpr Gradient kBlue{IM_COL32(111, 183, 230, 255), IM_COL32(43, 120, 180, 255), IM_COL32(23, 79, 128, 255)};
    constexpr Gradient kSilver{IM_COL32(167, 176, 184, 255), IM_COL32(109, 121, 131, 255), IM_COL32(71, 80, 88, 255)};
    constexpr Gradient kRed{IM_COL32(238, 106, 92, 255), IM_COL32(194, 42, 34, 255), IM_COL32(131, 19, 15, 255)};
    constexpr Gradient kPage{IM_COL32(248, 249, 246, 255), IM_COL32(229, 232, 226, 255), IM_COL32(200, 206, 197, 255)};
    constexpr ImU32 kInk = IM_COL32(45, 51, 48, 255), kSoft = IM_COL32(89, 97, 91, 255), kTitle = IM_COL32(75, 122, 13, 255);

    struct Box {
        float x, y, w, h;
        float r() const { return x + w; }
        float b() const { return y + h; }
        Box Inset(float dx, float dy) const { return {x + dx, y + dy, w - 2 * dx, h - 2 * dy}; }
    };

    enum Corners { Top = 1, Bottom = 2, All = 3 };

    void Rect(ImDrawList* dl, const Box& box, const Gradient& fill, float radius, int corners = All);
    void Shadow(ImDrawList* dl, const Box& box, float radius, float size);
    void DashedRect(ImDrawList* dl, const Box& box, float radius, ImU32 color, float thickness);
    // A blade: straight on the side by the page, bowed on the other, its title running down it.
    void Blade(ImDrawList* dl, const Box& box, const Gradient& fill, bool bowed_right, const char* title, float text);

    enum Align { Left, Center, Right };
    float Width(float size, const std::string& text);
    // One line, cut to `width` with an ellipsis (0: whole), its left edge, middle or right edge at `x`.
    float Text(ImDrawList* dl, float x, float y, float size, ImU32 color, const std::string& text, Align align = Left,
               float width = 0);
    // Wrapped to `width`; returns its height. Null `dl` only measures.
    float Paragraph(ImDrawList* dl, float x, float y, float width, float size, ImU32 color, const std::string& text,
                    Align align = Left);
    void Arrow(ImDrawList* dl, float x, float y, float size, bool right, ImU32 color); // centered at x, y

    // A controller button `size` tall, its left edge at x; returns its width. "<>" is the D-pad's left and right.
    float Button(ImDrawList* dl, float x, float y, float size, const std::string& name);
    float ButtonWidth(float size, const std::string& name);

    void Helmet(ImDrawList* dl, float x, float y, float size, ImU32 color); // centered at x, y

    // Moves and fades what has been drawn since `start` (dl->VtxBuffer.Size then).
    void Animate(ImDrawList* dl, int start, float dx, float alpha);
}
