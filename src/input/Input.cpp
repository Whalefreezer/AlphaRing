#include "Input.h"
#include "MenuConfig.h"

#include "common.h"
#include "MinHook.h"

#include <atomic>

#include "imgui.h"
#include "global/Global.h"
#include "render/imgui/ImGui.h"
#include "mcc/guide/Guide.h"
#include "mcc/splitscreen/Seats.h"
#include "mcc/Startup.h"
#include "SteamPads.h"
#include "TestPads.h"

static HMODULE hModule;
static DWORD (WINAPI* g_pXInputGetState)(_In_ DWORD dwUserIndex, _Out_ XINPUT_STATE* pState) WIN_NOEXCEPT;
static DWORD (WINAPI* g_pXInputSetState)(_In_ DWORD dwUserIndex, _In_ XINPUT_VIBRATION* pVibration) WIN_NOEXCEPT;

using MCC::Splitscreen::kMaxPads;

// Where every controller's state comes from: XInput for its four, Steam's devices for the rest.
static DWORD ReadPad(DWORD pad, XINPUT_STATE* state) {
#ifdef ALPHARING_TEST
    if (AlphaRing::Input::TestPads::Plays()) return AlphaRing::Input::TestPads::Read(pad, state);
#endif
    if (pad < XUSER_MAX_COUNT) return g_pXInputGetState ? g_pXInputGetState(pad, state) : ERROR_DEVICE_NOT_CONNECTED;
    return AlphaRing::Input::SteamPads::Read((int)pad, state) ? ERROR_SUCCESS : ERROR_DEVICE_NOT_CONNECTED;
}

// MCC's own reads (ordinal 2 of XINPUT1_3, what it imports); AlphaRing's go through the trampoline.
static DWORD WINAPI XInputGetStateDetour(DWORD dwUserIndex, XINPUT_STATE* pState) {
    if (!pState || dwUserIndex >= XUSER_MAX_COUNT) return g_pXInputGetState(dwUserIndex, pState);
    DWORD result = ReadPad(dwUserIndex, pState);
    if (result != ERROR_SUCCESS) return result;
    AlphaRing::Input::HoldBackCombo(dwUserIndex, pState->Gamepad);
    if (AlphaRing::Input::PadTakenByMenu(dwUserIndex, pState->Gamepad))
        ZeroMemory(&pState->Gamepad, sizeof(pState->Gamepad));
    MCC::Startup::Press(pState->Gamepad);

    // A reader may skip a packet number it has seen: what it's given can change while the controller's own state
    // doesn't (a menu closing, a Start held back), so the number moves then too.
    static SRWLOCK s_lock = SRWLOCK_INIT;
    static XINPUT_STATE s_last[XUSER_MAX_COUNT] = {}; // the controller's own packet number, and what was given for it
    static DWORD s_extra[XUSER_MAX_COUNT] = {};
    AcquireSRWLockExclusive(&s_lock);
    auto& last = s_last[dwUserIndex];
    if (last.dwPacketNumber == pState->dwPacketNumber && memcmp(&last.Gamepad, &pState->Gamepad, sizeof(last.Gamepad)) != 0)
        ++s_extra[dwUserIndex];
    last = *pState;
    pState->dwPacketNumber += s_extra[dwUserIndex];
    ReleaseSRWLockExclusive(&s_lock);
    return result;
}

namespace AlphaRing::Input {
    bool XboxMenuOpen() { return MCC::Guide::SeatsOpen(); }

    static std::atomic<unsigned> g_menu_pads{0}; // pads the guide had, still holding what they pressed there

    // Start opens MCC's own menus the moment it's down, and it lands before the stick click of the menu combo. So a
    // Start that may become a combo is kept back for a moment: a combo keeps all of it, a tap is handed on as it's let
    // go, and a Start held on its own goes through late.
    void HoldBackCombo(DWORD pad, XINPUT_GAMEPAD& gamepad) {
        constexpr WORD kStart = XINPUT_GAMEPAD_START;
        constexpr ULONGLONG kWait = 250, kTap = 90;
        enum Phase { Idle, Waiting, Tapped, Passing, Combo };
        static SRWLOCK s_lock = SRWLOCK_INIT;
        static struct { Phase phase; ULONGLONG at; } s_pads[kMaxPads] = {};
        if (pad >= kMaxPads) return;

        WORD combos = 0;
        bool complete = false;
        for (WORD mask : {g_menuConfig.controllerComboMask, g_menuConfig.debugComboMask}) {
            if (!(mask & kStart) || mask == kStart) continue;
            combos |= mask;
            complete = complete || (gamepad.wButtons & mask) == mask;
        }
        if (!combos) return;

        auto now = GetTickCount64();
        bool start = gamepad.wButtons & kStart;
        AcquireSRWLockExclusive(&s_lock);
        auto& state = s_pads[pad];
        // a Start the guide acted on (closing it) is the guide's too
        bool taken = MCC::Guide::HasPad(pad) || (g_menu_pads & (1u << pad));
        if ((complete && state.phase != Passing) || (taken && start)) {
            state.phase = Combo;
        } else if (state.phase == Combo) {
            if (!(gamepad.wButtons & combos)) state.phase = Idle;
        } else if (start && (state.phase == Idle || state.phase == Tapped)) {
            state = {Waiting, now};
        } else if (state.phase == Waiting) {
            if (!start) state = {Tapped, now};
            else if (now - state.at > kWait) state.phase = Passing;
        } else if ((state.phase == Passing && !start) || (state.phase == Tapped && now - state.at > kTap)) {
            state.phase = Idle;
        }
        if (state.phase == Combo) gamepad.wButtons &= ~combos;
        else if (state.phase == Waiting) gamepad.wButtons &= ~kStart;
        else if (state.phase == Tapped) gamepad.wButtons |= kStart;
        ReleaseSRWLockExclusive(&s_lock);
    }


