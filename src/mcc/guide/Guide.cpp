#define NOMINMAX
#include "Guide.h"

#include "Draw.h"
#include "PlayerRows.h"

#include "common.h"

#include "global/Global.h"
#include "input/Input.h"
#include "input/MenuConfig.h"
#include "mcc/CGameGlobal.h"
#include "mcc/CGameManager.h"
#include "mcc/CGamepadMapping.h"
#include "mcc/mcc.h"
#include "mcc/settings/MenuSettings.h"
#include "mcc/splitscreen/LeftRight.h"
#include "mcc/splitscreen/Splitscreen.h"
#include "mcc/splitscreen/Views.h"
#include "render/imgui/ImGui.h"
#include "render/imgui/game/xbox/assets/close_wav.h"
#include "render/imgui/game/xbox/assets/colors.h"
#include "render/imgui/game/xbox/assets/denied_wav.h"
#include "render/imgui/game/xbox/assets/nav_page_wav.h"
#include "render/imgui/game/xbox/assets/nav_wav.h"
#include "render/imgui/game/xbox/assets/open_wav.h"
#include "render/imgui/game/xbox/assets/select_wav.h"

#include <SDL.h>
#include <SDL_mixer.h>

#include <algorithm>
#include <atomic>
#include <mutex>

namespace MCC::Guide {
    namespace Settings = AlphaRing::MenuSettings;
    namespace Split = MCC::Splitscreen;
    using Draw::Box;
    using Split::kMaxPads;
    using Split::kMaxSeats;

    // ---------------------------------------------------------------- sounds

    enum Sound { SndOpen, SndClose, SndMove, SndPage, SndSelect, SndDenied, kSounds };
    static Mix_Chunk* s_sounds[kSounds];

    static void Play(Sound sound) { Mix_PlayChannel(-1, s_sounds[sound], 0); }

    void Initialize() {
        const auto load = [](const void* data, int size) { return Mix_LoadWAV_RW(SDL_RWFromConstMem(data, size), 1); };
        s_sounds[SndOpen] = load(open_wav, open_wav_len);
        s_sounds[SndClose] = load(close_wav, close_wav_len);
        s_sounds[SndMove] = load(nav_wav, nav_wav_len);
        s_sounds[SndPage] = load(nav_page_wav, nav_page_wav_len);
        s_sounds[SndSelect] = load(select_wav, select_wav_len);
        s_sounds[SndDenied] = load(denied_wav, denied_wav_len);
    }

    // ---------------------------------------------------------------- the controllers, and the keyboard as one more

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
    static constexpr int kKeyboard = kMaxPads;
    static Pad s_pads[kMaxPads + 1];

    static void Feed(Pad& pad, WORD buttons, int x, int y, ULONGLONG now) {
        pad.pressed = buttons & ~pad.held;
        pad.released = pad.held & ~buttons;
        pad.held = buttons;
        pad.push = x != pad.rx.dir ? x : 0;
        pad.x = pad.rx.Step(x, now);
        pad.y = pad.ry.Step(y, now);
    }

    static void ReadPads(ULONGLONG now) {
        constexpr int kStick = 20000;
        for (int i = 0; i < kMaxPads; ++i) {
            auto& pad = s_pads[i];
            XINPUT_STATE state{};
            bool connected = AlphaRing::Input::GetXInputGetState(i, &state);
            pad.arrived = connected && !pad.connected;
            pad.connected = connected;
            if (connected) pad.lost_at = now;
            const auto& g = state.Gamepad;
            int x = (g.wButtons & XINPUT_GAMEPAD_DPAD_LEFT) || g.sThumbLX < -kStick ? -1
                  : (g.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT) || g.sThumbLX > kStick ? 1 : 0;
            int y = (g.wButtons & XINPUT_GAMEPAD_DPAD_UP) || g.sThumbLY > kStick ? -1
                  : (g.wButtons & XINPUT_GAMEPAD_DPAD_DOWN) || g.sThumbLY < -kStick ? 1 : 0;
            Feed(pad, g.wButtons, x, y, now);
            if (pad.arrived) pad.pressed = 0; // held as it came
        }
    }

    static void ReadKeyboard(ULONGLONG now, bool open) {
        static const struct { int key; WORD button; } kKeys[] = {
            {VK_RETURN, XINPUT_GAMEPAD_A}, {VK_ESCAPE, XINPUT_GAMEPAD_B}, {VK_DELETE, XINPUT_GAMEPAD_X},
            {'Y', XINPUT_GAMEPAD_Y}, {VK_PRIOR, XINPUT_GAMEPAD_LEFT_SHOULDER}, {VK_NEXT, XINPUT_GAMEPAD_RIGHT_SHOULDER},
            {VK_TAB, XINPUT_GAMEPAD_RIGHT_SHOULDER}};
        const auto down = [](int key) { return (GetAsyncKeyState(key) & 0x8000) != 0; };
        auto& pad = s_pads[kKeyboard];
        static bool s_was_open = false;
        WORD buttons = 0;
        int x = 0, y = 0;
        if (open) {
            for (auto& k : kKeys) if (down(k.key)) buttons |= k.button;
            x = down(VK_LEFT) || down('A') ? -1 : down(VK_RIGHT) || down('D') ? 1 : 0;
            y = down(VK_UP) || down('W') ? -1 : down(VK_DOWN) || down('S') ? 1 : 0;
        }
        Feed(pad, buttons, x, y, now);
        if (open && !s_was_open) pad.pressed = 0, pad.x = pad.y = pad.push = 0;
        s_was_open = open;
    }

    static int SeatOfPad(int pad) { return pad == kKeyboard ? 0 : Split::SeatOf(pad); }

    static bool Combo(const Pad& pad, WORD mask) {
        return mask && (pad.held & mask) == mask && (pad.pressed & mask);
    }

    // ---------------------------------------------------------------- state

    enum Page { PagePlayers, PageScreen, PageControls, PageAdvanced, kPages };

    // What a player is doing with their own settings: on their seat, or in the blade in their view.
    struct Personal {
        bool open = false;
        ULONGLONG opened = 0;
        int tab = TabSettings;
        int row = 0;
        int warned = 0;          // the direction pushed that would empty the team; pushing it again goes ahead
        ULONGLONG warned_at = 0;
        ULONGLONG hold = 0;      // since when the leave button is held
        ULONGLONG flash = 0;     // last press: their seat lights up
    };

    static Personal s_personal[kMaxSeats];
    static bool s_open = false;
    static ULONGLONG s_opened = 0, s_turned = 0; // the screen opened, a blade was turned to
    static int s_turn_dir = 1;
    static int s_page = PagePlayers, s_row = 0;
    static std::string s_notice; // why something was refused
    static ULONGLONG s_notice_at = 0;

    // for the other threads
    static std::atomic<bool> s_seats_open{false};
    static std::atomic<unsigned> s_blades{0}, s_blade_pads{0};

    bool SeatsOpen() { return s_seats_open; }
    bool BladeOpen(int player) { return player >= 0 && player < kMaxSeats && (s_blades & (1u << player)); }
    bool HasPad(DWORD pad) { return s_seats_open || (pad < (DWORD)kMaxPads && (s_blade_pads & (1u << pad))); }

