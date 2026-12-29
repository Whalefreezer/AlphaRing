#define NOMINMAX
#include "Blades.h"

#include "render/imgui/ImGui.h"

#include <algorithm>
#include <cmath>

namespace MCC::Guide::Draw {
    namespace {
        using Side = std::function<float(float)>;        // x at a height, in pixels from the top
        using Shade = std::function<ImU32(float, float)>; // colour across (0 to 1) and down (0 to 1)

        ImU32 Mix(ImU32 a, ImU32 b, float t) {
            t = std::clamp(t, 0.0f, 1.0f);
            const auto part = [&](int shift) {
                float x = (float)((a >> shift) & 0xFF), y = (float)((b >> shift) & 0xFF);
                return (ImU32)(x + (y - x) * t + 0.5f) << shift;
            };
            return part(0) | part(8) | part(16) | part(24);
        }

        ImU32 Alpha(ImU32 color, float alpha) {
            return (color & ~IM_COL32_A_MASK) | ((ImU32)(std::clamp(alpha, 0.0f, 1.0f) * 255.0f) << IM_COL32_A_SHIFT);
        }

        float Lerp(float a, float b, float t) { return a + (b - a) * t; }
        float Smooth(float t) { t = std::clamp(t, 0.0f, 1.0f); return t * t * (3 - 2 * t); }

        // Fills between two curved sides with a grid of colours. `rows` are heights from `y`, rising.
        void Mesh(ImDrawList* dl, float y, float height, const std::vector<float>& rows, int columns, const Side& left,
                  const Side& right, const Shade& shade) {
            int lines = (int)rows.size();
            ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
            dl->PrimReserve((lines - 1) * columns * 6, lines * (columns + 1));
            auto first = dl->_VtxCurrentIdx;
            for (float at : rows) {
                float l = left(at), r = std::max(l, right(at));
                for (int c = 0; c <= columns; ++c) {
                    float t = (float)c / columns;
                    dl->PrimWriteVtx({l + (r - l) * t, y + at}, uv, shade(t, at / height));
                }
            }
            for (int i = 0; i + 1 < lines; ++i)
                for (int c = 0; c < columns; ++c) {
                    auto v = first + i * (columns + 1) + c;
                    for (int k : {0, 1, columns + 2, 0, columns + 2, columns + 1}) dl->PrimWriteIdx((ImDrawIdx)(v + k));
                }
        }

        std::vector<float> Even(float from, float to, int count) {
            std::vector<float> rows;
            for (int i = 0; i <= count; ++i) rows.push_back(from + (to - from) * i / count);
            return rows;
        }

        void Line(ImDrawList* dl, float y, const std::vector<float>& rows, const Side& side, ImU32 color, float thickness) {
            for (float at : rows) dl->PathLineTo({side(at), y + at});
            dl->PathStroke(color, 0, thickness);
        }

        // brushed silver, a little warmer at the foot
        ImU32 Silver(float v) {
            constexpr ImU32 kTop = IM_COL32(236, 239, 238, 255), kMiddle = IM_COL32(203, 208, 210, 255),
                            kFoot = IM_COL32(226, 221, 217, 255);
            return v < 0.55f ? Mix(kTop, kMiddle, v / 0.55f) : Mix(kMiddle, kFoot, (v - 0.55f) / 0.45f);
        }

        ImU32 Glow(const Skin& skin, float x, float v) {
            ImU32 color = v < 0.5f ? Mix(skin.top, skin.middle, v * 2) : Mix(skin.middle, skin.bottom, v * 2 - 1);
            float dx = x - 0.45f, dy = v - 0.58f;
            color = Mix(color, skin.glow, 0.85f * std::exp(-(dx * dx / 0.14f + dy * dy / 0.07f)));
            // broad, faint sweeps of light
            float sweep = std::sin(5.5f * (x * 0.9f + v * 1.1f) + 1.6f * std::sin(v * 2.6f + x));
            return Mix(color, IM_COL32_WHITE, 0.10f * std::max(0.0f, sweep) * std::max(0.0f, sweep));
        }
    }

    float Engraved(ImDrawList* dl, float x, float y, float size, const std::string& text, Align align, float width) {
        float d = std::max(1.0f, size * 0.045f);
        Text(dl, x + d, y + d, size, IM_COL32(0, 0, 0, 130), text, align, width);
        return Text(dl, x, y, size, IM_COL32(252, 253, 250, 255), text, align, width);
    }

    void Groove(ImDrawList* dl, float x0, float x1, float y, float unit) {
        float t = std::max(1.0f, 1.6f * unit), mid = x0 + (x1 - x0) * 0.8f; // fades out to the right
        const auto line = [&](float at, ImU32 color) {
            dl->AddRectFilled({x0, at}, {mid, at + t}, color);
            dl->AddRectFilledMultiColor({mid, at}, {x1, at + t}, color, Alpha(color, 0), Alpha(color, 0), color);
        };
        line(y, IM_COL32(0, 0, 0, 88));
        line(y + t, IM_COL32(255, 255, 255, 96));
    }

