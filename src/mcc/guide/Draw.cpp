#define NOMINMAX
#include "Draw.h"

#include "render/imgui/ImGui.h"

#include <algorithm>
#include <cmath>

namespace MCC::Guide::Draw {
    static ImFont* Font() { return AlphaRing::Render::ImGui::MenuFont(); }

    static ImU32 Mix(ImU32 a, ImU32 b, float t) {
        ImVec4 x = ImGui::ColorConvertU32ToFloat4(a), y = ImGui::ColorConvertU32ToFloat4(b);
        return ImGui::ColorConvertFloat4ToU32({x.x + (y.x - x.x) * t, x.y + (y.y - x.y) * t, x.z + (y.z - x.z) * t,
                                               x.w + (y.w - x.w) * t});
    }

    static ImU32 At(const Gradient& g, float t) {
        constexpr float kMiddle = 0.45f;
        return t < kMiddle ? Mix(g.top, g.middle, t / kMiddle) : Mix(g.middle, g.bottom, (t - kMiddle) / (1 - kMiddle));
    }

    // Fills between two sides, given as x at each height from the top, in thin slices: ImGui's own gradient rectangle
    // has neither rounded corners nor three colours. The sides are then drawn over with a smooth line.
    static void Fill(ImDrawList* dl, float y0, float y1, const Gradient& fill, const std::function<float(float)>& left,
                     const std::function<float(float)>& right, bool smooth_left, bool smooth_right) {
        float height = y1 - y0;
        if (height <= 0) return;
        int slices = std::clamp((int)(height / 3.0f), 8, 160);
        ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
        dl->PrimReserve(slices * 6, (slices + 1) * 2);
        auto first = (ImDrawIdx)dl->_VtxCurrentIdx;
        for (int i = 0; i <= slices; ++i) {
            float t = (float)i / slices, y = height * t;
            ImU32 color = At(fill, t);
            dl->PrimWriteVtx({left(y), y0 + y}, uv, color);
            dl->PrimWriteVtx({right(y), y0 + y}, uv, color);
            if (i == slices) break;
            auto v = (ImDrawIdx)(first + i * 2);
            for (int k : {0, 1, 3, 0, 3, 2}) dl->PrimWriteIdx((ImDrawIdx)(v + k));
        }
        const auto smooth = [&](const std::function<float(float)>& side) {
            for (int half = 0; half < 2; ++half) { // two colours are close enough for a hairline
                for (int i = 0; i <= slices / 2; ++i) {
                    float y = height * (half * 0.5f + 0.5f * i / (slices / 2));
                    dl->PathLineTo({side(y), y0 + y});
                }
                dl->PathStroke(At(fill, half ? 0.75f : 0.3f), 0, 1.5f);
            }
        };
        if (smooth_left) smooth(left);
        if (smooth_right) smooth(right);
    }

    void Rect(ImDrawList* dl, const Box& box, const Gradient& fill, float radius, int corners) {
        const auto inset = [=](float y) {
            float d = 0;
            if ((corners & Top) && y < radius) d = radius - y;
            else if ((corners & Bottom) && y > box.h - radius) d = y - (box.h - radius);
            return d > 0 ? radius - std::sqrt(std::max(0.0f, radius * radius - d * d)) : 0.0f;
        };
        Fill(dl, box.y, box.b(), fill, [&](float y) { return box.x + inset(y); },
             [&](float y) { return box.r() - inset(y); }, true, true);
        // the light catching the top edge
        dl->AddLine({box.x + radius, box.y + 1}, {box.r() - radius, box.y + 1}, IM_COL32(255, 255, 255, 110), 2.0f);
    }

    void Shadow(ImDrawList* dl, const Box& box, float radius, float size) {
        constexpr int kLayers = 6;
        for (int i = 0; i < kLayers; ++i) {
            float grow = size * (i + 1) / kLayers;
            dl->AddRectFilled({box.x - grow * 0.6f, box.y - grow * 0.2f}, {box.r() + grow * 0.6f, box.b() + grow},
                              IM_COL32(0, 0, 0, 26), radius + grow);
        }
    }