    static void Publish() {
        unsigned blades = 0, pads = 0;
        if (!s_open)
            for (int seat = 0; seat < kMaxSeats; ++seat) {
                if (!s_personal[seat].open) continue;
                blades |= 1u << seat;
                int pad = Split::SeatPad(seat);
                if (pad >= 0 && pad < kMaxPads) pads |= 1u << pad;
            }
        s_blade_pads = pads;
        s_blades = blades;
        s_seats_open = s_open;
    }

    static void Notice(std::string text) {
        s_notice = std::move(text);
        s_notice_at = GetTickCount64();
        Play(SndDenied);
    }

    static void ClosePersonal() {
        for (auto& p : s_personal) p = {};
    }

    static void OpenSeats() {
        ClosePersonal();
        AlphaRing::Global::Global()->show_imgui = false;
        s_open = true;
        s_opened = GetTickCount64();
        s_page = PagePlayers;
        s_row = 0;
        s_notice.clear();
        Play(SndOpen);
        Publish();
    }

    void CloseAll() {
        std::lock_guard lock(Settings::Mutex());
        bool open = s_open;
        for (auto& p : s_personal) open = open || p.open;
        ClosePersonal();
        s_open = false;
        if (open) {
            ApplyChanges(true);
            Play(SndClose);
        }
        Publish();
    }

    void ToggleSeats() {
        std::lock_guard lock(Settings::Mutex());
        if (s_open) CloseAll();
        else OpenSeats();
    }

    // ---------------------------------------------------------------- acting on a player's settings

    static constexpr ULONGLONG kLeaveHold = 900, kLeaveHoldWarned = 1800;

    static const char* LeaveRefusal(Split::LeaveRule rule) {
        switch (rule) {
            case Split::LeaveRule::LastOnly: return "In Halo CE only the last player can leave during a mission.";
            case Split::LeaveRule::AtMenus: return "This mission keeps its players. Leave from MCC's menus.";
            case Split::LeaveRule::OnlyPlayer: return "You're the only player.";
            default: return "";
        }
    }

    static ULONGLONG HoldTime(int seat) {
        return Split::HowToLeave(seat) == Split::LeaveRule::MayEndMatch ? kLeaveHoldWarned : kLeaveHold;
    }

    // Follows the leave button; true once held long enough and the player has left (the seats have moved then).
    static bool HoldToLeave(int seat, const Pad& pad, WORD button, ULONGLONG now) {
        auto& p = s_personal[seat];
        if (pad.pressed & button) {
            auto rule = Split::HowToLeave(seat);
            if (rule != Split::LeaveRule::Free && rule != Split::LeaveRule::MayEndMatch) {
                Notice(LeaveRefusal(rule));
                return false;
            }
            p.hold = now;
        }
        if (!(pad.held & button)) p.hold = 0;
        if (!p.hold || now - p.hold < HoldTime(seat)) return false;
        p.hold = 0;
        if (!Split::LeaveSeat(seat)) return false;
        ClosePersonal(); // seats have moved up
        MarkChanged(true);
        Play(SndClose);
        return true;
    }

    static void PushTeam(int seat, int push, ULONGLONG now) {
        auto& p = s_personal[seat];
        if (!TeamsOffered()) return;
        if (LastOfTeam(seat) && p.warned != push) {
            p.warned = push;
            p.warned_at = now;
            Play(SndDenied);
            return;
        }
        p.warned = 0;
        SwitchTeam(seat);
        Play(SndSelect);
    }

    static std::string TeamWarning(int seat) {
        return std::string(TeamName(Settings::State().teamIndex[seat])) + " would be empty, and a team match would end.";
    }

    // A player's rows, moved through with their own controller. True when the seats moved or everything closed.
    static bool PersonalInput(int seat, Pad& pad, bool in_view, ULONGLONG now) {
        auto& p = s_personal[seat];
        if (HoldToLeave(seat, pad, XINPUT_GAMEPAD_X, now)) return true;
        int turn = pad.pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER ? 1 : pad.pressed & XINPUT_GAMEPAD_LEFT_SHOULDER ? -1 : 0;
        if (turn) {
            do p.tab = (p.tab + turn + kTabs) % kTabs; while (!TabShown(p.tab));
            p.row = 0;
            p.warned = 0;
            Play(SndPage);
        }
        if (!TabShown(p.tab)) p.tab = TabSettings;
        auto rows = Rows(seat, p.tab, in_view);
        if (rows.empty()) return false;
        p.row = std::clamp(p.row, 0, (int)rows.size() - 1);
        if (pad.y) {
            p.row = (p.row + pad.y + (int)rows.size()) % (int)rows.size();
            p.warned = 0;
            Play(SndMove);
        }
        auto row = rows[p.row].id;
        if (row == RowId::Team) {
            if (pad.push) PushTeam(seat, pad.push, now);
        } else if (pad.x && Turn(seat, row, pad.x)) {
            Play(SndMove);
        }
        if (pad.pressed & XINPUT_GAMEPAD_A) {
            if (row == RowId::AllPlayers) {
                OpenSeats();
                return true;
            }
            if (Press(seat, row)) Play(SndSelect);
        }
        return false;
    }

    // ---------------------------------------------------------------- the Players screen's other blades

    struct ScreenRow {
        const char* label;
        const char* help;
        std::string value;
        bool enabled;
        std::function<void()> change;
    };

    static std::vector<ScreenRow> ScreenRows() {
        auto& ms = Settings::State();
        auto setting = AlphaRing::Global::MCC::Splitscreen();
        const auto on = [](bool b) { return std::string(b ? "On" : "Off"); };
        bool side = Split::LeftRight::Chosen();
        return {
            {"Two or three players", "How the views share the screen.", side ? "Side by side" : "Stacked", true,
             [=] { Split::LeftRight::Choose(!side); }},
            {"Fill the screen", "Stacked views reach the edges, without black bars.", on(ms.useBlackBars), true,
             [&ms] { ms.useBlackBars = !ms.useBlackBars; Split::ApplyBlackBars(); }},
            {"Drop in during games",
             Split::HotJoinLocked() ? "Change this from MCC's menus: this game took it as it started."
                                    : "A free controller can join in the middle of a game with A.",
             on(Split::HotJoinChosen()), !Split::HotJoinLocked(),
             [] { Split::ChooseHotJoin(!Split::HotJoinChosen()); }},
            {"Anniversary graphics for 3-4", "Halo CE and Halo 2, from the next mission. Experimental.",
             on(Split::AnniversaryQuadChosen()), true,
             [] { Split::ChooseAnniversaryQuad(!Split::AnniversaryQuadChosen()); }},
            {"Everyone the same as player 1", "All players use player 1's armour, look speed and buttons.",
             on(ms.usePlayer0Profile), true,
             [&ms, setting] {
                 ms.usePlayer0Profile = !ms.usePlayer0Profile;
                 setting->b_use_player0_profile = ms.usePlayer0Profile;
             }},
            {"Player 1 on keyboard and mouse", "Their controller is then free for someone else.", on(ms.useKM), true,
             [&ms, setting] {
                 ms.useKM = !ms.useKM;
                 setting->b_player0_use_km = ms.useKM;
             }},
        };
    }

    static void TurnPage(int turn, ULONGLONG now) {
        s_page = (s_page + turn + kPages) % kPages;
        s_row = 0;
        s_turned = now;
        s_turn_dir = turn;
        for (auto& p : s_personal) p.open = false, p.warned = 0, p.hold = 0;
        Play(SndPage);
    }

