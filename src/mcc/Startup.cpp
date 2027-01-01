#include "Startup.h"

#include <offset_mcc.h>

#include <atomic>
#include <intrin.h>

#include "hook/Hook.h"
#include "input/Input.h"
#include "render/d3d11/Graphics.h"

// MCC's menus are in one state at a time. From launch: 7, the logo videos, unless Unreal's own movie player has shown them
// while MCC loaded; 4, "press start"; 3, the main menu. All of this runs on MCC's main thread.
namespace MCC::Startup {
    enum State { MainMenu = 3, PressStart = 4, BootMovies = 7 };

    static std::atomic<bool> s_skip{true};
    bool SkipChosen() { return s_skip; }
    void ChooseSkip(bool on) { s_skip = on; }

    static void** s_states;
    static bool (__fastcall* s_is)(void* states, int state);
    static void (__fastcall* s_movies_done)();
    static void (__fastcall* s_load_movies)(void* player);

    static char** s_sign_in;
    static constexpr int kSigningIn = 0x1E4; // bool: a press was taken, and MCC signs the player in
    static constexpr int kPlayerOne = 0xE0;  // int: 0, nobody yet

    static bool s_over = false; // the main menu was reached: nothing more is done until the next launch
    static bool s_down = false; // the title screen's button, now

    static void __fastcall LoadMovies(void* player) {
        if (!s_skip) s_load_movies(player);
    }

    static void PressEnter() { // without a controller: "press Enter to start"
        constexpr LPARAM kEnter = 1 | 0x1C << 16;
        PostMessageW(Graphics()->hwnd, WM_KEYDOWN, VK_RETURN, kEnter);
        PostMessageW(Graphics()->hwnd, WM_KEYUP, VK_RETURN, kEnter | 0xC0000000);
    }

    // The title screen doesn't listen from its first moment, so the button is pressed again until MCC has taken it, but not
    // for long: whatever keeps it from that is for the person to see and answer.
    static void AnswerTitle() {
        constexpr ULONGLONG kEvery = 200, kHeld = 100, kLongest = 3000;
        static ULONGLONG s_since = 0;
        static bool s_answered = false;
        static int s_presses = 0;
        if (s_answered) return;
        auto now = GetTickCount64();
        if (!s_since) s_since = now;
        bool taken = (*s_sign_in)[kSigningIn] || *(int*)(*s_sign_in + kPlayerOne);
        if (taken || now - s_since > kLongest) {
            s_answered = true;
            s_down = false;
            if (taken) LOG_INFO("[Startup] title screen: answered after {} ms", now - s_since);
            else LOG_WARNING("[Startup] title screen: no answer to {} presses, left for the players", s_presses);
            return;
        }
        bool down = (now - s_since) % kEvery < kHeld;
        if (down && !s_down) {
            ++s_presses;
            XINPUT_STATE state;
            bool controller = false;
            for (DWORD pad = 0; pad < XUSER_MAX_COUNT; ++pad)
                controller = controller || AlphaRing::Input::GetXInputGetState(pad, &state);
            if (!controller) PressEnter();
        }
        s_down = down; // read by whichever controllers there are
    }

    void Tick() {
        if (s_over || !s_states || !*s_states || !*s_sign_in) return;
        bool title = s_is(*s_states, PressStart);
        if (!title) s_down = false;
        static bool s_ended = false;
        if (s_is(*s_states, MainMenu)) {
            s_over = true;
            LOG_INFO("[Startup] main menu");
        } else if (!s_skip) {
            return;
        } else if (title) {
            AnswerTitle();
        } else if (!s_ended && s_is(*s_states, BootMovies)) {
            s_ended = true;
            s_movies_done(); // as MCC does when the last one ends
            LOG_INFO("[Startup] logo videos skipped");
        }
    }

    void Press(XINPUT_GAMEPAD& gamepad) {
        if (s_down) gamepad.wButtons |= XINPUT_GAMEPAD_A;
    }

    // As halo1.dll loads, it has dbghelp look up the symbols of everything in the process, for its own crash reports. Wine's
    // then reads and checksums Steam's Linux libraries, which took a second of every start and finds nothing of use. Halo
    // CE is told it's done; anyone else who asks, like MCC's crash handler, gets the real thing.
    static BOOL (WINAPI* s_sym_initialize)(HANDLE process, PCSTR path, BOOL all_modules);

    static BOOL WINAPI SymInitializeDetour(HANDLE process, PCSTR path, BOOL all_modules) {
        HMODULE caller = nullptr;
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)_ReturnAddress(), &caller);
        if (caller && caller == GetModuleHandleA("halo1.dll")) {
            LOG_INFO("[Startup] Halo CE's symbol lookup skipped");
            return TRUE;
        }
        return s_sym_initialize(process, path, all_modules);
    }

    void Initialize() {
        if (AlphaRing::Hook::IsWine() && LoadLibraryA("dbghelp.dll"))
            AlphaRing::Hook::Detour("dbghelp.dll", {AlphaRing::Hook::DetourFunction{"SymInitialize", (void**)&s_sym_initialize, (void*)SymInitializeDetour}});

        if (AlphaRing::Hook::IsWS()) return; // known in the Steam build only
        AlphaRing::Hook::Offset({
            {OFFSET_MCC_PV_MENU_STATES, OFFSET_MCC_PV_MENU_STATES, (void**)&s_states},
            {OFFSET_MCC_PV_SIGN_IN, OFFSET_MCC_PV_SIGN_IN, (void**)&s_sign_in},
            {OFFSET_MCC_PF_MENU_STATE_IS, OFFSET_MCC_PF_MENU_STATE_IS, (void**)&s_is},
            {OFFSET_MCC_PF_BOOT_MOVIES_DONE, OFFSET_MCC_PF_BOOT_MOVIES_DONE, (void**)&s_movies_done},
        });
        if (!s_states || !s_sign_in || !s_is || !s_movies_done || !OFFSET_MCC_PF_STARTUP_MOVIES.found()) {
            s_states = nullptr;
            LOG_WARNING("[Startup] this MCC build isn't known well enough to skip its start");
            return;
        }
        AlphaRing::Hook::Detour({{OFFSET_MCC_PF_STARTUP_MOVIES, OFFSET_MCC_PF_STARTUP_MOVIES, (void*)LoadMovies, (void**)&s_load_movies}});
    }
}
