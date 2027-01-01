#define NOMINMAX
#include "Guide.h"

#include "Blades.h"
#include "Draw.h"
#include "GamesPage.h"
#include "Parts.h"
#include "PlayerRows.h"
#include "ProfilePage.h"

#include "common.h"

#include "global/Global.h"
#include "input/Input.h"
#include "input/MenuConfig.h"
#include "mcc/CGameGlobal.h"
#include "mcc/CGameManager.h"
#include "mcc/CGamepadMapping.h"
#include "mcc/mcc.h"
#include "mcc/Startup.h"
#include "mcc/settings/MenuSettings.h"
#include "mcc/splitscreen/Extra.h"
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
#include <utility>

namespace MCC::Guide {
    namespace Settings = AlphaRing::MenuSettings;
    namespace Split = MCC::Splitscreen;
    using Draw::Box;
    using Split::kMaxPads;
    using Split::kMaxSeats;

    // ---------------------------------------------------------------- sounds

    static Mix_Chunk* s_sounds[kSounds];

    void Play(Sound sound) { Mix_PlayChannel(-1, s_sounds[sound], 0); }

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

    // The keyboard plays player 1's part while the Players screen is open.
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
        static bool s_was_open = false, s_was_typing = false;
        WORD buttons = 0;
        int x = 0, y = 0;
        if (open && ProfilePage::Typing(0)) { // the letters are letters
            static bool s_down[256];
            for (int key = 0; key < 256; ++key) {
                bool letter = (key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9') || key == VK_SPACE || key == VK_BACK;
                bool now_down = letter && down(key), before = std::exchange(s_down[key], now_down);
                if (now_down && !before && s_was_typing) ProfilePage::Type(0, (char)key); // VK_BACK is '\b'
            }
            s_was_typing = true;
            if (down(VK_RETURN)) buttons |= XINPUT_GAMEPAD_START;
            if (down(VK_ESCAPE)) buttons |= XINPUT_GAMEPAD_B;
            x = down(VK_LEFT) ? -1 : down(VK_RIGHT) ? 1 : 0;
            y = down(VK_UP) ? -1 : down(VK_DOWN) ? 1 : 0;
        } else if (open) {
            s_was_typing = false;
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

    enum Page { PagePlayers, PageGames, PageScreen, PageControls, PageAdvanced, kPages };

    // What a player is doing with their own settings: on their seat, or in the blade in their view.
    struct Personal {
        bool open = false;
        ULONGLONG opened = 0;
        int tab = TabSettings, tab_before = TabSettings;
        ULONGLONG turned = 0;    // to that tab
        int row = 0;
        int warned = 0;          // the direction pushed that would empty the team; pushing it again goes ahead
        ULONGLONG warned_at = 0;
        ULONGLONG hold = 0;      // since when the leave button is held
        ULONGLONG flash = 0;     // last press: their seat lights up
    };

    static Personal s_personal[kMaxSeats];
    static bool s_open = false;
    static ULONGLONG s_opened = 0, s_turned = 0; // the screen opened, a blade was turned to
    static int s_page = PagePlayers, s_page_before = PagePlayers, s_row = 0;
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

    void Notice(std::string text) {
        s_notice = std::move(text);
        s_notice_at = GetTickCount64();
        Play(SndDenied);
    }

    static void ClosePersonal() {
        for (int seat = 0; seat < kMaxSeats; ++seat) ProfilePage::Reset(seat);
        for (auto& p : s_personal) p = {};
    }

    static void OpenSeats(int page = PagePlayers) {
        ClosePersonal();
        AlphaRing::Global::Global()->show_imgui = false;
        s_open = true;
        s_opened = GetTickCount64();
        s_page = s_page_before = page;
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
        return std::string(TeamName(Settings::State().seats[seat].team)) + " would be empty, and a team match would end.";
    }

    // Another person sits there now: on the Players screen their seat shows who.
    static void SomeoneElse(int seat, bool in_view, ULONGLONG now) {
        auto& p = s_personal[seat];
        p.row = 0;
        p.flash = now;
        if (!in_view) p.open = false;
    }

    // The profile page's own buttons come before the blade's. True: it took them.
    static bool ProfileInput(int seat, Pad& pad, bool in_view, ULONGLONG now) {
        if (s_personal[seat].tab != TabProfile) return false;
        auto did = ProfilePage::Input(seat, pad);
        if (did == ProfilePage::Did::Chose) SomeoneElse(seat, in_view, now);
        return did != ProfilePage::Did::Nothing;
    }

    // A player's rows, moved through with their own controller. True when the seats moved or everything closed.
    static bool PersonalInput(int seat, Pad& pad, bool in_view, ULONGLONG now) {
        auto& p = s_personal[seat];
        if (HoldToLeave(seat, pad, XINPUT_GAMEPAD_X, now)) return true;
        int turn = pad.pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER ? 1 : pad.pressed & XINPUT_GAMEPAD_LEFT_SHOULDER ? -1 : 0;
        if (turn) {
            p.tab_before = p.tab;
            p.turned = now;
            do p.tab = (p.tab + turn + kTabs) % kTabs; while (!TabShown(p.tab));
            p.row = 0;
            p.warned = 0;
            ProfilePage::Reset(seat);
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
            if (p.tab == TabProfile) {
                auto did = ProfilePage::Press(seat, rows[p.row], now);
                if (did != ProfilePage::Did::Nothing) Play(SndSelect);
                if (row == RowId::ChooseProfile) p.row = 0; // on the list's first
                if (did == ProfilePage::Did::Chose) SomeoneElse(seat, in_view, now);
            } else if (Press(seat, row)) {
                Play(SndSelect);
            }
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
            {"Guests the same as player 1", "They use player 1's armour, look speed and buttons. Profiles keep their own.",
             on(ms.guestsAsPlayer1), true, [&ms] { Settings::ShareGuests(!ms.guestsAsPlayer1); }},
            {"Player 1 on keyboard and mouse", "Their controller is then free for someone else.", on(ms.useKM), true,
             [&ms, setting] {
                 ms.useKM = !ms.useKM;
                 setting->b_player0_use_km = ms.useKM;
             }},
            {"Start at the main menu", "From the next start: no logo videos, and no title screen waiting for a button.",
             on(MCC::Startup::SkipChosen()), true, [] { MCC::Startup::ChooseSkip(!MCC::Startup::SkipChosen()); }},
        };
    }

    static void TurnPage(int turn, ULONGLONG now) {
        s_page_before = s_page;
        s_page = (s_page + turn + kPages) % kPages;
        s_row = 0;
        s_turned = now;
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

            if (pad.pressed && seat >= 0) s_personal[seat].flash = now;
            if (s_page == PageGames) {
                switch (GamesPage::Input(i, seat, pad, now)) {
                    case GamesPage::Did::Nothing: break;
                    case GamesPage::Did::Something: continue;
                    case GamesPage::Did::Close: return CloseAll();
                }
            }
            if (own && ProfileInput(seat, pad, false, now)) continue;
            if (pad.pressed & XINPUT_GAMEPAD_START) return CloseAll();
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

            if (s_page == PageGames) continue;
            if (s_page == PagePlayers) {
                if (seat < 0) {
                    if (pad.pressed & XINPUT_GAMEPAD_A) {
                        if (SitDown(i, now)) {
                            MarkChanged(false);
                            Play(SndSelect);
                        } else {
                            Notice(Split::Seats() >= Split::MaxSeats() ? "All seats are taken." : "Wait for the mission to start.");
                        }
                    } else if (pad.pressed & XINPUT_GAMEPAD_B) {
                        return CloseAll();
                    }
                    continue;
                }
                auto& p = s_personal[seat];
                if (pad.push) PushTeam(seat, pad.push, now);
                if (pad.pressed & (XINPUT_GAMEPAD_Y | XINPUT_GAMEPAD_X)) {
                    p = {};
                    ProfilePage::Reset(seat);
                    p.open = true;
                    if (pad.pressed & XINPUT_GAMEPAD_X) p.tab = p.tab_before = TabProfile;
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
                int count = (int)Settings::Layouts().size();
                if (pad.y) {
                    s_row = (s_row + pad.y + count) % count;
                    Play(SndMove);
                }
                if ((pad.pressed & XINPUT_GAMEPAD_A) && seat >= 0) {
                    Settings::State().seats[seat].person().layout = std::clamp(s_row, 0, count - 1);
                    Settings::ApplyPlayer(seat);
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
        bool offered = lost >= 0 || (Split::HotJoinActive() && Split::Seats() < Split::MaxSeats());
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
            if (ProfileInput(seat, pad, true, now)) continue;
            if (pad.pressed & (XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_START)) {
                p = {};
                ApplyChanges(true);
                Play(SndClose);
            } else if (PersonalInput(seat, pad, true, now)) {
                break;
            }
        }
        for (int seat = 0; seat < kMaxSeats; ++seat)
            if (s_personal[seat].open && (seat >= Split::Extra::ShownSeats() || seat == lost)) s_personal[seat] = {};
    }

    void Update() {
        std::lock_guard lock(Settings::Mutex());
        auto now = GetTickCount64();
        ReadPads(now);
        ReadKeyboard(now, s_open);
        if (!MCC::IsInGame()) Settings::TakeUsualTeams();

        // a game of the Games blade is on its way, or over: its page, whatever else shows
        switch (GamesPage::Update(now, s_open && s_page == PageGames)) {
            case GamesPage::Wants::Open: OpenSeats(PageGames); break;
            case GamesPage::Wants::Close: if (s_open) CloseAll(); break;
            case GamesPage::Wants::Nothing: break;
        }

        bool combo = GamesPage::Busy(); // it stays until the game runs
        if (combo) SeatsInput(now);
        for (int i = 0; i < kMaxPads && !combo; ++i) {
            auto& pad = s_pads[i];
            if (Combo(pad, g_menuConfig.debugComboMask)) {
                AlphaRing::Render::ImGui::ToggleAdvancedMenu(false);
                combo = true;
            } else if (Combo(pad, g_menuConfig.controllerComboMask)) {
                combo = true;
                int seat = Split::SeatOf(i);
                bool view = MCC::IsInGame() && CGameManager::running() && seat >= 0 && seat < Split::Extra::ShownSeats();
                if (s_open || AlphaRing::Global::Global()->show_imgui || !view) {
                    ToggleSeats();
                } else if (s_personal[seat].open) {
                    s_personal[seat] = {};
                    Play(SndClose);
                } else {
                    s_personal[seat] = {};
                    ProfilePage::Reset(seat);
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
        Split::Extra::Publish();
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

    float Ease(ULONGLONG since, ULONGLONG now, float time) {
        float t = std::clamp((now - since) / time, 0.0f, 1.0f);
        return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
    }

    ImU32 SeatColor(int seat) {
        if (Settings::SharesPlayerOne(seat)) seat = 0; // as they'll look in the game
        int color = Settings::State().seats[seat].person().colors[0];
        return defaultColors[std::clamp(color, 0, (int)std::size(defaultColors) - 1)];
    }

    float BadgeWidth(float size, int seat) {
        return std::max(size, Draw::Width(size * 0.56f, Settings::SeatTag(seat)) + size * 0.5f);
    }

    float Badge(ImDrawList* dl, float x, float y, float size, int seat, bool filled) {
        float w = BadgeWidth(size, seat), r = size * 0.5f, text = size * 0.56f;
        ImU32 color = SeatColor(seat);
        auto tag = Settings::SeatTag(seat);
        dl->AddRectFilled({x, y - r}, {x + w, y + r}, filled ? color : IM_COL32(255, 255, 255, 235), r);
        dl->AddRect({x, y - r}, {x + w, y + r}, IM_COL32(20, 24, 22, 255), r, 0, size * (filled ? 0.1f : 0.17f));
        if (!filled) dl->AddRect({x, y - r}, {x + w, y + r}, color, r, 0, size * 0.09f); // edged, so white shows on white
        const auto part = [color](int shift) { return (float)(color >> shift & 0xFF); };
        bool light = part(IM_COL32_R_SHIFT) * 0.3f + part(IM_COL32_G_SHIFT) * 0.59f + part(IM_COL32_B_SHIFT) * 0.11f > 140;
        Draw::Text(dl, x + w * 0.5f, y - text * 0.6f, text, filled && !light ? IM_COL32_WHITE : Draw::kInk, tag, Draw::Center);
        return w;
    }

    const Draw::Gradient& TeamFill(int team) { return team ? Draw::kBlue : Draw::kRed; }

    // Button hints in a line, centered on `x`: {"LB RB", "Blades"} draws two buttons.
    float Hints(ImDrawList* dl, float x, float y, float size, float max_width, ImU32 color,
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
        // in a seat's white card the chosen row is green; on a blade's coloured page it's a white plate
        if (chosen && stacked) Draw::Rect(dl, box, Draw::kGreen, text * 0.3f);
        else if (chosen) Draw::Plate(dl, box, text * 0.3f, text / 31.0f);
        else if (stacked) dl->AddLine({box.x, box.b()}, {box.r(), box.b()}, IM_COL32(195, 202, 191, 255), 1.5f);
        else Draw::Groove(dl, box.x, box.r(), box.b(), text / 31.0f);
        if (row.id == RowId::Leave && hold > 0)
            dl->AddRectFilled({box.x, box.y}, {box.x + box.w * hold, box.b()}, IM_COL32(226, 96, 84, 255), text * 0.3f);
        ImU32 ink = chosen && stacked ? IM_COL32_WHITE : Draw::kInk;
        ImU32 soft = chosen ? IM_COL32(232, 244, 214, 255) : Draw::kSoft;
        float pad = text * 0.6f, left = box.x + pad, right = box.r() - pad;

        if (stacked && row.value.empty() && !row.swatch && !row.button.empty()) { // something to do, not to set
            float button = Draw::ButtonWidth(text, row.button), w = std::min(Draw::Width(text, row.label), right - left - button) + button + text * 0.3f;
            float x = box.x + (box.w - w) * 0.5f, y = box.y + (box.h - text * 1.2f) * 0.5f;
            x += Draw::Text(dl, x, y, text, ink, row.label, Draw::Left, right - left - button) + text * 0.3f;
            Draw::Button(dl, x, box.y + (box.h - text) * 0.5f, text, row.button);
            return;
        }
        if (stacked) {
            float caption = text * 0.8f, total = caption + text * 1.15f;
            const std::string &above = row.person ? row.value : row.label, &value = row.person ? row.label : row.value;
            float y = box.y + (box.h - total) * 0.45f;
            Draw::Text(dl, box.x + box.w * 0.5f, y, caption, soft, above, Draw::Center, box.w - pad);
            y += caption * 1.12f;
            float mid = y + text * 0.58f;
            if (row.turns) {
                Draw::Arrow(dl, left + text * 0.2f, mid, text * 0.55f, false, ink);
                Draw::Arrow(dl, right - text * 0.2f, mid, text * 0.55f, true, ink);
            }
            float extra = (row.swatch ? text * 1.2f : 0) + (row.button.empty() ? 0 : Draw::ButtonWidth(text, row.button) + text * 0.3f);
            float room = right - left - text * 1.6f - extra;
            float w = std::min(Draw::Width(text, value), room) + extra, x = box.x + (box.w - w) * 0.5f;
            if (row.swatch) {
                dl->AddRectFilled({x, mid - text * 0.42f}, {x + text * 0.84f, mid + text * 0.42f}, row.swatch, text * 0.15f);
                dl->AddRect({x, mid - text * 0.42f}, {x + text * 0.84f, mid + text * 0.42f}, Draw::kInk, text * 0.15f, 0, 1.5f);
                x += text * 1.2f;
            }
            x += Draw::Text(dl, x, y, text, ink, value, Draw::Left, room) + text * 0.3f;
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
        if (p.tab == TabProfile && ProfilePage::Typing(seat)) return ProfilePage::Draw(dl, box, text, seat, !in_view, now);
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

    static void DrawLeaving(ImDrawList* dl, const Box& in, float h, float share) {
        float top = in.b() - h;
        dl->AddRectFilled({in.x, top}, {in.r(), in.b()}, IM_COL32(222, 226, 219, 255), h * 0.3f);
        dl->AddRectFilled({in.x, top}, {in.x + std::max(in.w * share, h * 0.6f), in.b()}, IM_COL32(196, 43, 32, 255), h * 0.3f);
        Draw::Text(dl, in.x + in.w * 0.5f, top + h * 0.1f, h * 0.7f, share > 0.4f ? IM_COL32_WHITE : Draw::kInk, "Leaving...",
                   Draw::Center);
    }

    // What's under the bar of a seat that is one of nine: the player beside their helmet, or their settings.
    static void DrawSmallSeat(ImDrawList* dl, const Box& in, int seat, bool lost, const std::string& name,
                              const std::string& status, float text, float u, ULONGLONG now) {
        auto& p = s_personal[seat];
        bool ends = p.hold && Split::HowToLeave(seat) == Split::LeaveRule::MayEndMatch;
        if (p.warned || ends) {
            DrawWarning(dl, in.x, in.b(), in.w, text * 0.85f, p.warned ? TeamWarning(seat) : kEndWarning, p.warned);
        } else if (p.open && !lost) {
            DrawRows(dl, in, text * 0.95f, seat, false, false, now);
        } else {
            float helmet = std::min(in.h * 0.62f, 100 * u), x = in.x + 22 * u + helmet, room = in.r() - x;
            Draw::Helmet(dl, in.x + 6 * u + helmet * 0.5f, in.y + in.h * 0.42f, helmet, lost ? IM_COL32(169, 176, 166, 255) : SeatColor(seat));
            float y = in.y + in.h * 0.42f - text * 1.4f;
            Draw::Text(dl, x, y, text * 1.25f, Draw::kInk, name, Draw::Left, room);
            Draw::Text(dl, x, y + text * 1.6f, text * 0.88f, Draw::kSoft, lost ? "A on a free controller" : status, Draw::Left, room);
            if (p.hold) DrawLeaving(dl, in, 34 * u, HoldShare(seat, now));
        }
    }

    static void DrawSeat(ImDrawList* dl, const Box& box, int seat, float u, ULONGLONG now) {
        auto& ms = Settings::State();
        bool compact = box.h < 330 * u; // one of nine
        float radius = 16 * u, text = compact ? 27 * u : std::clamp(box.w * 0.092f, 22 * u, 33 * u);
        bool taken = seat < Split::Seats();
        if (!taken) {
            bool can = Split::SeatsChange();
            Draw::Plate(dl, box, radius, u, false);
            if (compact) {
                float g = 56 * u, words = Draw::Width(text * 1.15f, "to join"), x = box.x + (box.w - g - 16 * u - words) * 0.5f;
                Draw::Button(dl, x, box.y + (box.h - g) * 0.5f, g, "A");
                Draw::Text(dl, x + g + 16 * u, box.y + (box.h - text * 1.4f) * 0.5f, text * 1.15f, Draw::kSoft,
                           MCC::IsInGame() ? "drop in" : "to join");
                return;
            }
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
        float bar = compact ? 50 * u : std::min(70 * u, box.h * 0.2f);
        Draw::Shadow(dl, box, radius, 10 * u);
        dl->AddRectFilled({box.x, box.y}, {box.r(), box.b()}, IM_COL32_WHITE, radius);
        Draw::Rect(dl, {box.x, box.y, box.w, bar}, lost ? Draw::kSilver : teams ? TeamFill(ms.seats[seat].team) : Draw::kGreen,
                   radius, Draw::Top);
        float head = std::min(34 * u, bar * 0.62f);
        const char* title = lost ? "No signal" : p.open ? TabName(p.tab) : teams ? TeamName(ms.seats[seat].team) : "Playing";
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
                        IM_COL32(255, 255, 255, (int)(255 * flash)), radius + 3 * u, 0, 7 * u);

        Box in{box.x + 14 * u, box.y + bar + 8 * u, box.w - 28 * u, box.h - bar - 20 * u};
        std::string name = Settings::SeatName(seat);
        bool waits = seat >= Split::Extra::ShownSeats() && MCC::IsInGame();
        std::string status = lost ? "Controller lost" : waits ? "Not in this game" : keyboard ? "Keyboard and mouse"
                           : MCC::IsInGame() ? "Playing" : seat >= Split::kGameSeats ? "Multiplayer only" : "Ready";
        if (!lost) status = (ms.seats[seat].profile ? Settings::SeatTag(seat) : "Guest") + " \xC2\xB7 " + status;
        if (compact) {
            DrawSmallSeat(dl, in, seat, lost, name, status, text, u, now);
            return;
        }
        if (p.open && !lost) {
            float line = text * 0.95f;
            Draw::Text(dl, in.x + in.w * 0.5f, in.y, line, Draw::kSoft, name, Draw::Center);
            float back = p.tab == TabProfile && ProfilePage::Typing(seat) ? 0 : text * 1.2f;
            if (back) Hints(dl, in.x + in.w * 0.5f, in.b() - back, back, in.w, Draw::kInk, {{"B", "Back"}}, true);
            float bottom = in.b() - back * 1.35f;
            if (p.warned) bottom -= DrawWarning(dl, in.x, bottom, in.w, text * 0.85f, TeamWarning(seat), p.warned) + 6 * u;
            else if (p.hold && Split::HowToLeave(seat) == Split::LeaveRule::MayEndMatch)
                bottom -= DrawWarning(dl, in.x, bottom, in.w, text * 0.85f, kEndWarning, 0) + 6 * u;
            float top = in.y + line * 1.35f;
            DrawRows(dl, {in.x, top, in.w, bottom - top}, text, seat, false, true, now);
            return;
        }

        bool holding = p.hold != 0;
        bool low = box.h < 420 * u;
        float helmet = std::min(low ? 80 * u : 140 * u, in.h * 0.36f);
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
            float h = 34 * u;
            DrawLeaving(dl, in, h, HoldShare(seat, now));
            bottom -= h + 8 * u;
        }
        if (p.warned) DrawWarning(dl, in.x, bottom, in.w, text * 0.88f, TeamWarning(seat), p.warned);
        else if (warn) DrawWarning(dl, in.x, bottom, in.w, text * 0.88f, kEndWarning, 0);
    }

    static bool OnOneTeam() {
        auto& ms = Settings::State();
        return std::all_of(ms.seats, ms.seats + Split::Seats(), [&](auto& seat) { return seat.team == ms.seats[0].team; });
    }

    // ---- the pages

    static void DrawPlayers(ImDrawList* dl, const Box& page, float u, ULONGLONG now) {
        // The four seats of any game; all of them, on the grid the views will have, once those are taken.
        int taken = Split::Seats(), seats = taken < Split::kGameSeats ? Split::kGameSeats : std::max(Split::MaxSeats(), taken);
        bool grid = seats > Split::kGameSeats;
        int cols = grid ? Split::kGridColumns : seats, rows = (seats + cols - 1) / cols;
        float gap = (grid ? 16 : 22) * u, w = (page.w - gap * (cols - 1)) / cols, h = (page.h - gap * (rows - 1)) / rows;
        for (int seat = 0; seat < seats; ++seat)
            DrawSeat(dl, {page.x + (seat % cols) * (w + gap), page.y + (seat / cols) * (h + gap), w, h}, seat, u, now);
    }

    static void DrawScreen(ImDrawList* dl, const Box& page, float u) {
        auto rows = ScreenRows();
        float h = std::min(page.h / rows.size(), 104 * u);
        for (int i = 0; i < (int)rows.size(); ++i) {
            auto& r = rows[i];
            Box box{page.x, page.y + i * h, page.w, h - 6 * u};
            bool chosen = i == s_row;
            if (chosen) Draw::Plate(dl, box, 12 * u, u, r.enabled);
            else Draw::Groove(dl, box.x, box.r(), box.b(), u);
            ImU32 ink = r.enabled ? Draw::kInk : IM_COL32(45, 51, 48, 140);
            ImU32 soft = IM_COL32(45, 51, 48, r.enabled ? 215 : 140);
            Draw::Text(dl, box.x + 24 * u, box.y + 10 * u, 34 * u, ink, r.label);
            Draw::Text(dl, box.x + 24 * u, box.y + 52 * u, 26 * u, soft, r.help, Draw::Left, box.w * 0.7f);
            float right = box.r() - 40 * u, mid = box.y + box.h * 0.5f;
            if (r.enabled) Draw::Arrow(dl, right, mid, 20 * u, true, ink);
            float w = Draw::Text(dl, right - 28 * u, mid - 20 * u, 34 * u, ink, r.value, Draw::Right);
            if (r.enabled) Draw::Arrow(dl, right - 28 * u - w - 28 * u, mid, 20 * u, false, ink);
        }
    }

    static void DrawControls(ImDrawList* dl, const Box& page, float u) {
        auto& profiles = Settings::Layouts();
        auto& ms = Settings::State();
        int count = (int)profiles.size(), chosen = std::clamp(s_row, 0, count - 1);
        float list = page.w * 0.36f, h = 66 * u;
        int fit = std::max(1, (int)(page.h / h)), first = std::clamp(chosen - fit + 1, 0, std::max(0, count - fit));
        for (int i = first; i < std::min(count, first + fit); ++i) {
            Box box{page.x, page.y + (i - first) * h, list, h - 5 * u};
            if (i == chosen) Draw::Plate(dl, box, 10 * u, u);
            else Draw::Groove(dl, box.x, box.r(), box.b(), u);
            float right = box.r() - 14 * u; // who plays with it
            for (int seat = Split::Seats() - 1; seat >= 0; --seat) {
                if (ms.seats[seat].person().layout != i) continue;
                float d = 38 * u, w = BadgeWidth(d, seat);
                if (right - w < box.x + box.w * 0.4f) break;
                Badge(dl, right - w, box.y + box.h * 0.5f, d, seat, true);
                right -= w + 6 * u;
            }
            Draw::Text(dl, box.x + 20 * u, box.y + 10 * u, 32 * u, Draw::kInk, profiles[i].name,
                       Draw::Left, right - box.x - 34 * u);
        }

        Box sheet{page.x + list + 36 * u, page.y, page.w - list - 36 * u, page.h};
        Draw::Plate(dl, sheet, 14 * u, u);
        auto& names = *CGamepadMapping::ButtonNames();
        int actions = Settings::k_layoutActionCount, half = (actions + 1) / 2;
        float col = (sheet.w - 60 * u) * 0.5f, line = std::min((sheet.h - 30 * u) / half, 84 * u);
        for (int a = 0; a < actions; ++a) {
            float x = sheet.x + 24 * u + (a / half) * (col + 12 * u), y = sheet.y + 15 * u + (a % half) * line;
            int button = Settings::LayoutButton(profiles[chosen].buttons, a);
            const char* name = button < 0 || button >= (int)names.size() ? "None" : names[button];
            Draw::Text(dl, x, y + line * 0.5f - 34 * u, 24 * u, Draw::kSoft, Settings::LayoutActionName(a), Draw::Left, col);
            Draw::Text(dl, x, y + line * 0.5f - 8 * u, 30 * u, Draw::kInk, name, Draw::Left, col);
        }
    }

    static void DrawAdvanced(ImDrawList* dl, const Box& page, float u) {
        Box box = page.Inset(page.w * 0.12f, page.h * 0.12f);
        Draw::Plate(dl, box, 16 * u, u);
        float x = box.x + 50 * u, w = box.w - 100 * u, y = box.y + 44 * u;
        y += Draw::Paragraph(dl, x, y, w, 36 * u, Draw::kInk, "Armour pieces, button editing, field of view, spawning and "
                             "developer tools are in the advanced menu.") + 26 * u;
        y += Draw::Paragraph(dl, x, y, w, 32 * u, Draw::kSoft, "It needs a mouse, or player 1's right stick to move the pointer and RB "
                             "to click. F1 opens it too.") + 44 * u;
        float g = 64 * u;
        float at = x + Draw::Button(dl, x, y, g, "A") + 20 * u;
        Draw::Text(dl, at, y + 9 * u, 38 * u, Draw::kInk, "Open the advanced menu");
    }

    static std::string Subtitle() {
        if (s_page == PageGames && GamesPage::Title() != "Games") return ""; // that page is about one game
        if (!MCC::IsInGame()) {
            int seats = Split::Seats(), free = kMaxSeats - seats;
            std::string playing = std::to_string(seats) + " playing \xC2\xB7 ";
            if (seats > Split::kGameSeats) return playing + "Halo: CE, Halo 2 and campaigns take 4";
            return playing + std::to_string(free) + (free == 1 ? " seat free" : " seats free");
        }
        constexpr const char* kGames[] = {"Halo: CE", "Halo 2", "Halo 3", "Halo 4", "Halo 2: Anniversary", "Halo 3: ODST", "Halo: Reach"};
        auto p_global = GameGlobal();
        int game = p_global ? p_global->current_game : -1;
        return std::string(game >= 0 && game < (int)std::size(kGames) ? kGames[game] : "In a game") + " \xC2\xB7 the game keeps running";
    }

    static void DrawButtons(ImDrawList* dl, const Box& footer, float size, const Buttons& buttons) {
        constexpr ImU32 kWhite = IM_COL32(252, 253, 250, 255);
        float gap = size * 0.2f, lean = size * 0.55f;
        float upper = footer.y + (footer.h - size * 2.15f) * 0.42f, lower = upper + size * 1.15f;
        const auto left = [&](const Hint& h, float x, float y) {
            if (h.buttons) Hints(dl, x, y, size, footer.w * 0.3f, kWhite, {h}, false);
        };
        const auto right = [&](const Hint& h, float x, float y) {
            if (!h.buttons) return;
            Draw::Button(dl, x - size, y, size, h.buttons);
            Draw::Engraved(dl, x - size - gap, y + size * 0.1f, size * 0.74f, h.label, Draw::Right);
        };
        left(buttons.y, footer.x + lean, upper);
        left(buttons.x, footer.x, lower);
        right(buttons.b, footer.r() - lean, upper);
        right(buttons.a, footer.r(), lower);
        Hints(dl, footer.x + footer.w * 0.5f, lower, size, footer.w * 0.5f, kWhite, buttons.middle, true);
    }

    static void DrawSeatsScreen(ImDrawList* dl, ULONGLONG now) {
        ImVec2 display = ImGui::GetIO().DisplaySize;
        float u = std::min(display.x / 1920.0f, display.y / 1080.0f);
        float in = Ease(s_opened, now, 320.0f), spare = (display.x / u - 1920.0f) * 0.5f;
        int start = dl->VtxBuffer.Size;

        static constexpr const char* kTitles[kPages] = {"Players", "Games", "Screen", "Controls", "Advanced"};
        Draw::Blades blades;
        blades.area = {0, 0, display.x, display.y};
        blades.tabs = {{"players", &Draw::kGamesGreen}, {"games", &Draw::kLiveOrange}, {"screen", &Draw::kMediaBlue},
                       {"controls", &Draw::kSystemPurple}, {"advanced", &Draw::kGraphite}};
        blades.open = s_page;
        blades.before = s_page_before;
        blades.turn = s_turned > s_opened ? Ease(s_turned, now, 280.0f) : 1.0f;
        blades.unit = u;
        blades.left += spare;
        blades.right += spare;
        blades.apart = (1 - in) * 260 * u;
        auto page = Draw::DrawBlades(dl, blades);

        int content = dl->VtxBuffer.Size;
        float hx = page.header.x, base = page.header.y + 52 * u;
        float hw = Draw::Engraved(dl, hx, base, 50 * u, s_page == PageGames ? GamesPage::Title() : kTitles[s_page]);
        float sw = Draw::Engraved(dl, page.header.r(), base + 17 * u, 29 * u, Subtitle(), Draw::Right);
        constexpr const char* kHelp[kPages] = {"Pick up a controller and press A", "", "For everyone",
                                               "Pick a layout for yourself", ""};
        bool notice = !s_notice.empty() && now - s_notice_at < 4000;
        bool one_team = s_page == PagePlayers && !MCC::IsInGame() && Split::Seats() > 1 && OnOneTeam();
        std::string help = notice ? s_notice : one_team ? "Everyone is on one team: a team match would end as it starts"
                         : s_page == PageGames ? GamesPage::Help(now)
                         : s_page != PagePlayers ? kHelp[s_page] : MCC::IsInGame() ? "Changes happen straight away"
                         : Split::Seats() >= Split::MaxSeats() ? "Everyone's in" : kHelp[s_page];
        float room = page.header.w - hw - sw - 80 * u;
        if (notice || one_team) { // on a plate, to stand out
            float w = std::min(Draw::Width(29 * u, help), room);
            Draw::Plate(dl, {hx + hw + 24 * u, base + 10 * u, w + 28 * u, 48 * u}, 10 * u, u);
            Draw::Text(dl, hx + hw + 38 * u, base + 15 * u, 29 * u, IM_COL32(160, 24, 18, 255), help, Draw::Left, room);
        } else {
            Draw::Engraved(dl, hx + hw + 26 * u, base + 17 * u, 29 * u, help, Draw::Left, room);
        }
        if (s_page == PagePlayers) DrawPlayers(dl, page.body, u, now);
        else if (s_page == PageGames) GamesPage::Render(dl, page.body, u, now);
        else if (s_page == PageScreen) DrawScreen(dl, page.body, u);
        else if (s_page == PageControls) DrawControls(dl, page.body, u);
        else DrawAdvanced(dl, page.body, u);

        Buttons buttons;
        buttons.x = {"LB RB", "Blades"};
        if (s_page == PagePlayers) {
            buttons.y = {"Y", "Your settings"};
            buttons.middle.push_back({"X", "Profile"});
            buttons.b = {"B", "Hold to leave"};
            if (Split::Seats() < Split::MaxSeats()) buttons.a = {"A", "Join"};
            if (TeamsOffered()) buttons.middle.push_back({"<>", "Switch team"});
        } else if (s_page == PageGames) {
            buttons = GamesPage::Hints(now);
        } else {
            buttons.b = {"B", "Back"};
            if (s_page == PageScreen) buttons.middle.push_back({"<>", "Change"});
            else buttons.a = {"A", s_page == PageControls ? "Use this layout" : "Open"};
        }
        if (s_page != PageGames) buttons.middle.push_back({"START", MCC::IsInGame() ? "Back to game" : "Done"});
        DrawButtons(dl, page.footer, 44 * u, buttons);
        // what's on the page shows once its blade has nearly settled
        if (blades.turn < 1) Draw::Animate(dl, content, 0, std::max(0.0f, blades.turn * 2 - 1));
        Draw::Animate(dl, start, 0, in);
    }

    // ---- a player's blade, in their view

    static void DrawBlade(ImDrawList* dl, int seat, ULONGLONG now) {
        auto& p = s_personal[seat];
        ImVec4 view = Split::PlayerViewRect(seat, Split::Extra::ShownSeats()); // x, y, width, height
        // sized for a quarter of a 1080p screen, and scaled with the view: smaller in a 3x3 grid, larger alone
        float s = std::clamp(std::min(view.z / 960.0f, view.w / 540.0f), 0.55f, 1.35f * ImGui::GetIO().DisplaySize.y / 1080.0f);
        float w = std::min(900 * s, view.z), h = view.w;
        int start = dl->VtxBuffer.Size;

        // the whole height of the view, off its top and bottom, against its right side
        Draw::Blades blades;
        blades.area = {view.x + view.z - w, view.y, w, h};
        static const Draw::Skin* const kSkins[kTabs] = {&Draw::kSystemPurple, &Draw::kGamesGreen, &Draw::kLiveOrange, &Draw::kMediaBlue};
        static constexpr const char* kNames[kTabs] = {"profile", "settings", "armour", "hud"};
        for (int t = 0; t < kTabs; ++t)
            if (TabShown(t)) {
                if (t == p.tab) blades.open = (int)blades.tabs.size();
                if (t == p.tab_before) blades.before = (int)blades.tabs.size();
                blades.tabs.push_back({kNames[t], kSkins[t]});
            }
        blades.turn = p.turned ? Ease(p.turned, now, 240.0f) : 1.0f;
        blades.unit = s;
        blades.step = 58;
        blades.left = 0;
        blades.right = 24;
        blades.header = 68 * s / h;
        blades.footer = 62 * s / h;
        auto page = Draw::DrawBlades(dl, blades);

        int content = dl->VtxBuffer.Size;
        float title = 36 * s, text = 31 * s, hint = 35 * s;
        const Box& head = page.header;
        float tw = Draw::Engraved(dl, head.x, head.y + 11 * s, title, Settings::SeatName(seat));
        bool notice = !s_notice.empty() && now - s_notice_at < 4000;
        if (notice) Draw::Engraved(dl, head.x + tw + 14 * s, head.y + 20 * s, 25 * s, s_notice, Draw::Left, head.w - tw - 14 * s);
        else Draw::Engraved(dl, head.r(), head.y + 20 * s, 25 * s, TabName(p.tab), Draw::Right);
        constexpr ImU32 kWhite = IM_COL32(252, 253, 250, 255);
        bool typing = p.tab == TabProfile && ProfilePage::Typing(seat);
        float hy = page.footer.y + (page.footer.h - hint) * 0.5f;
        if (!typing) { // the letters have hints of their own
            Hints(dl, page.footer.x, hy, hint, page.footer.w * 0.6f, kWhite, {{"LB RB", "Blades"}}, false);
            Draw::Button(dl, page.footer.r() - hint, hy, hint, "B");
            Draw::Engraved(dl, page.footer.r() - hint * 1.2f, hy + hint * 0.1f, hint * 0.74f, "Close", Draw::Right);
        }
        const Box& in = page.body;
        float bottom = in.b();
        if (p.warned) bottom -= DrawWarning(dl, in.x, bottom, in.w, text * 0.85f, TeamWarning(seat), p.warned) + 6 * s;
        else if (p.hold && Split::HowToLeave(seat) == Split::LeaveRule::MayEndMatch)
            bottom -= DrawWarning(dl, in.x, bottom, in.w, text * 0.85f, kEndWarning, 0) + 6 * s;
        DrawRows(dl, {in.x, in.y, in.w, bottom - in.y}, text, seat, true, false, now);
        if (blades.turn < 1) Draw::Animate(dl, content, 0, std::max(0.0f, blades.turn * 2 - 1));
        float open = Ease(p.opened, now, 200.0f);
        Draw::Animate(dl, start, (1 - open) * 160 * s, open);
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
            Toast(dl, y, u, "A", lost >= 0 ? who + ": press A to take over from " + Settings::SeatName(lost)
                                           : who + ": press A to drop in", Ease(s_prompt[i], now, 300.0f));
            y += 96 * u;
        }
        if (lost >= 0 && y == 40 * u && !AlphaRing::Global::Global()->show_imgui)
            Toast(dl, y, u, nullptr, Settings::SeatName(lost) + "'s controller is lost", 1.0f, Draw::kSilver);
        if (s_dropped_seat >= 0 && now - s_drop_in < 4000) {
            std::string text = Settings::SeatName(s_dropped_seat) + " is in";
            WORD combo = g_menuConfig.controllerComboMask;
            if (combo == (XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_LEFT_THUMB)) text += " \xC2\xB7 Start + left stick click for your settings or profile";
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