    // A free controller's A: the seat of a player whose controller is gone, else a new one.
    static bool SitDown(int pad, ULONGLONG now) {
        for (int seat = 0; seat < Split::Seats(); ++seat) {
            int theirs = Split::SeatPad(seat);
            bool lost = theirs >= kMaxPads || (theirs >= 0 && !s_pads[theirs].connected);
            if ((lost || (theirs < 0 && !(seat == 0 && Settings::State().useKM))) && Split::HandOverSeat(seat, pad)) {
                s_personal[seat].flash = now;
                return true;
            }
        }
        int seat = Split::TakeSeat(pad);
        if (seat >= 0) s_personal[seat].flash = now;
        return seat >= 0;
    }

    static void SeatsInput(ULONGLONG now) {
        for (int i = 0; i <= kKeyboard && s_open; ++i) {
            auto& pad = s_pads[i];
            if (i != kKeyboard && !pad.connected) continue;
            int seat = SeatOfPad(i);
            bool own = seat >= 0 && s_page == PagePlayers && s_personal[seat].open;

            if (pad.pressed & XINPUT_GAMEPAD_START) return CloseAll();
            if (pad.pressed && seat >= 0) s_personal[seat].flash = now;
            if (own) {
                if (pad.pressed & (XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_Y)) {
                    s_personal[seat].open = false;
                    s_personal[seat].warned = 0;
                    pad.b_down = 0;
                    Play(SndPage);
                } else if (PersonalInput(seat, pad, false, now)) {
                    return;
                }
                continue;
            }
            int turn = pad.pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER ? 1 : pad.pressed & XINPUT_GAMEPAD_LEFT_SHOULDER ? -1 : 0;
            if (turn) {
                TurnPage(turn, now);
                continue;
            }

            if (s_page == PagePlayers) {
                if (seat < 0) {
                    if (pad.pressed & XINPUT_GAMEPAD_A) {
                        if (SitDown(i, now)) {
                            MarkChanged(false);
                            Play(SndSelect);
                        } else {
                            Notice(Split::Seats() >= kMaxSeats ? "All seats are taken." : "Wait for the mission to start.");
                        }
                    } else if (pad.pressed & XINPUT_GAMEPAD_B) {
                        return CloseAll();
                    }
                    continue;
                }
                auto& p = s_personal[seat];
                if (pad.push) PushTeam(seat, pad.push, now);
                if (pad.pressed & XINPUT_GAMEPAD_Y) {
                    p = {};
                    p.open = true;
                    p.flash = now;
                    Play(SndPage);
                    continue;
                }
                // B: held to leave, tapped to go back
                if (pad.pressed & XINPUT_GAMEPAD_B) pad.b_down = now;
                bool tapped = (pad.released & XINPUT_GAMEPAD_B) && pad.b_down && now - pad.b_down < 350;
                if (pad.released & XINPUT_GAMEPAD_B) pad.b_down = 0;
                if (tapped) return CloseAll();
                if (pad.b_down && now - pad.b_down >= 350 && !p.hold) {
                    auto rule = Split::HowToLeave(seat);
                    if (rule == Split::LeaveRule::Free || rule == Split::LeaveRule::MayEndMatch) {
                        p.hold = pad.b_down;
                    } else {
                        Notice(LeaveRefusal(rule));
                        pad.b_down = 0;
                    }
                }
                if (HoldToLeave(seat, pad, XINPUT_GAMEPAD_B & ~pad.pressed, now)) return;
                continue;
            }

            if (pad.pressed & XINPUT_GAMEPAD_B) return CloseAll();
            if (s_page == PageScreen) {
                auto rows = ScreenRows();
                if (pad.y) {
                    s_row = (s_row + pad.y + (int)rows.size()) % (int)rows.size();
                    Play(SndMove);
                }
                if (pad.push || (pad.pressed & XINPUT_GAMEPAD_A)) {
                    auto& row = rows[std::clamp(s_row, 0, (int)rows.size() - 1)];
                    if (row.enabled) {
                        row.change();
                        MarkChanged(true);
                        Play(SndSelect);
                    } else {
                        Play(SndDenied);
                    }
                }
            } else if (s_page == PageControls) {
                int count = (int)Settings::Profiles().size();
                if (pad.y) {
                    s_row = (s_row + pad.y + count) % count;
                    Play(SndMove);
                }
                if ((pad.pressed & XINPUT_GAMEPAD_A) && seat >= 0) {
                    Settings::State().controllerProfile[seat] = std::clamp(s_row, 0, count - 1);
                    Settings::ApplyPlayerMapping(seat);
                    MarkChanged(true);
                    Play(SndSelect);
                }
            } else if (pad.pressed & XINPUT_GAMEPAD_A) {
                AlphaRing::Render::ImGui::ToggleAdvancedMenu(true); // closes this first
                return;
            }
        }
    }

    // ---------------------------------------------------------------- in a game: the blades and the prompt

    static constexpr ULONGLONG kPromptTime = 10000, kPromptBefore = 300, kLostAfter = 1500;
    static ULONGLONG s_prompt[kMaxPads] = {}; // when a free controller was offered a seat, 0: not
    static ULONGLONG s_drop_in = 0;           // the last one who sat down, for a moment's welcome
    static int s_dropped_seat = -1;

    // The first seat whose controller has been gone for a moment, or -1.
    static int LostSeat(ULONGLONG now) {
        if (!MCC::IsInGame()) return -1;
        for (int seat = 0; seat < Split::Seats(); ++seat) {
            int pad = Split::SeatPad(seat);
            if (pad >= 0 && pad < kMaxPads && !s_pads[pad].connected && s_pads[pad].lost_at &&
                now - s_pads[pad].lost_at > kLostAfter)
                return seat;
        }
        return -1;
    }

    static void GameInput(ULONGLONG now) {
        bool running = MCC::IsInGame() && CGameManager::running();
        static bool s_was_running = false;
        bool started = running && !s_was_running;
        s_was_running = running;
        if (!running || AlphaRing::Global::Global()->show_imgui) {
            bool open = std::any_of(std::begin(s_personal), std::end(s_personal), [](auto& p) { return p.open; });
            if (open) CloseAll();
            std::fill(std::begin(s_prompt), std::end(s_prompt), 0);
            return;
        }

        int lost = LostSeat(now);
        bool offered = lost >= 0 || (Split::HotJoinActive() && Split::Seats() < kMaxSeats);
        for (int i = 0; i < kMaxPads; ++i) {
            auto& pad = s_pads[i];
            int seat = pad.connected ? Split::SeatOf(i) : -1;
            if (!pad.connected || seat >= 0 || !offered || Split::BindPending()) {
                s_prompt[i] = 0;
            } else {
                // The offer shows as a game starts, a controller arrives, or one is touched. Only then does A take
                // it, so a bump doesn't split the screen.
                bool ready = s_prompt[i] && now - s_prompt[i] >= kPromptBefore;
                if (ready && (pad.pressed & XINPUT_GAMEPAD_A)) {
                    if (SitDown(i, now)) {
                        s_drop_in = now;
                        s_dropped_seat = Split::SeatOf(i);
                        s_prompt[i] = 0;
                        MarkChanged(true);
                        Play(SndOpen);
                        ClosePersonal(); // the views have moved
                    }
                    break; // the seats have changed
                }
                if (started || pad.arrived || pad.pressed || pad.push) s_prompt[i] = s_prompt[i] ? std::max(s_prompt[i], now - kPromptBefore) : now;
                else if (s_prompt[i] && now - s_prompt[i] > kPromptTime) s_prompt[i] = 0;
            }

            if (seat < 0 || !s_personal[seat].open) continue;
            auto& p = s_personal[seat];
            if (pad.pressed & (XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_START)) {
                p = {};
                ApplyChanges(true);
                Play(SndClose);
            } else if (PersonalInput(seat, pad, true, now)) {
                break;
            }
        }
        for (int seat = 0; seat < kMaxSeats; ++seat)
            if (s_personal[seat].open && (seat >= Split::Seats() || seat == lost)) s_personal[seat] = {};
    }

