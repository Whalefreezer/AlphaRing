#include "ImGui.h"

#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

#include <SDL.h>
#include <SDL_mixer.h>

#include "input/Input.h"
#include "global/Global.h"
#include "filesystem/Filesystem.h"

#include "../d3d11/D3d11.h"
#include "./game/mcc/CMCCContext.h"
#include "./game/halo3/CHalo3Context.h"
#include "mcc/guide/Guide.h"
#include "./game/xbox/assets/segoeui_ttf.h"

#include "mcc/mcc.h"
#include "mcc/CGameGlobal.h"
#include "mcc/settings/MenuSettings.h"
#include "mcc/spawn/Spawn.h"
#include "mcc/splitscreen/Splitscreen.h"

static ICContext* pages[7] {
        nullptr,
        nullptr,
        g_pHalo3Context,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
};

namespace AlphaRing::Render::ImGui {
    static ImFont* s_menu_font;

    ImFont* MenuFont() { return s_menu_font; }

    void ToggleXboxMenu() { MCC::Guide::ToggleSeats(); }

    void ToggleAdvancedMenu(bool showMouse) {
        MCC::Guide::CloseAll();
        auto global = AlphaRing::Global::Global();
        global->show_imgui = !global->show_imgui;
        if (showMouse)
            global->show_imgui_mouse = global->show_imgui;
    }

    bool Initialize() {
        ::ImGui::CreateContext();
        ImGui_ImplWin32_Init(Graphics()->hwnd);
        ImGui_ImplDX11_Init(Graphics()->pDevice, Graphics()->pContext);
        ::ImGui::StyleColorsDark();

        ImGuiIO &io = ::ImGui::GetIO();

        // config
        io.MouseDrawCursor = true;
        io.ConfigFlags = ImGuiConfigFlags_NoMouseCursorChange;

        // ini
        io.IniFilename = "./alpha_ring/imgui.ini";
        ::ImGui::LoadIniSettingsFromDisk("../../../alpha_ring/imgui.ini");

        const float scale = GetDpiForWindow(Graphics()->hwnd) * 1.0f / 96.0f;

        auto font_path = R"(C:\Windows\Fonts\msyh.ttc)";

        io.Fonts->Clear();
        if (AlphaRing::Filesystem::Exist(font_path)) {
            io.Fonts->AddFontFromFileTTF(font_path, 16.0f * scale, nullptr, io.Fonts->GetGlyphRangesChineseFull());
        } else {
            ImFontConfig config;
            config.SizePixels = 16.0f * scale;
            io.Fonts->AddFontDefault(&config);
        }

        // The guide's and the players' spawn menus' font: read from the couch, so large. Bundled with the mod so it
        // doesn't depend on the OS having Segoe UI installed.
        static const char* segoe_path = "../../../alpha_ring/segoeui.ttf";
        if (!AlphaRing::Filesystem::Exist(segoe_path)) {
            AlphaRing::Filesystem::Save(segoe_path, reinterpret_cast<const char*>(segoeui_ttf), segoeui_ttf_len);
        }
        if (AlphaRing::Filesystem::Exist(segoe_path))
            s_menu_font = io.Fonts->AddFontFromFileTTF(segoe_path, 40.0f * scale);
        if (!s_menu_font) {
            ImFontConfig cfg;
            cfg.SizePixels = 40.0f * scale;
            s_menu_font = io.Fonts->AddFontDefault(&cfg);
        }

        ::ImGui::GetStyle().ScaleAllSizes(scale);

        // SDL audio subsystem for Xbox menu sounds
        SDL_Init(SDL_INIT_AUDIO);
        Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048);

        MCC::Guide::Initialize();

        return true;
    }

    void Render() {
        // and once the game draws (a console opened late in startup)
        static bool s_console_checked = false;
        if (!s_console_checked) {
            s_console_checked = true;
            AlphaRing::Log::DropConsole("first frame");
        }

        MCC::Splitscreen::HotJoinPoll();
        AlphaRing::Input::Update();

        // The advanced menu just closed, by any of its toggles or its Close item.
        static bool s_advancedWasShown = false;
        bool advancedShown = AlphaRing::Global::Global()->show_imgui;
        if (s_advancedWasShown && !advancedShown)
            AlphaRing::MenuSettings::SaveAll();
        s_advancedWasShown = advancedShown;
        bool overlay = AlphaRing::Global::Global()->show_imgui;
        // the guide (mcc/guide) and the players' spawn menus (mcc/spawn) are also drawn without it
        if (!overlay && !MCC::Guide::Visible() && !MCC::Spawn::AnyPlayerMenuOpen())
            return;

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ::ImGui::NewFrame();

        bool inGame = MCC::IsInGame();
        auto pGameGlobal = GameGlobal();

        if (!AlphaRing::Global::Global()->show_imgui_mouse || !overlay)
            ::ImGui::SetMouseCursor(ImGuiMouseCursor_None);

        if (AlphaRing::Global::Global()->show_imgui) {
            g_pMCCContext->render();

            if (inGame && pGameGlobal != nullptr) {
                // Bounds check: pages array has 7 elements (indices 0-6)
                if (pGameGlobal->current_game > 0 && pGameGlobal->current_game < 7)
                {
                    auto context = pages[pGameGlobal->current_game];
                    if (context != nullptr)
                        context->render();
                }
            }

            if (::ImGui::BeginMainMenuBar()) {
                if (inGame)
                    ::ImGui::Separator();
                ::ImGui::Text("%.1f fps", ::ImGui::GetIO().Framerate);
                ::ImGui::EndMainMenuBar();
            }
        }

        MCC::Spawn::RenderPlayerMenus();
        MCC::Guide::Render();

        ::ImGui::Render();
        Graphics()->SetRenderTargetView();
        ImGui_ImplDX11_RenderDrawData(::ImGui::GetDrawData());
    }
}