    bool PadTakenByMenu(DWORD pad, const XINPUT_GAMEPAD& gamepad) {
        if (pad >= kMaxPads) return false;
        unsigned bit = 1u << pad;
        if (MCC::Guide::HasPad(pad)) {
            g_menu_pads |= bit;
            return true;
        }
        if (!(g_menu_pads & bit)) return false;
        if (gamepad.wButtons != 0 || gamepad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD ||
            gamepad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD)
            return true;
        g_menu_pads &= ~bit;
        return false;
    }

    bool Init() {
        if ((hModule = GetModuleHandleA("XINPUT1_3.dll")) ||
            (hModule = GetModuleHandleA("XINPUT1_4.dll")) ||
            (hModule = GetModuleHandleA("XINPUT9_1_0.dll"))) {
            g_pXInputGetState = (decltype(g_pXInputGetState))GetProcAddress(hModule, "XInputGetState");
            g_pXInputSetState = (decltype(g_pXInputSetState))GetProcAddress(hModule, "XInputSetState");
        }

        assertm(hModule != nullptr, "failed to find xinput module");

        auto xInputAddr = (LPVOID)GetProcAddress(hModule, "XInputGetState");
        MH_STATUS mhStatus = MH_Initialize();
        if (mhStatus == MH_OK || mhStatus == MH_ERROR_ALREADY_INITIALIZED) {
            if (MH_CreateHook(xInputAddr, &XInputGetStateDetour,
                              reinterpret_cast<LPVOID*>(&g_pXInputGetState)) == MH_OK) {
                MH_EnableHook(xInputAddr);
            }
        }

        SteamPads::Start();

        g_menuConfig = MenuConfig::load();

        return true;
    }

    bool Shutdown() {
        return true;
    }

    // XInputGetState on a disconnected slot triggers device enumeration and can
    // stall for milliseconds, so GetXInputGetState refuses to poll empty slots.
    // Empty slots are re-probed one per 500ms (round-robin) so a single frame
    // never eats more than one slow probe; WM_DEVICECHANGE (see Window.cpp)
    // triggers an immediate full rescan so hot-plug is picked up at once, and
    // a failed poll of a connected slot drops it from the mask on the spot.
    // The probes go through ReadPad to the hook's trampoline (the real
    // function, not XInputGetStateDetour), as the wrapper consults this mask.
    // Present (Input::Update) and the game's input (get_key_state) both poll
    // pads, so the cache below is kept under one lock - held only to read and
    // update it, never across a probe (an empty slot's can take milliseconds).
    // g_seen counts each slot's successful reads (probes and polls): a failed
    // poll that started before a newer success doesn't drop the slot.
    static SRWLOCK g_pad_lock = SRWLOCK_INIT;
    static DWORD g_connected_mask = 0;
    static ULONGLONG g_last_probe = 0;
    static DWORD g_next_probe_slot = 0;
    static DWORD g_seen[XUSER_MAX_COUNT] = {};
    static bool g_probing = false; // one probe batch at a time; callers meanwhile use the cached mask
    static volatile LONG g_rescan_requested = 1;  // full sweep on first use

    void RequestPadRescan() {
        InterlockedExchange(&g_rescan_requested, 1);
    }