    void Plate(ImDrawList* dl, const Box& box, float radius, float unit, bool lit) {
        dl->AddRectFilled({box.x, box.y + 2 * unit}, {box.r(), box.b() + 3 * unit}, IM_COL32(0, 0, 0, 50), radius);
        if (lit) Rect(dl, box, {IM_COL32(255, 255, 255, 250), IM_COL32(246, 247, 243, 240), IM_COL32(222, 226, 218, 236)}, radius);
        else Rect(dl, box, {IM_COL32(255, 255, 255, 120), IM_COL32(255, 255, 255, 84), IM_COL32(255, 255, 255, 64)}, radius);
        dl->AddRect({box.x, box.y}, {box.r(), box.b()}, IM_COL32(0, 0, 0, 120), radius, 0, std::max(1.0f, 2 * unit));
    }

    Page DrawBlades(ImDrawList* dl, const Blades& b) {
        const Box& area = b.area;
        float u = b.unit, h = area.h, step = b.step * u, bow = h * 0.040f;
        int count = (int)b.tabs.size();
        const auto rows = Even(0, h, 64);
        const auto curve = [=](float y) { // 0 at the ends, 1 where the edge comes furthest in
            constexpr float kPeak = 0.47f;
            float v = y / h, d = v < kPeak ? (kPeak - v) / kPeak : (v - kPeak) / (1 - kPeak);
            return 1.0f - d * d;
        };

        // Where a blade is: on the left up to the open one, else on the right. Between the two as it turns.
        struct Place { float x, side, tab; }; // its outer edge on the left stack; 1: left, -1: right; its tab's top
        const auto place = [&](int i, int open) -> Place {
            if (i <= open) return {area.x + (b.left + i * b.step) * u - b.apart, 1, 0.150f + 0.028f * (open - i)};
            return {area.r() - (b.right + (count - i) * b.step) * u + b.apart, -1, 0.192f + 0.014f * (i - open - 1)};
        };
        std::vector<Place> at;
        for (int i = 0; i <= count; ++i) {
            Place from = place(i, b.before), to = place(i, b.open);
            at.push_back({Lerp(from.x, to.x, b.turn), Lerp(from.side, to.side, b.turn), Lerp(from.tab, to.tab, b.turn)});
        }
        const auto edge = [&](float x, float side) -> Side { return [=](float y) { return x + side * bow * curve(y); }; };

        // the silver beyond the blades
        const auto cap = [&](const Side& left, const Side& right, bool on_left) {
            Mesh(dl, area.y, h, rows, 4, left, right, [=](float t, float v) {
                float in = on_left ? t : 1 - t; // darker as it turns under the next blade
                return Mix(Silver(v), IM_COL32(128, 134, 136, 255), 0.55f * in * in * in);
            });
        };
        if (b.left > 0) cap([&](float) { return area.x; }, edge(at[0].x, at[0].side), true);

        float header = h * b.header, footer = h * b.footer;
        for (int i = 0; i < count; ++i) {
            const Skin& skin = *b.tabs[i].skin;
            bool on_left = at[i].side > 0;
            float x = at[i].x, side = at[i].side;
            Side outer = edge(on_left ? x : x + step, side), inner = edge(on_left ? x + step : x, side);
            const Side& left = on_left ? outer : inner;
            const Side& right = on_left ? inner : outer;

            // the page, up to the next blade
            Side page_left = edge(x + step, side), page_right = edge(at[i + 1].x, at[i + 1].side);
            if (at[i + 1].x - x - step > 1) {
                Mesh(dl, area.y, h, rows, 28, page_left, page_right, [&](float t, float v) { return Glow(skin, t, v); });
                // the bands, their corners rounded where they meet the page
                float r = 34 * u;
                const auto band = [&](float from, float to, bool top) {
                    const auto inset = [=](float y) {
                        float d = top ? y - (to - r) : (from + r) - y;
                        return d <= 0 ? 0.0f : r - std::sqrt(std::max(0.0f, r * r - d * d));
                    };
                    auto lines = Even(top ? from : from, top ? to - r : from + r, top ? 6 : 14);
                    auto more = Even(top ? to - r : from + r, to, top ? 14 : 6);
                    lines.insert(lines.end(), more.begin() + 1, more.end());
                    Side l = [=](float y) { return page_left(y) + inset(y); }, rr = [=](float y) { return page_right(y) - inset(y); };
                    Mesh(dl, area.y, h, lines, 12, l, rr, [&](float t, float v) {
                        float y = (v * h - from) / (to - from);
                        float light = 0.10f * std::exp(-(t - 0.35f) * (t - 0.35f) / 0.05f);
                        return Alpha(Mix(skin.band, IM_COL32_WHITE, light), top ? Lerp(0.78f, 0.62f, y) : Lerp(0.66f, 0.80f, y));
                    });
                    float y = top ? to : from, thin = std::max(1.0f, 1.6f * u), x0 = page_left(y) + r, x1 = page_right(y) - r;
                    if (x1 <= x0) return;
                    dl->AddLine({x0, area.y + y}, {x1, area.y + y}, IM_COL32(0, 0, 0, 90), thin);
                    dl->AddLine({x0, area.y + y + thin}, {x1, area.y + y + thin}, IM_COL32(255, 255, 255, top ? 80 : 60), thin);
                };
                band(0, header, true);
                band(h - footer, h, false);
            }

            // the blade: its tab's colour all the way down, and over that the silver of its back, cut away for the tab
            float lit = (i == b.open ? b.turn : 0) + (i == b.before ? 1 - b.turn : 0);
            lit = std::min(lit, 1.0f);
            float from = at[i].tab * h, corner = std::min(14 * u, step * 0.25f), s0 = h * 0.65f, s1 = h * 0.78f;
            float narrow = step * 0.05f, wide = step * 0.86f;
            Mesh(dl, area.y, h, rows, 4, left, right, [&](float t, float v) {
                ImU32 grey = Mix(IM_COL32(172, 178, 181, 255), IM_COL32(190, 194, 195, 255), v);
                float shine = std::max(0.0f, 1 - std::abs(v * h - from - 24 * u) / (70 * u)) * 0.35f;
                ImU32 color = Mix(Mix(grey, skin.tab, lit), IM_COL32_WHITE, shine);
                float in = on_left ? t : 1 - t;
                return Mix(color, IM_COL32_BLACK, 0.22f * in * in * in);
            });
            const auto depth = [=](float y) { // how far the silver reaches in from the outer edge
                if (y <= from) {
                    float d = y - (from - corner);
                    return d <= 0 ? wide : wide - corner + std::sqrt(std::max(0.0f, corner * corner - d * d));
                }
                if (y < from + corner) {
                    float d = from + corner - y;
                    return narrow + corner - std::sqrt(std::max(0.0f, corner * corner - d * d));
                }
                return Lerp(narrow, wide, Smooth((y - s0) / (s1 - s0)));
            };
            float into = on_left ? 1.0f : -1.0f;
            Side cut = [&, into](float y) { return outer(y) + into * depth(y); };
            auto cuts = Even(0, from - corner, 12);
            for (float y : Even(from - corner, from, 10)) cuts.push_back(y);
            for (float y : Even(from + 0.01f, from + corner, 10)) cuts.push_back(y);
            for (float y : Even(from + corner, s0, 20)) cuts.push_back(y);
            for (float y : Even(s0, s1, 20)) cuts.push_back(y);
            for (float y : Even(s1, h, 12)) cuts.push_back(y);
            Mesh(dl, area.y, h, cuts, 2, on_left ? outer : cut, on_left ? cut : outer, [&](float t, float v) {
                return Mix(Silver(v), IM_COL32_WHITE, 0.45f * (on_left ? t : 1 - t));
            });
            Line(dl, area.y, cuts, cut, Mix(IM_COL32(112, 118, 120, 255), Mix(skin.band, IM_COL32_BLACK, 0.1f), lit), std::max(1.0f, 2 * u));

            // its name, turned to read downward and leaning with the edge
            float size = step * 0.50f, middle = step * 0.50f;
            int start = dl->VtxBuffer.Size;
            Text(dl, 0, 0, size, Mix(IM_COL32(74, 80, 84, 255), IM_COL32(40, 46, 40, 255), lit), b.tabs[i].name);
            for (int v = start; v < dl->VtxBuffer.Size; ++v) {
                ImVec2 p = dl->VtxBuffer[v].pos;
                float y = from + corner + 10 * u + p.x;
                dl->VtxBuffer[v].pos = {left(y) + middle + size * 0.62f - p.y, area.y + y};
            }
        }
        if (b.right > 0) cap(edge(at[count].x, at[count].side), [&](float) { return area.r(); }, false);

        // each edge's dark seam, and the shade it throws on the blade or page beside it
        const auto seam = [&](const Side& side, float before, float after, float strength) {
            const auto shade = [&](float width, bool to_left) {
                if (width <= 0) return;
                Side far_side = [&, width](float y) { return side(y) + (to_left ? -width : width); };
                Mesh(dl, area.y, h, rows, 3, to_left ? far_side : side, to_left ? side : far_side, [&](float t, float) {
                    float near_side = to_left ? t : 1 - t;
                    return IM_COL32(0, 0, 0, (int)(strength * near_side * near_side));
                });
            };
            shade(before * u, true);
            shade(after * u, false);
            Line(dl, area.y, rows, side, IM_COL32(48, 52, 52, 220), std::max(1.0f, 2.4f * u));
        };
        for (int i = 0; i <= count; ++i) {
            bool on_left = at[i].side > 0;
            // an edge without silver beyond it throws its shade on the game
            seam(edge(at[i].x, at[i].side), on_left ? 12.0f : 26.0f, on_left ? 10.0f : 12.0f, 120);
            if (i == b.open || (i == b.before && b.turn < 1)) seam(edge(at[i].x + step, at[i].side), 10, 26, 120);
        }

        float x0 = at[b.open].x + step + bow + 26 * u, x1 = at[std::min(b.open + 1, count)].x - bow - 26 * u;
        return {{x0, area.y, x1 - x0, header},
                {x0, area.y + header + 18 * u, x1 - x0, h - header - footer - 36 * u},
                {x0, area.y + h - footer, x1 - x0, footer}};
    }
}