    void Update() {
        std::lock_guard lock(Settings::Mutex());
        auto now = GetTickCount64();
        ReadPads(now);
        ReadKeyboard(now, s_open);

        bool combo = false;
        for (int i = 0; i < kMaxPads && !combo; ++i) {
            auto& pad = s_pads[i];
            if (Combo(pad, g_menuConfig.debugComboMask)) {
                AlphaRing::Render::ImGui::ToggleAdvancedMenu(false);
                combo = true;
            } else if (Combo(pad, g_menuConfig.controllerComboMask)) {
                combo = true;
                int seat = Split::SeatOf(i);
                bool view = MCC::IsInGame() && CGameManager::running() && seat >= 0;
                if (s_open || AlphaRing::Global::Global()->show_imgui || !view) {
                    ToggleSeats();
                } else if (s_personal[seat].open) {
                    s_personal[seat] = {};
                    Play(SndClose);
                } else {
                    s_personal[seat] = {};
                    s_personal[seat].open = true;
                    s_personal[seat].opened = now;
                    Play(SndOpen);
                }
            }
        }
        if (!combo) {
            if (s_open) SeatsInput(now);
            else GameInput(now);
        }
        for (auto& p : s_personal)
            if (p.warned && now - p.warned_at > 6000) p.warned = 0;
        ApplyChanges(false);
        Publish();
    }

    bool Visible() {
        std::lock_guard lock(Settings::Mutex());
        if (s_open || s_blades) return true;
        auto now = GetTickCount64();
        for (auto at : s_prompt) if (at) return true;
        if (LostSeat(now) >= 0) return true;
        return s_dropped_seat >= 0 && now - s_drop_in < 4000;
    }

    // ---------------------------------------------------------------- drawing

    static float Ease(ULONGLONG since, ULONGLONG now, float time) {
        float t = std::clamp((now - since) / time, 0.0f, 1.0f);
        return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
    }

    static ImU32 SeatColor(int seat) {
        int color = Settings::State().playerColors[seat].colors[0];
        return defaultColors[std::clamp(color, 0, (int)std::size(defaultColors) - 1)];
    }

    static const Draw::Gradient& TeamFill(int team) { return team ? Draw::kBlue : Draw::kRed; }

    // Button hints in a line, centered on `x`: {"LB RB", "Blades"} draws two buttons.
    struct Hint { const char* buttons; const char* label; };
    static float Hints(ImDrawList* dl, float x, float y, float size, float max_width, ImU32 color,
                       const std::vector<Hint>& hints, bool centered) {
        const auto split = [](const std::string& s) {
            std::vector<std::string> out;
            for (size_t at = 0; at < s.size();) {
                size_t end = std::min(s.find(' ', at), s.size());
                out.push_back(s.substr(at, end - at));
                at = end + 1;
            }
            return out;
        };
        float width = 0;
        const auto measure = [&](float s) {
            float w = 0;
            for (auto& h : hints) {
                for (auto& b : split(h.buttons)) w += Draw::ButtonWidth(s, b) + s * 0.2f;
                w += Draw::Width(s * 0.74f, h.label) + s * 0.95f;
            }
            return w - s * 0.75f;
        };
        width = measure(size);
        if (width > max_width) size *= max_width / width, width = measure(size);
        if (centered) x -= width * 0.5f;
        for (auto& h : hints) {
            for (auto& b : split(h.buttons)) x += Draw::Button(dl, x, y, size, b) + size * 0.2f;
            x += Draw::Text(dl, x, y + size * 0.1f, size * 0.74f, color, h.label) + size * 0.95f;
        }
        return width;
    }

    // One row of a list. `stacked`: the label over the value, for a narrow seat.
    static void DrawRow(ImDrawList* dl, const Box& box, float text, const Row& row, bool chosen, bool stacked, float hold) {
        if (chosen) Draw::Rect(dl, box, Draw::kGreen, text * 0.3f);
        else dl->AddLine({box.x, box.b()}, {box.r(), box.b()}, IM_COL32(195, 202, 191, 255), 1.5f);
        if (row.id == RowId::Leave && hold > 0)
            dl->AddRectFilled({box.x, box.y}, {box.x + box.w * hold, box.b()}, IM_COL32(226, 96, 84, 255), text * 0.3f);
        ImU32 ink = chosen ? IM_COL32_WHITE : Draw::kInk;
        ImU32 soft = chosen ? IM_COL32(232, 244, 214, 255) : Draw::kSoft;
        float pad = text * 0.6f, left = box.x + pad, right = box.r() - pad;

        if (stacked) {
            float caption = text * 0.8f, total = caption + text * 1.15f;
            float y = box.y + (box.h - total) * 0.45f;
            Draw::Text(dl, box.x + box.w * 0.5f, y, caption, soft, row.label, Draw::Center, box.w - pad);
            y += caption * 1.12f;
            float mid = y + text * 0.58f;
            if (row.turns) {
                Draw::Arrow(dl, left + text * 0.2f, mid, text * 0.55f, false, ink);
                Draw::Arrow(dl, right - text * 0.2f, mid, text * 0.55f, true, ink);
            }
            float extra = (row.swatch ? text * 1.2f : 0) + (row.button.empty() ? 0 : Draw::ButtonWidth(text, row.button) + text * 0.3f);
            float room = right - left - text * 1.6f - extra;
            float w = std::min(Draw::Width(text, row.value), room) + extra, x = box.x + (box.w - w) * 0.5f;
            if (row.swatch) {
                dl->AddRectFilled({x, mid - text * 0.42f}, {x + text * 0.84f, mid + text * 0.42f}, row.swatch, text * 0.15f);
                dl->AddRect({x, mid - text * 0.42f}, {x + text * 0.84f, mid + text * 0.42f}, Draw::kInk, text * 0.15f, 0, 1.5f);
                x += text * 1.2f;
            }
            x += Draw::Text(dl, x, y, text, ink, row.value, Draw::Left, room) + text * 0.3f;
            if (!row.button.empty()) Draw::Button(dl, x, mid - text * 0.5f, text, row.button);
            return;
        }

        float y = box.y + (box.h - text * 1.2f) * 0.5f, mid = box.y + box.h * 0.5f;
        float label = Draw::Text(dl, left, y, text, ink, row.label);
        if (!row.button.empty()) {
            right -= Draw::ButtonWidth(text * 1.15f, row.button);
            Draw::Button(dl, right, mid - text * 0.575f, text * 1.15f, row.button);
            right -= text * 0.35f;
        }
        if (row.turns) {
            Draw::Arrow(dl, right - text * 0.2f, mid, text * 0.55f, true, ink);
            right -= text * 0.75f;
        }
        float arrow = row.turns ? text * 0.95f : 0;
        float room = right - left - label - text * 0.6f - arrow - (row.swatch ? text * 1.2f : 0);
        right -= Draw::Text(dl, right, y, text, ink, row.value, Draw::Right, room) + text * 0.35f;
        if (row.swatch) {
            dl->AddRectFilled({right - text * 0.84f, mid - text * 0.42f}, {right, mid + text * 0.42f}, row.swatch, text * 0.15f);
            dl->AddRect({right - text * 0.84f, mid - text * 0.42f}, {right, mid + text * 0.42f}, Draw::kInk, text * 0.15f, 0, 1.5f);
            right -= text * 1.2f;
        }
        if (row.turns) Draw::Arrow(dl, right - text * 0.2f, mid, text * 0.55f, false, ink);
    }