    static DWORD ConnectedPadMask() {
        if (!g_pXInputGetState) return 0;

        DWORD probe = 0; // the slots to probe: all four on a rescan, else one empty slot every 500 ms
        DWORD seen[XUSER_MAX_COUNT]; // each slot's success count as the probes begin
        AcquireSRWLockExclusive(&g_pad_lock);
        auto now = GetTickCount64();
        if (g_probing) {
            // a rescan asked for now stays pending for the next caller
        } else if (InterlockedExchange(&g_rescan_requested, 0)) {
            probe = 0xF;
            g_last_probe = now;
        } else if (now - g_last_probe >= 500) {
            g_last_probe = now;
            for (DWORD n = 0; n < XUSER_MAX_COUNT; ++n) {
                DWORD i = (g_next_probe_slot + n) % XUSER_MAX_COUNT;
                if (g_connected_mask & (1u << i))
                    continue;
                probe = 1u << i;
                g_next_probe_slot = (i + 1) % XUSER_MAX_COUNT;
                break;
            }
        }
        g_probing = g_probing || probe != 0;
        memcpy(seen, g_seen, sizeof(seen));
        DWORD mask = g_connected_mask;
        ReleaseSRWLockExclusive(&g_pad_lock);
        if (!probe) return mask;

        DWORD found = 0;
        for (DWORD i = 0; i < XUSER_MAX_COUNT; ++i) {
            XINPUT_STATE state;
            if ((probe & (1u << i)) && ReadPad(i, &state) == ERROR_SUCCESS)
                found |= 1u << i;
        }
        AcquireSRWLockExclusive(&g_pad_lock);
        for (DWORD i = 0; i < XUSER_MAX_COUNT; ++i) {
            DWORD bit = 1u << i;
            if (!(probe & bit)) continue;
            if (found & bit) {
                g_connected_mask |= bit;
                ++g_seen[i];
            } else if (g_seen[i] == seen[i]) { // not read successfully since the probes began
                g_connected_mask &= ~bit;
            }
        }
        g_probing = false;
        mask = g_connected_mask;
        ReleaseSRWLockExclusive(&g_pad_lock);
        return mask;
    }

    bool GetXInputGetState(DWORD dwUserIndex, XINPUT_STATE* pState) {
        if (!g_pXInputGetState || !pState) return false;
        memset(pState, 0, sizeof(XINPUT_STATE));
        if (dwUserIndex >= XUSER_MAX_COUNT) return ReadPad(dwUserIndex, pState) == ERROR_SUCCESS; // no such stall there
        if (!(ConnectedPadMask() & (1u << dwUserIndex)))
            return false;
        AcquireSRWLockShared(&g_pad_lock);
        DWORD seen = g_seen[dwUserIndex];
        ReleaseSRWLockShared(&g_pad_lock);
        if (ReadPad(dwUserIndex, pState) != ERROR_SUCCESS) {
            AcquireSRWLockExclusive(&g_pad_lock);
            if (g_seen[dwUserIndex] == seen) // no newer success while this poll ran
                g_connected_mask &= ~(1u << dwUserIndex);
            ReleaseSRWLockExclusive(&g_pad_lock);
            memset(pState, 0, sizeof(XINPUT_STATE));
            return false;
        }
        AcquireSRWLockExclusive(&g_pad_lock);
        ++g_seen[dwUserIndex];
        g_connected_mask |= 1u << dwUserIndex; // read just now, whatever an older failure cleared
        ReleaseSRWLockExclusive(&g_pad_lock);
        return true;
    }

    void SetState(DWORD dwUserIndex, XINPUT_VIBRATION *pVibration) {
#ifdef ALPHARING_TEST
        if (auto test = TestPads::Get()) {
            if (dwUserIndex < kMaxPads) test->rumble[dwUserIndex] = *pVibration;
            if (TestPads::Plays()) return;
        }
#endif
        if (dwUserIndex >= XUSER_MAX_COUNT) SteamPads::Vibrate((int)dwUserIndex, *pVibration);
        else if (g_pXInputSetState) g_pXInputSetState(dwUserIndex, pVibration);
    }

    bool Update() {
        static bool b_pressed    = false;

        // every controller's combos and moves, in the guide's menus
        MCC::Guide::Update();

        // configurable debug UI keyboard key; not while typing in a debug UI
        // text field, where Window.cpp lets the key through to type instead
        static bool debugKeyWasDown = false;
        int debugKey = g_menuConfig.debugKeyboardVKey;
        bool debugKeyIsDown = (GetAsyncKeyState(debugKey) & 0x8000) != 0;
        bool typing = AlphaRing::Global::Global()->show_imgui && ImGui::GetIO().WantTextInput;
        if (debugKeyIsDown && !debugKeyWasDown && !typing)
            AlphaRing::Render::ImGui::ToggleAdvancedMenu(true);
        debugKeyWasDown = debugKeyIsDown;
        
        // thumbstick mouse control for debug UI
        if (AlphaRing::Global::Global()->show_imgui) {
            XINPUT_STATE state{};
            GetXInputGetState(0, &state);
            WORD buttons = state.Gamepad.wButtons;
            const auto f_speed = [](SHORT x, SHORT y) -> ImVec2 {
                const auto speed = 5.0f;
                const auto f_normalize = [](SHORT sThumb) -> float {
                    const auto deadZone = XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE;
                    return (abs(sThumb) > deadZone) ? (sThumb / 32767.0f) : 0.0f;
                };
                return {f_normalize(x) * speed, -f_normalize(y) * speed};
            };

            ImGuiIO& io = ImGui::GetIO();

            if (buttons & XINPUT_GAMEPAD_RIGHT_SHOULDER) {
                if (!b_pressed) {
                    io.MouseDown[0] = true;
                    b_pressed = true;
                }
            } else if (b_pressed) {
                io.MouseDown[0] = false;
                b_pressed = false;
            }

            io.MousePos += f_speed(state.Gamepad.sThumbRX, state.Gamepad.sThumbRY);
        }

        return true;
    }
}