    void DashedRect(ImDrawList* dl, const Box& box, float radius, ImU32 color, float thickness) {
        float dash = thickness * 3.5f, gap = thickness * 2.5f;
        const auto line = [&](ImVec2 a, ImVec2 b) {
            float length = std::hypot(b.x - a.x, b.y - a.y);
            ImVec2 step((b.x - a.x) / length, (b.y - a.y) / length);
            for (float at = 0; at < length; at += dash + gap) {
                float to = std::min(at + dash, length);
                dl->AddLine({a.x + step.x * at, a.y + step.y * at}, {a.x + step.x * to, a.y + step.y * to}, color, thickness);
            }
        };
        line({box.x + radius, box.y}, {box.r() - radius, box.y});
        line({box.x + radius, box.b()}, {box.r() - radius, box.b()});
        line({box.x, box.y + radius}, {box.x, box.b() - radius});
        line({box.r(), box.y + radius}, {box.r(), box.b() - radius});
        const auto corner = [&](float x, float y, int from) {
            dl->PathArcToFast({x, y}, radius, from, from + 3);
            dl->PathStroke(color, 0, thickness);
        };
        corner(box.x + radius, box.y + radius, 6);
        corner(box.r() - radius, box.y + radius, 9);
        corner(box.r() - radius, box.b() - radius, 0);
        corner(box.x + radius, box.b() - radius, 3);
    }

    void Blade(ImDrawList* dl, const Box& box, const Gradient& fill, bool bowed_right, const char* title, float text) {
        float half = box.h * 0.5f, bow = std::min(box.w * 0.55f, half);
        const auto curve = [=](float y) {
            float d = (y - half) / half;
            return bow * (1.0f - std::sqrt(std::max(0.0f, 1.0f - d * d * 0.98f)));
        };
        const auto left = [=](float y) { return bowed_right ? box.x : box.x + curve(y); };
        const auto right = [=](float y) { return bowed_right ? box.r() - curve(y) : box.r(); };
        Fill(dl, box.y, box.b(), fill, left, right, !bowed_right, bowed_right);
        // gloss: light along the straight side, dark toward the bow
        constexpr ImU32 kLight = IM_COL32(255, 255, 255, 80), kNone = IM_COL32(255, 255, 255, 0);
        float x0 = bowed_right ? box.x : box.r() - box.w * 0.45f, x1 = x0 + box.w * 0.45f;
        dl->AddRectFilledMultiColor({x0, box.y}, {x1, box.b()}, bowed_right ? kLight : kNone, bowed_right ? kNone : kLight,
                                    bowed_right ? kNone : kLight, bowed_right ? kLight : kNone);
        const auto& bowed = bowed_right ? std::function<float(float)>(right) : std::function<float(float)>(left);
        for (int i = 0; i <= 48; ++i) dl->PathLineTo({bowed(box.h * i / 48), box.y + box.h * i / 48});
        dl->PathStroke(IM_COL32(0, 0, 0, 70), 0, 2.0f);

        // the title, turned to read downward
        ImVec2 size = Font()->CalcTextSizeA(text, FLT_MAX, 0, title);
        float cx = box.x + box.w * (bowed_right ? 0.46f : 0.54f), top = box.y + box.h * 0.09f;
        int start = dl->VtxBuffer.Size;
        dl->AddText(Font(), text, {2, 2}, IM_COL32(0, 0, 0, 110), title);
        dl->AddText(Font(), text, {0, 0}, IM_COL32_WHITE, title);
        for (int i = start; i < dl->VtxBuffer.Size; ++i) {
            ImVec2 p = dl->VtxBuffer[i].pos;
            dl->VtxBuffer[i].pos = {cx + size.y * 0.5f - p.y, top + p.x};
        }
    }

    float Width(float size, const std::string& text) { return Font()->CalcTextSizeA(size, FLT_MAX, 0, text.c_str()).x; }

    float Text(ImDrawList* dl, float x, float y, float size, ImU32 color, const std::string& text, Align align, float width) {
        std::string shown = text;
        if (width > 0 && Width(size, text) > width) {
            const char* end = nullptr;
            Font()->CalcTextSizeA(size, std::max(0.0f, width - Width(size, "...")), 0, text.c_str(), nullptr, &end);
            shown = std::string(text.c_str(), end) + "...";
        }
        float w = Width(size, shown);
        x -= align == Center ? w * 0.5f : align == Right ? w : 0;
        dl->AddText(Font(), size, {std::floor(x), std::floor(y)}, color, shown.c_str());
        return w;
    }

    float Paragraph(ImDrawList* dl, float x, float y, float width, float size, ImU32 color, const std::string& text,
                    Align align) {
        float top = y;
        const char* at = text.c_str();
        const char* end = at + text.size();
        while (at < end) {
            const char* stop = Font()->CalcWordWrapPositionA(size / Font()->FontSize, at, end, width);
            if (stop == at) ++stop; // a word wider than the line
            if (dl) Text(dl, align == Center ? x + width * 0.5f : align == Right ? x + width : x, y, size, color,
                         std::string(at, stop), align);
            y += size * 1.12f;
            for (at = stop; at < end && (*at == ' ' || *at == '\n');) ++at;
        }
        return y - top;
    }