    static float DrawWarning(ImDrawList* dl, float x, float bottom, float width, float text, const std::string& message, int push) {
        float pad = text * 0.5f, inner = width - 2 * pad;
        float h = Draw::Paragraph(nullptr, 0, 0, inner, text, 0, message, Draw::Center) + (push ? text * 1.35f : 0) + 2 * pad;
        float y = bottom - h;
        dl->AddRectFilled({x, y}, {x + width, bottom}, IM_COL32(255, 244, 214, 255), text * 0.4f);
        dl->AddRect({x, y}, {x + width, bottom}, IM_COL32(224, 148, 15, 255), text * 0.4f, 0, std::max(2.0f, text * 0.1f));
        float at = y + pad + Draw::Paragraph(dl, x + pad, y + pad, inner, text, Draw::kInk, message, Draw::Center);
        if (push) {
            std::string before = "Push ", after = " again to switch";
            float w = Draw::Width(text, before) + text + Draw::Width(text, after), lx = x + (width - w) * 0.5f;
            lx += Draw::Text(dl, lx, at + text * 0.15f, text, Draw::kInk, before);
            Draw::Arrow(dl, lx + text * 0.45f, at + text * 0.75f, text * 0.6f, push > 0, Draw::kInk);
            Draw::Text(dl, lx + text, at + text * 0.15f, text, Draw::kInk, after);
        }
        return h;
    }

    static constexpr const char* kEndWarning = "Leaving can end the game for everyone.";

    static float HoldShare(int seat, ULONGLONG now) {
        auto& p = s_personal[seat];
        return p.hold ? std::clamp((now - p.hold) / (float)HoldTime(seat), 0.0f, 1.0f) : 0.0f;
    }

    static void DrawRows(ImDrawList* dl, const Box& box, float text, int seat, bool in_view, bool stacked, ULONGLONG now) {
        auto& p = s_personal[seat];
        auto rows = Rows(seat, p.tab, in_view);
        if (rows.empty()) return;
        float ideal = stacked ? text * 2.55f : text * 1.75f, least = stacked ? text * 2.15f : text * 1.3f;
        float h = std::clamp(box.h / rows.size(), least, ideal);
        int fit = std::max(1, (int)(box.h / h + 0.01f)), count = (int)rows.size();
        int first = std::clamp(p.row - fit + 1, 0, std::max(0, count - fit));
        for (int i = first; i < std::min(count, first + fit); ++i)
            DrawRow(dl, {box.x, box.y + (i - first) * h, box.w, h - 2}, text, rows[i], i == p.row, stacked, HoldShare(seat, now));
        if (fit < count) { // more above or below
            float x = box.r() - 3, track = fit * h, thumb = track * fit / count;
            float y = box.y + (track - thumb) * first / (count - fit);
            dl->AddRectFilled({x, y}, {x + 5, y + thumb}, IM_COL32(75, 122, 13, 200), 2.5f);
        }
    }

    // ---- a seat

