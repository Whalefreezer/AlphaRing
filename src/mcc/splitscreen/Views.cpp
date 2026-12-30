#include "Views.h"

#include "LeftRight.h"
#include "Splitscreen.h"
#include "mcc/CGameGlobal.h"

#include "imgui.h"

namespace MCC::Splitscreen {
    // Stacked halves for two players; for three, player 1 on the top half and players 2 and 3 on the bottom
    // quarters; quarters for four. The Left/Right split puts player 1 on the left half and the others on the right
    // half (stacked for three).
    ImVec4 ViewRect(int player, int count, float width, float height, bool left_right) {
        if (count > 4) {
            float w = width / kGridColumns, h = height / kGridColumns;
            return {w * (player % kGridColumns), h * (player / kGridColumns), w, h};
        }
        float w = width * 0.5f, h = height * 0.5f;
        if (count <= 1) return {0, 0, width, height};
        if (left_right && count <= 3) {
            if (player == 0 || count == 2) return {w * player, 0, w, height};
            return {w, h * (player - 1), w, h};
        }
        if (count == 2 || (count == 3 && player == 0)) return {0, h * player, width, h};
        if (count == 3) return {w * (player - 1), h, w, h};
        return {w * (player % 2), h * (player / 2), w, h};
    }

    ImVec4 PlayerViewRect(int player, int count) {
        auto p_global = GameGlobal();
        int game = p_global ? p_global->current_game : -1;
        // three players in Halo CE Anniversary's quarters: laid out as four
        int layout = count == 3 && AnniversaryQuartersShown(game) ? 4 : count;
        ImVec2 display = ImGui::GetIO().DisplaySize;
        return ViewRect(player, layout, display.x, display.y, LeftRight::OnScreen(game, count));
    }
}