    void Arrow(ImDrawList* dl, float x, float y, float size, bool right, ImU32 color) {
        float d = right ? size * 0.5f : -size * 0.5f, h = size * 0.5f;
        if (right) dl->AddTriangleFilled({x - d * 0.8f, y - h}, {x + d, y}, {x - d * 0.8f, y + h}, color);
        else dl->AddTriangleFilled({x - d * 0.8f, y + h}, {x + d, y}, {x - d * 0.8f, y - h}, color);
    }

    static bool Round(const std::string& name) { return name == "A" || name == "B" || name == "X" || name == "Y"; }

    float ButtonWidth(float size, const std::string& name) {
        return Round(name) ? size : name == "<>" ? size * 1.8f : Width(size * 0.56f, name) + size * 0.6f;
    }

    float Button(ImDrawList* dl, float x, float y, float size, const std::string& name) {
        float w = ButtonWidth(size, name);
        if (Round(name)) {
            ImU32 color = name == "A" ? IM_COL32(63, 155, 26, 255) : name == "B" ? IM_COL32(196, 43, 32, 255)
                        : name == "X" ? IM_COL32(31, 98, 184, 255) : IM_COL32(217, 154, 5, 255);
            ImVec2 c(x + size * 0.5f, y + size * 0.5f);
            dl->AddCircleFilled(c, size * 0.5f, Mix(color, IM_COL32_BLACK, 0.35f));
            dl->AddCircleFilled({c.x, c.y - size * 0.02f}, size * 0.46f, color);
            dl->AddCircleFilled({c.x, c.y - size * 0.16f}, size * 0.29f, IM_COL32(255, 255, 255, 45));
            Text(dl, c.x, c.y - size * 0.37f, size * 0.7f, IM_COL32_WHITE, name, Center);
            return w;
        }
        Rect(dl, {x, y, w, size}, {IM_COL32(110, 120, 126, 255), IM_COL32(74, 82, 87, 255), IM_COL32(48, 54, 58, 255)}, size * 0.26f);
        if (name == "<>") {
            Arrow(dl, x + w * 0.28f, y + size * 0.5f, size * 0.34f, false, IM_COL32_WHITE);
            Arrow(dl, x + w * 0.72f, y + size * 0.5f, size * 0.34f, true, IM_COL32_WHITE);
        } else {
            Text(dl, x + w * 0.5f, y + size * 0.2f, size * 0.56f, IM_COL32_WHITE, name, Center);
        }
        return w;
    }

    void Helmet(ImDrawList* dl, float cx, float cy, float size, ImU32 color) {
        float s = size / 120.0f, x = cx - size * 0.5f, y = cy - 54.0f * s;
        const auto p = [&](float px, float py) { return ImVec2(x + px * s, y + py * s); };
        const auto shape = [&] {
            dl->PathLineTo(p(60, 6));
            dl->PathBezierCubicCurveTo(p(92, 6), p(108, 28), p(108, 58));
            dl->PathLineTo(p(102, 86));
            dl->PathLineTo(p(82, 102));
            dl->PathLineTo(p(38, 102));
            dl->PathLineTo(p(18, 86));
            dl->PathLineTo(p(12, 58));
            dl->PathBezierCubicCurveTo(p(12, 28), p(28, 6), p(60, 6));
        };
        const auto visor = [&] {
            dl->PathLineTo(p(26, 46));
            dl->PathBezierQuadraticCurveTo(p(60, 32), p(94, 46));
            dl->PathLineTo(p(88, 72));
            dl->PathBezierQuadraticCurveTo(p(60, 82), p(32, 72));
        };
        float line = std::max(1.5f, 4.0f * s);
        shape(); dl->PathFillConvex(color);
        shape(); dl->PathStroke(kInk, ImDrawFlags_Closed, line);
        visor(); dl->PathFillConvex(IM_COL32(227, 165, 28, 255));
        visor(); dl->PathStroke(kInk, ImDrawFlags_Closed, line);
        dl->AddRectFilled(p(46, 86), p(74, 96), IM_COL32(45, 51, 48, 140));
    }

    void Animate(ImDrawList* dl, int start, float dx, float alpha) {
        for (int i = start; i < dl->VtxBuffer.Size; ++i) {
            auto& v = dl->VtxBuffer[i];
            v.pos.x += dx;
            ImU32 a = (v.col >> IM_COL32_A_SHIFT) & 0xFF;
            v.col = (v.col & ~IM_COL32_A_MASK) | ((ImU32)(a * alpha) << IM_COL32_A_SHIFT);
        }
    }
}