    static void DrawSeat(ImDrawList* dl, const Box& box, int seat, float u, ULONGLONG now) {
        auto& ms = Settings::State();
        float radius = 16 * u, text = std::clamp(box.w * 0.092f, 22 * u, 33 * u);
        bool taken = seat < Split::Seats();
        if (!taken) {
            bool can = Split::SeatsChange();
            dl->AddRectFilled({box.x, box.y}, {box.r(), box.b()}, IM_COL32(255, 255, 255, 90), radius);
            Draw::DashedRect(dl, box, radius, IM_COL32(147, 160, 141, 255), 4 * u);
            float glyph = std::min(box.h * 0.3f, 100 * u), cy = box.y + box.h * 0.38f;
            Draw::Button(dl, box.x + (box.w - glyph) * 0.5f, cy - glyph * 0.5f, glyph, "A");
            Draw::Text(dl, box.x + box.w * 0.5f, cy + glyph * 0.65f, text * 1.25f, Draw::kInk, "Press A", Draw::Center);
            Draw::Text(dl, box.x + box.w * 0.5f, cy + glyph * 0.65f + text * 1.5f, text, Draw::kSoft,
                       !can ? "once it has started" : MCC::IsInGame() ? "to drop in" : "to join", Draw::Center, box.w * 0.94f);
            return;
        }

        auto& p = s_personal[seat];
        int pad = Split::SeatPad(seat);
        bool keyboard = seat == 0 && ms.useKM;
        bool lost = !keyboard && (pad < 0 || pad >= kMaxPads || !s_pads[pad].connected);
        bool teams = TeamsOffered();
        float bar = std::min(70 * u, box.h * 0.2f);
        Draw::Shadow(dl, box, radius, 10 * u);
        dl->AddRectFilled({box.x, box.y}, {box.r(), box.b()}, IM_COL32_WHITE, radius);
        Draw::Rect(dl, {box.x, box.y, box.w, bar}, lost ? Draw::kSilver : teams ? TeamFill(ms.teamIndex[seat]) : Draw::kGreen,
                   radius, Draw::Top);
        float head = std::min(34 * u, bar * 0.62f);
        const char* title = lost ? "No signal" : p.open ? TabName(p.tab) : teams ? TeamName(ms.teamIndex[seat]) : "Playing";
        Draw::Text(dl, box.x + box.w * 0.5f, box.y + (bar - head * 1.2f) * 0.5f, head, IM_COL32_WHITE, title, Draw::Center);
        if (!lost && (teams || p.open)) {
            if (p.open) {
                float g = head * 0.95f, gy = box.y + (bar - g) * 0.5f;
                Draw::Button(dl, box.x + 12 * u, gy, g, "LB");
                Draw::Button(dl, box.r() - 12 * u - Draw::ButtonWidth(g, "RB"), gy, g, "RB");
            } else {
                Draw::Arrow(dl, box.x + 32 * u, box.y + bar * 0.5f, head * 0.6f, false, IM_COL32_WHITE);
                Draw::Arrow(dl, box.r() - 32 * u, box.y + bar * 0.5f, head * 0.6f, true, IM_COL32_WHITE);
            }
        }
        // lights up at its player's presses: which seat is mine?
        float flash = p.flash && now - p.flash < 700 ? 1.0f - (now - p.flash) / 700.0f : 0;
        if (flash > 0)
            dl->AddRect({box.x - 3 * u, box.y - 3 * u}, {box.r() + 3 * u, box.b() + 3 * u},
                        IM_COL32(127, 190, 30, (int)(255 * flash)), radius + 3 * u, 0, 7 * u);

        Box in{box.x + 14 * u, box.y + bar + 8 * u, box.w - 28 * u, box.h - bar - 20 * u};
        std::string name = "Player " + std::to_string(seat + 1);
        if (p.open && !lost) {
            float line = text * 0.95f;
            Draw::Text(dl, in.x + in.w * 0.5f, in.y, line, Draw::kSoft, name, Draw::Center);
            float back = text * 1.2f;
            Hints(dl, in.x + in.w * 0.5f, in.b() - back, back, in.w, Draw::kInk, {{"B", "Back"}}, true);
            float bottom = in.b() - back * 1.35f;
            if (p.warned) bottom -= DrawWarning(dl, in.x, bottom, in.w, text * 0.85f, TeamWarning(seat), p.warned) + 6 * u;
            else if (p.hold && Split::HowToLeave(seat) == Split::LeaveRule::MayEndMatch)
                bottom -= DrawWarning(dl, in.x, bottom, in.w, text * 0.85f, kEndWarning, 0) + 6 * u;
            float top = in.y + line * 1.35f;
            DrawRows(dl, {in.x, top, in.w, bottom - top}, text, seat, false, in.w < 460 * u, now);
            return;
        }

        std::string status = lost ? "Controller lost" : keyboard ? "Keyboard and mouse" : MCC::IsInGame() ? "Playing" : "Ready";
        bool holding = p.hold != 0;
        bool compact = box.h < 420 * u;
        float helmet = std::min(compact ? 80 * u : 140 * u, in.h * 0.36f);
        float warn = p.warned || (holding && Split::HowToLeave(seat) == Split::LeaveRule::MayEndMatch) ? 1.0f : 0.0f;
        if (warn) helmet *= 0.7f;
        float cy = in.y + in.h * (warn ? 0.2f : 0.34f);
        Draw::Helmet(dl, in.x + in.w * 0.5f, cy, helmet, lost ? IM_COL32(169, 176, 166, 255) : SeatColor(seat));
        float y = cy + helmet * 0.6f;
        Draw::Text(dl, in.x + in.w * 0.5f, y, text * 1.25f, Draw::kInk, name, Draw::Center);
        y += text * 1.5f;
        Draw::Text(dl, in.x + in.w * 0.5f, y, text * 0.92f, Draw::kSoft, status, Draw::Center);
        y += text * 1.5f;
        if (lost) {
            float g = text * 1.3f;
            Draw::Button(dl, in.x + (in.w - g) * 0.5f, y, g, "A");
            Draw::Paragraph(dl, in.x, y + g * 1.15f, in.w, text * 0.92f, Draw::kInk, "on any free controller takes over", Draw::Center);
        }
        float bottom = in.b();
        if (holding) {
            float h = 34 * u, share = HoldShare(seat, now);
            dl->AddRectFilled({in.x, bottom - h}, {in.r(), bottom}, IM_COL32(222, 226, 219, 255), h * 0.3f);
            dl->AddRectFilled({in.x, bottom - h}, {in.x + std::max(in.w * share, h * 0.6f), bottom}, IM_COL32(196, 43, 32, 255), h * 0.3f);
            Draw::Text(dl, in.x + in.w * 0.5f, bottom - h * 0.9f, h * 0.7f, share > 0.4f ? IM_COL32_WHITE : Draw::kInk,
                       "Leaving...", Draw::Center);
            bottom -= h + 8 * u;
        }
        if (p.warned) DrawWarning(dl, in.x, bottom, in.w, text * 0.88f, TeamWarning(seat), p.warned);
        else if (warn) DrawWarning(dl, in.x, bottom, in.w, text * 0.88f, kEndWarning, 0);
    }

    static bool OnOneTeam() {
        auto& ms = Settings::State();
        return std::all_of(ms.teamIndex, ms.teamIndex + Split::Seats(), [&](int team) { return team == ms.teamIndex[0]; });
    }

    // ---- the pages

    static void DrawPlayers(ImDrawList* dl, const Box& page, float u, ULONGLONG now) {
        int cols = kMaxSeats <= 4 ? kMaxSeats : (kMaxSeats + 1) / 2, rows = kMaxSeats <= 4 ? 1 : 2;
        float gap = 22 * u, w = (page.w - gap * (cols - 1)) / cols, h = (page.h - gap * (rows - 1)) / rows;
        for (int seat = 0; seat < kMaxSeats; ++seat)
            DrawSeat(dl, {page.x + (seat % cols) * (w + gap), page.y + (seat / cols) * (h + gap), w, h}, seat, u, now);
    }

    static void DrawScreen(ImDrawList* dl, const Box& page, float u) {
        auto rows = ScreenRows();
        float h = std::min(page.h / rows.size(), 104 * u);
        for (int i = 0; i < (int)rows.size(); ++i) {
            auto& r = rows[i];
            Box box{page.x, page.y + i * h, page.w, h - 6 * u};
            bool chosen = i == s_row;
            if (chosen) Draw::Rect(dl, box, r.enabled ? Draw::kGreen : Draw::kSilver, 12 * u);
            else dl->AddLine({box.x, box.b()}, {box.r(), box.b()}, IM_COL32(195, 202, 191, 255), 2 * u);
            ImU32 ink = chosen ? IM_COL32_WHITE : r.enabled ? Draw::kInk : IM_COL32(140, 148, 142, 255);
            ImU32 soft = chosen ? IM_COL32(236, 246, 220, 255) : Draw::kSoft;
            Draw::Text(dl, box.x + 24 * u, box.y + 10 * u, 34 * u, ink, r.label);
            Draw::Text(dl, box.x + 24 * u, box.y + 52 * u, 26 * u, soft, r.help, Draw::Left, box.w * 0.7f);
            float right = box.r() - 40 * u, mid = box.y + box.h * 0.5f;
            if (r.enabled) Draw::Arrow(dl, right, mid, 20 * u, true, ink);
            float w = Draw::Text(dl, right - 28 * u, mid - 20 * u, 34 * u, ink, r.value, Draw::Right);
            if (r.enabled) Draw::Arrow(dl, right - 28 * u - w - 28 * u, mid, 20 * u, false, ink);
        }
    }

