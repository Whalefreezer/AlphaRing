#pragma once

struct ImFont;

namespace AlphaRing::Render::ImGui {
    bool Initialize();

    void Render();

    // The Players screen (F4, mcc/guide) and the advanced menu (F1) are never
    // open together: opening one closes the other.
    void ToggleXboxMenu();
    void ToggleAdvancedMenu(bool showMouse);

    // The players' spawn menus' font (mcc/spawn): the dashboard's face, drawn large.
    ImFont* MenuFont();
}