    static void DrawControls(ImDrawList* dl, const Box& page, float u) {
        auto& profiles = Settings::Profiles();
        auto& ms = Settings::State();
        int count = (int)profiles.size(), chosen = std::clamp(s_row, 0, count - 1);
        float list = page.w * 0.36f, h = 66 * u;
        int fit = std::max(1, (int)(page.h / h)), first = std::clamp(chosen - fit + 1, 0, std::max(0, count - fit));
        for (int i = first; i < std::min(count, first + fit); ++i) {
            Box box{page.x, page.y + (i - first) * h, list, h - 5 * u};
            if (i == chosen) Draw::Rect(dl, box, Draw::kGreen, 10 * u);
            else dl->AddLine({box.x, box.b()}, {box.r(), box.b()}, IM_COL32(195, 202, 191, 255), 2 * u);
            float right = box.r() - 14 * u; // who plays with it
            for (int seat = Split::Seats() - 1; seat >= 0; --seat) {
                if (ms.controllerProfile[seat] != i) continue;
                float d = 38 * u;
                dl->AddCircleFilled({right - d * 0.5f, box.y + box.h * 0.5f}, d * 0.5f, IM_COL32(45, 51, 48, 255));
                Draw::Text(dl, right - d * 0.5f, box.y + box.h * 0.5f - 15 * u, 26 * u, IM_COL32_WHITE, std::to_string(seat + 1), Draw::Center);
                right -= d + 6 * u;
            }
            Draw::Text(dl, box.x + 20 * u, box.y + 10 * u, 32 * u, i == chosen ? IM_COL32_WHITE : Draw::kInk, profiles[i].name,
                       Draw::Left, right - box.x - 34 * u);
        }

        Box sheet{page.x + list + 36 * u, page.y, page.w - list - 36 * u, page.h};
        dl->AddRectFilled({sheet.x, sheet.y}, {sheet.r(), sheet.b()}, IM_COL32_WHITE, 14 * u);
        auto& names = *CGamepadMapping::ButtonNames();
        int actions = Settings::k_profileActionCount, half = (actions + 1) / 2;
        float col = (sheet.w - 60 * u) * 0.5f, line = std::min((sheet.h - 30 * u) / half, 84 * u);
        for (int a = 0; a < actions; ++a) {
            float x = sheet.x + 24 * u + (a / half) * (col + 12 * u), y = sheet.y + 15 * u + (a % half) * line;
            int button = Settings::ProfileButton(profiles[chosen].buttons, a);
            const char* name = button < 0 || button >= (int)names.size() ? "None" : names[button];
            Draw::Text(dl, x, y + line * 0.5f - 34 * u, 24 * u, Draw::kSoft, Settings::ProfileActionName(a), Draw::Left, col);
            Draw::Text(dl, x, y + line * 0.5f - 8 * u, 30 * u, Draw::kInk, name, Draw::Left, col);
        }
    }

    static void DrawAdvanced(ImDrawList* dl, const Box& page, float u) {
        Box box = page.Inset(page.w * 0.12f, page.h * 0.12f);
        dl->AddRectFilled({box.x, box.y}, {box.r(), box.b()}, IM_COL32_WHITE, 16 * u);
        float x = box.x + 50 * u, w = box.w - 100 * u, y = box.y + 44 * u;
        y += Draw::Paragraph(dl, x, y, w, 36 * u, Draw::kInk, "Armour pieces, player names, button editing, field of view, spawning and "
                             "developer tools are in the advanced menu.") + 26 * u;
        y += Draw::Paragraph(dl, x, y, w, 32 * u, Draw::kSoft, "It needs a mouse, or player 1's right stick to move the pointer and RB "
                             "to click. F1 opens it too.") + 44 * u;
        float g = 64 * u;
        float at = x + Draw::Button(dl, x, y, g, "A") + 20 * u;
        Draw::Text(dl, at, y + 9 * u, 38 * u, Draw::kInk, "Open the advanced menu");
    }

    static std::string Subtitle() {
        if (!MCC::IsInGame()) {
            int free = kMaxSeats - Split::Seats();
            return std::to_string(Split::Seats()) + " playing \xC2\xB7 " + std::to_string(free) + (free == 1 ? " seat free" : " seats free");
        }
        constexpr const char* kGames[] = {"Halo: CE", "Halo 2", "Halo 3", "Halo 4", "Halo 2: Anniversary", "Halo 3: ODST", "Halo: Reach"};
        auto p_global = GameGlobal();
        int game = p_global ? p_global->current_game : -1;
        return std::string(game >= 0 && game < (int)std::size(kGames) ? kGames[game] : "In a game") + " \xC2\xB7 the game keeps running";
    }

    static void DrawSeatsScreen(ImDrawList* dl, ULONGLONG now) {
        ImVec2 display = ImGui::GetIO().DisplaySize;
        float u = std::min(display.x / 1920.0f, display.y / 1080.0f);
        float x0 = (display.x - 1920 * u) * 0.5f, y0 = (display.y - 1080 * u) * 0.5f;
        float in = Ease(s_opened, now, 260.0f);
        dl->AddRectFilled({0, 0}, display, IM_COL32(6, 10, 12, (int)(218 * in)));
        int start = dl->VtxBuffer.Size;

        float t = Draw::Text(dl, x0 + 120 * u, y0 + 46 * u, 48 * u, IM_COL32_WHITE, "AlphaRing");
        Draw::Text(dl, x0 + 120 * u + t + 14 * u, y0 + 46 * u, 48 * u, IM_COL32(200, 208, 200, 255), "Guide");
        Draw::Text(dl, x0 + 1800 * u, y0 + 60 * u, 30 * u, IM_COL32_WHITE, Subtitle(), Draw::Right);

        // the blades: those before the page on its left, those after on its right
        static constexpr const char* kTitles[kPages] = {"Players", "Screen", "Controls", "Advanced"};
        static const Draw::Gradient* const kFills[kPages] = {&Draw::kGreen, &Draw::kOrange, &Draw::kBlue, &Draw::kSilver};
        float top = y0 + 124 * u, height = 800 * u, step = 86 * u, wide = 112 * u;
        Box page{x0 + 60 * u + s_page * step, top, 1800 * u - (kPages - 1) * step, height};
        for (int i = 0; i < s_page; ++i)
            Draw::Blade(dl, {x0 + 60 * u + i * step, top, wide, height}, *kFills[i], false, kTitles[i], 33 * u);
        for (int i = kPages - 1; i > s_page; --i)
            Draw::Blade(dl, {page.r() + (i - s_page) * step - wide, top, wide, height}, *kFills[i], true, kTitles[i], 33 * u);
        Draw::Shadow(dl, page, 20 * u, 14 * u);
        Draw::Rect(dl, page, Draw::kPage, 20 * u);

        int content = dl->VtxBuffer.Size;
        float hx = page.x + 44 * u;
        float hw = Draw::Text(dl, hx, page.y + 26 * u, 50 * u, Draw::kTitle, kTitles[s_page]);
        constexpr const char* kHelp[kPages] = {"Pick up a controller and press A", "For everyone",
                                               "Pick a layout for yourself", ""};
        bool notice = !s_notice.empty() && now - s_notice_at < 4000;
        bool one_team = s_page == PagePlayers && !MCC::IsInGame() && Split::Seats() > 1 && OnOneTeam();
        Draw::Text(dl, hx + hw + 24 * u, page.y + 44 * u, 30 * u, notice ? IM_COL32(179, 34, 27, 255) : Draw::kSoft,
                   notice ? s_notice : one_team ? "Everyone is on one team: a team match would end as it starts" : s_page == PagePlayers && MCC::IsInGame() ? "Changes happen straight away"
                          : s_page == PagePlayers && Split::Seats() >= kMaxSeats ? "Everyone's in" : kHelp[s_page]);
        Box body{hx, page.y + 110 * u, page.w - 88 * u, page.h - 144 * u};
        if (s_page == PagePlayers) DrawPlayers(dl, body, u, now);
        else if (s_page == PageScreen) DrawScreen(dl, body, u);
        else if (s_page == PageControls) DrawControls(dl, body, u);
        else DrawAdvanced(dl, body, u);
        if (s_turned > s_opened) {
            float turned = Ease(s_turned, now, 200.0f);
            Draw::Animate(dl, content, (1 - turned) * 60 * u * s_turn_dir, turned);
        }

        std::vector<Hint> hints;
        const char* done = MCC::IsInGame() ? "Back to game" : "Done";
        if (s_page == PagePlayers) {
            hints.push_back({"A", "Join"});
            if (TeamsOffered()) hints.push_back({"<>", "Switch team"});
            hints.push_back({"Y", "Your settings"});
            hints.push_back({"B", "Hold to leave"});
        } else if (s_page == PageScreen) hints.push_back({"<>", "Change"});
        else if (s_page == PageControls) hints.push_back({"A", "Use this layout"});
        else hints.push_back({"A", "Open"});
        hints.push_back({"LB RB", "Blades"});
        hints.push_back({"START", done});
        Hints(dl, x0 + 960 * u, y0 + 968 * u, 46 * u, 1800 * u, IM_COL32_WHITE, hints, true);
        Draw::Animate(dl, start, (1 - in) * 120 * u, in);
    }

    // ---- a player's blade, in their view

    static void DrawBlade(ImDrawList* dl, int seat, ULONGLONG now) {
        auto& p = s_personal[seat];
        ImVec4 view = Split::PlayerViewRect(seat, Split::Seats()); // x, y, width, height
        // sized for a quarter of a 1080p screen, and scaled with the view: smaller in a 3x3 grid, larger alone
        float s = std::clamp(std::min(view.z / 960.0f, view.w / 540.0f), 0.55f, 1.35f * ImGui::GetIO().DisplaySize.y / 1080.0f);
        float w = std::min(840 * s, view.z * 0.94f), h = std::min(500 * s, view.w * 0.94f), tab = 62 * s, wide = 82 * s;
        float x = view.x + view.z * 0.965f - w, y = view.y + (view.w - h) * 0.5f;
        int start = dl->VtxBuffer.Size;

        int shown[kTabs], count = 0, at = 0;
        for (int t = 0; t < kTabs; ++t)
            if (TabShown(t)) {
                if (t == p.tab) at = count;
                shown[count++] = t;
            }
        static const Draw::Gradient* const kFills[kTabs] = {&Draw::kGreen, &Draw::kOrange, &Draw::kBlue};
        Box page{x + at * tab, y, w - (count - 1) * tab, h};
        for (int i = 0; i < at; ++i) Draw::Blade(dl, {x + i * tab, y, wide, h}, *kFills[shown[i]], false, TabName(shown[i]), 27 * s);
        for (int i = count - 1; i > at; --i)
            Draw::Blade(dl, {page.r() + (i - at) * tab - wide, y, wide, h}, *kFills[shown[i]], true, TabName(shown[i]), 27 * s);
        Draw::Shadow(dl, page, 14 * s, 9 * s);
        Draw::Rect(dl, page, Draw::kPage, 14 * s);

        Box in = page.Inset(22 * s, 14 * s);
        float title = 36 * s, text = 31 * s, hint = 35 * s;
        float tw = Draw::Text(dl, in.x + 6 * s, in.y, title, Draw::kTitle, "Player " + std::to_string(seat + 1));
        bool notice = !s_notice.empty() && now - s_notice_at < 4000;
        Draw::Text(dl, in.x + 6 * s + tw + 14 * s, in.y + 9 * s, 25 * s, notice ? IM_COL32(179, 34, 27, 255) : Draw::kSoft,
                   notice ? s_notice : TabName(p.tab), Draw::Left, in.w - tw - 24 * s);
        Hints(dl, in.x + 6 * s, in.b() - hint, hint, in.w, Draw::kInk, {{"B", "Close"}, {"LB RB", "Blades"}}, false);
        float bottom = in.b() - hint - 10 * s, top = in.y + title * 1.35f;
        if (p.warned) bottom -= DrawWarning(dl, in.x, bottom, in.w, text * 0.85f, TeamWarning(seat), p.warned) + 6 * s;
        else if (p.hold && Split::HowToLeave(seat) == Split::LeaveRule::MayEndMatch)
            bottom -= DrawWarning(dl, in.x, bottom, in.w, text * 0.85f, kEndWarning, 0) + 6 * s;
        DrawRows(dl, {in.x, top, in.w, bottom - top}, text, seat, true, false, now);
        float open = Ease(p.opened, now, 200.0f);
        Draw::Animate(dl, start, (1 - open) * 60 * s, open);
    }

    // ---- the prompt

    static void Toast(ImDrawList* dl, float y, float u, const char* button, const std::string& text, float in,
                      const Draw::Gradient& fill = Draw::kGreen) {
        float h = 80 * u, size = 32 * u, g = 48 * u, right = ImGui::GetIO().DisplaySize.x;
        float w = 28 * u + (button ? g + 18 * u : 0) + Draw::Width(size, text) + 36 * u;
        Box box{right - w * in, y, w + h, h};
        Draw::Shadow(dl, box, h * 0.5f, 9 * u);
        Draw::Rect(dl, box, fill, h * 0.5f);
        float x = box.x + 28 * u;
        if (button) x += Draw::Button(dl, x, y + (h - g) * 0.5f, g, button) + 18 * u;
        Draw::Text(dl, x, y + (h - size * 1.25f) * 0.5f, size, IM_COL32_WHITE, text);
    }

    static void DrawToasts(ImDrawList* dl, ULONGLONG now) {
        ImVec2 display = ImGui::GetIO().DisplaySize;
        float u = std::min(display.x / 1920.0f, display.y / 1080.0f), y = 40 * u;
        int lost = LostSeat(now);
        for (int i = 0; i < kMaxPads; ++i) {
            if (!s_prompt[i]) continue;
            std::string who = "Controller " + std::to_string(i + 1);
            Toast(dl, y, u, "A", lost >= 0 ? who + ": press A to take over from player " + std::to_string(lost + 1)
                                           : who + ": press A to drop in", Ease(s_prompt[i], now, 300.0f));
            y += 96 * u;
        }
        if (lost >= 0 && y == 40 * u && !AlphaRing::Global::Global()->show_imgui)
            Toast(dl, y, u, nullptr, "Player " + std::to_string(lost + 1) + "'s controller is lost", 1.0f, Draw::kSilver);
        if (s_dropped_seat >= 0 && now - s_drop_in < 4000) {
            std::string text = "Player " + std::to_string(s_dropped_seat + 1) + " is in";
            WORD combo = g_menuConfig.controllerComboMask;
            if (combo == (XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_LEFT_THUMB)) text += " \xC2\xB7 Start + left stick click for your settings";
            Toast(dl, y, u, nullptr, text, Ease(s_drop_in, now, 300.0f));
        }
    }

    void Render() {
        std::lock_guard lock(Settings::Mutex());
        auto now = GetTickCount64();
        auto dl = ImGui::GetForegroundDrawList();
        if (s_open) {
            DrawSeatsScreen(dl, now);
            return;
        }
        for (int seat = 0; seat < kMaxSeats; ++seat)
            if (s_personal[seat].open) DrawBlade(dl, seat, now);
        if (MCC::IsInGame()) DrawToasts(dl, now);
    }
}
