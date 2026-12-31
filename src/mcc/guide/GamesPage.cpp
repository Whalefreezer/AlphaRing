#define NOMINMAX
#include "GamesPage.h"

#include "Blades.h"
#include "PlayerRows.h"

#include "mcc/CGameManager.h"
#include "mcc/games/Games.h"
#include "mcc/mcc.h"
#include "mcc/settings/MenuSettings.h"
#include "mcc/splitscreen/Splitscreen.h"

#include <algorithm>
#include <random>

namespace MCC::Guide::GamesPage {
    namespace Split = MCC::Splitscreen;
    using Draw::Box;
    using Games::Game;
    using Games::Stage;
    using Split::kMaxSeats;

    enum View { ViewList, ViewVote, ViewStarting, ViewResults };
    static View s_view = ViewList;
    static ULONGLONG s_view_at = 0;
    static std::string s_chosen;       // the list's row, by file: the list can change under it
    static ULONGLONG s_sure_at = 0;    // A pressed once while a game runs
    static bool s_ours = false;        // the game running is one of these

    // Who played, as the match ended: they can swap or leave while the results show.
    struct Who { std::string name, tag; ImU32 color = 0; };
    static Who s_who[kMaxSeats];

    static void RememberPlayers() {
        static bool s_had = false;
        bool have = !Games::LastResults().scores.empty();
        if (have && !s_had)
            for (int seat = 0; seat < kMaxSeats; ++seat)
                s_who[seat] = {AlphaRing::MenuSettings::SeatName(seat),
                               AlphaRing::MenuSettings::HasProfile(seat) ? AlphaRing::MenuSettings::SeatTag(seat) : "", SeatColor(seat)};
        s_had = have;
    }

    static void Show(View view, ULONGLONG now) {
        s_view = view;
        s_view_at = now;
        s_sure_at = 0;
    }

    static int Index(const std::vector<Game>& games) {
        for (int i = 0; i < (int)games.size(); ++i)
            if (games[i].file == s_chosen) return i;
        return 0;
    }

    static std::string Players(const Game& game) {
        if (!game.least && !game.most) return "Any number";
        if (!game.most) return std::to_string(game.least) + " or more";
        if (!game.least) return "Up to " + std::to_string(game.most);
        return game.least == game.most ? std::to_string(game.least)
                                       : std::to_string(game.least) + " to " + std::to_string(game.most);
    }

    static void Begin(const Game& game, ULONGLONG now) {
        s_chosen = game.file;
        Games::Start(game);
        Show(ViewStarting, now);
        Play(SndOpen);
    }

    // ---------------------------------------------------------------- the vote

    static constexpr ULONGLONG kResultsTime = 20000, kResultsLeast = 1200; // then the vote; no button before
    static constexpr ULONGLONG kVoteTime = 30000, kVoteEnd = 2500;
    static constexpr int kChoices = 4;
    struct Ballot { int at = 0; bool cast = false; };
    static std::vector<Game> s_choices;
    static Ballot s_ballots[kMaxSeats];
    static ULONGLONG s_decided_at = 0;
    static int s_winner = -1;

    static bool Votes(int seat) { // someone's there to vote
        return seat < Split::Seats() && (Split::SeatPad(seat) >= 0 || seat == 0);
    }

    static bool OpenVote(ULONGLONG now) {
        static std::mt19937 s_random{std::random_device{}()};
        auto list = Games::Games();
        std::vector<Game> fitting, others;
        auto last = Games::Current().file;
        int players = Split::Seats();
        for (auto& game : *list) {
            if (!game.problem.empty() || game.file == last) continue;
            (game.Fits(players) ? fitting : others).push_back(game);
        }
        std::shuffle(fitting.begin(), fitting.end(), s_random);
        std::shuffle(others.begin(), others.end(), s_random);
        fitting.insert(fitting.end(), others.begin(), others.end());
        // the last one again is the last choice
        auto again = std::find_if(list->begin(), list->end(), [&](auto& g) { return g.file == last && g.problem.empty(); });
        int fresh = again == list->end() ? kChoices : kChoices - 1;
        if ((int)fitting.size() > fresh) fitting.resize(fresh);
        if (again != list->end()) fitting.push_back(*again);
        if (fitting.size() < 2) {
            Notice("A vote needs at least two games.");
            return false;
        }
        s_choices = std::move(fitting);
        for (auto& ballot : s_ballots) ballot = {};
        s_decided_at = 0;
        s_winner = -1;
        Show(ViewVote, now);
        Play(SndPage);
        return true;
    }

    static std::vector<int> Count() {
        std::vector<int> votes(s_choices.size());
        for (int seat = 0; seat < kMaxSeats; ++seat)
            if (Votes(seat) && s_ballots[seat].cast) ++votes[s_ballots[seat].at];
        return votes;
    }

    static void UpdateVote(ULONGLONG now) {
        if (s_decided_at) {
            if (now - s_decided_at > kVoteEnd) Begin(Game(s_choices[s_winner]), now);
            return;
        }
        int voters = 0, cast = 0;
        for (int seat = 0; seat < kMaxSeats; ++seat)
            if (Votes(seat)) ++voters, cast += s_ballots[seat].cast;
        bool late = now - s_view_at >= kVoteTime;
        if (late && !cast) { // nobody's there: no game for an empty sofa
            Show(ViewList, now);
            return;
        }
        if (!late && (cast < voters || !cast)) return;
        auto votes = Count();
        int most = *std::max_element(votes.begin(), votes.end());
        std::vector<int> best;
        for (int i = 0; i < (int)votes.size(); ++i) if (votes[i] == most) best.push_back(i);
        s_winner = best[std::random_device{}() % best.size()];
        s_decided_at = now;
        Play(SndSelect);
    }

    // ---------------------------------------------------------------- each frame

    bool Busy() {
        auto stage = Games::Now();
        return stage == Stage::Leaving || stage == Stage::Waiting || stage == Stage::Loading;
    }

    Wants Update(ULONGLONG now, bool shown) {
        RememberPlayers();
        auto stage = Games::Now();
        static Stage s_before = Stage::Idle;
        auto before = s_before;
        s_before = stage;
        if (stage == Stage::Playing) {
            s_ours = true;
            if (before != stage) { // it runs
                Show(ViewList, now);
                return shown ? Wants::Close : Wants::Nothing;
            }
        }
        if (stage == Stage::Failed) {
            Notice(Games::Problem());
            Games::Cancel();
            Show(ViewList, now);
            return shown ? Wants::Nothing : Wants::Open;
        }
        if (s_ours && stage == Stage::Idle) { // over, and nothing else started
            s_ours = false;
            if (!Games::LastResults().scores.empty()) {
                Show(ViewResults, now);
                return Wants::Open;
            }
        }
        if (Busy()) {
            s_ours = false;
            if (s_view != ViewStarting) Show(ViewStarting, now);
            return shown ? Wants::Nothing : Wants::Open;
        }
        if (s_view == ViewStarting && stage == Stage::Idle) Show(ViewList, now);
        if (!shown) {
            if (s_view != ViewResults || Games::LastResults().scores.empty()) s_view = ViewList;
            s_sure_at = 0;
        } else if (s_view == ViewVote) {
            UpdateVote(now);
        } else if (s_view == ViewResults && Games::VoteAfter() && now - s_view_at > kResultsTime) {
            if (!OpenVote(now)) Show(ViewList, now);
        }
        return Wants::Nothing;
    }

    // ---------------------------------------------------------------- the buttons

    static Did ListInput(Pad& pad, ULONGLONG now) {
        auto games = Games::Games();
        if (pad.pressed & XINPUT_GAMEPAD_B) return Did::Close;
        if (games->empty()) return Did::Nothing;
        int count = (int)games->size(), at = Index(*games);
        int to = pad.y ? (at + pad.y + count) % count : pad.x ? std::clamp(at + pad.x * 6, 0, count - 1) : at;
        if (to != at) {
            s_chosen = (*games)[to].file;
            s_sure_at = 0;
            Play(SndMove);
        }
        auto& game = (*games)[to];
        if (pad.pressed & XINPUT_GAMEPAD_A) {
            if (!Games::Available()) {
                Notice("This version of Halo isn't known to the mod yet.");
            } else if (!game.problem.empty()) {
                Play(SndDenied);
            } else if (MCC::IsInGame() && !s_sure_at) {
                s_sure_at = now; // it ends what's running: once more
                Play(SndSelect);
            } else {
                Begin(game, now);
            }
            return Did::Something;
        }
        if (pad.pressed & XINPUT_GAMEPAD_X) {
            if (Games::Available()) OpenVote(now);
            return Did::Something;
        }
        if (pad.pressed & XINPUT_GAMEPAD_Y) {
            Games::SetVoteAfter(!Games::VoteAfter());
            MarkChanged(false);
            Play(SndSelect);
            return Did::Something;
        }
        return Did::Nothing;
    }

    static Did VoteInput(int seat, Pad& pad, ULONGLONG now) {
        if (s_decided_at || seat < 0) return Did::Something;
        auto& ballot = s_ballots[seat];
        if (pad.pressed & XINPUT_GAMEPAD_A) {
            ballot.cast = !ballot.cast;
            Play(ballot.cast ? SndSelect : SndMove);
        } else if (pad.pressed & XINPUT_GAMEPAD_B) {
            if (ballot.cast) ballot.cast = false;
            else Show(ViewList, now);
            Play(SndPage);
        } else if (pad.x && !ballot.cast) {
            ballot.at = (ballot.at + pad.x + (int)s_choices.size()) % (int)s_choices.size();
            Play(SndMove);
        }
        return Did::Something;
    }

    static Did ResultsInput(Pad& pad, ULONGLONG now) {
        if (now - s_view_at < kResultsLeast) return Did::Something; // still pressing from the match
        if (pad.pressed & XINPUT_GAMEPAD_A) {
            if (!Games::VoteAfter() || !OpenVote(now)) Show(ViewList, now);
            Play(SndPage);
        } else if (pad.pressed & XINPUT_GAMEPAD_X) {
            Begin(Games::Current(), now);
        } else if (pad.pressed & (XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_START)) {
            Games::ForgetResults();
            Show(ViewList, now);
            return Did::Close;
        }
        return Did::Something;
    }

    Did Input(int, int seat, Pad& pad, ULONGLONG now) {
        switch (s_view) {
            case ViewVote: return VoteInput(seat, pad, now);
            case ViewResults: return ResultsInput(pad, now);
            case ViewStarting:
                if (pad.pressed & XINPUT_GAMEPAD_B) {
                    Games::Cancel();
                    if (!Busy()) {
                        Show(ViewList, now);
                        Play(SndPage);
                    }
                }
                return Did::Something;
            default: return ListInput(pad, now);
        }
    }

    // ---------------------------------------------------------------- drawing

    std::string Title() {
        switch (s_view) {
            case ViewVote: return "Vote";
            case ViewStarting: return "Starting";
            case ViewResults: return "Results";
            default: return "Games";
        }
    }

    std::string Help(ULONGLONG now) {
        switch (s_view) {
            case ViewVote: {
                if (s_decided_at) return "";
                int left = (int)((kVoteTime - std::min(kVoteTime, now - s_view_at) + 999) / 1000);
                return std::to_string(left) + (left == 1 ? " second" : " seconds") +
                       (MCC::IsInGame() ? " \xC2\xB7 the winner ends the game you're playing" : "");
            }
            case ViewResults: return Games::Current().name;
            case ViewStarting: return "";
            default: return "Pick one, and it starts";
        }
    }

    Buttons Hints(ULONGLONG) {
        Buttons b;
        switch (s_view) {
            case ViewVote:
                b.a = {"A", "Vote"};
                b.b = {"B", "Back"};
                b.middle = {{"<>", "Choose"}};
                break;
            case ViewStarting:
                if (Games::Now() != Stage::Loading) b.b = {"B", "Cancel"};
                break;
            case ViewResults:
                b.a = {"A", Games::VoteAfter() ? "Vote on the next" : "Next game"};
                b.b = {"B", "Done"};
                b.x = {"X", "Play it again"};
                break;
            default:
                b.y = {"Y", Games::VoteAfter() ? "Vote after games: on" : "Vote after games: off"};
                b.x = {"X", "Vote now"};
                b.b = {"B", "Back"};
                b.a = {"A", s_sure_at ? "Yes, start" : "Start"};
                b.middle = {{"LB RB", "Blades"}};
        }
        return b;
    }

    static void DrawEmpty(ImDrawList* dl, const Box& page, float u) {
        Box box = page.Inset(page.w * 0.14f, page.h * 0.2f);
        Draw::Plate(dl, box, 16 * u, u);
        float x = box.x + 50 * u, w = box.w - 100 * u, y = box.y + 50 * u;
        y += Draw::Paragraph(dl, x, y, w, 40 * u, Draw::kInk, "No games yet") + 20 * u;
        Draw::Paragraph(dl, x, y, w, 32 * u, Draw::kSoft,
                        "Put them in alpha_ring/games, in Halo's own folder. They show up here by themselves.");
    }

    // One fact on the sheet, its name above it.
    static float Fact(ImDrawList* dl, float x, float y, float w, float u, const char* name, const std::string& value, ImU32 ink) {
        Draw::Text(dl, x, y, 24 * u, Draw::kSoft, name, Draw::Left, w);
        Draw::Text(dl, x, y + 27 * u, 32 * u, ink, value, Draw::Left, w);
        return 82 * u;
    }

    static void DrawList(ImDrawList* dl, const Box& page, float u) {
        auto games = Games::Games();
        if (games->empty()) return DrawEmpty(dl, page, u);
        int count = (int)games->size(), chosen = Index(*games);
        float list = page.w * 0.46f, h = 76 * u;
        int fit = std::max(1, (int)(page.h / h)), first = std::clamp(chosen - fit / 2, 0, std::max(0, count - fit));
        for (int i = first; i < std::min(count, first + fit); ++i) {
            auto& game = (*games)[i];
            Box box{page.x, page.y + (i - first) * h, list, h - 6 * u};
            if (i == chosen) Draw::Plate(dl, box, 10 * u, u);
            else Draw::Groove(dl, box.x, box.r(), box.b(), u);
            bool ok = game.problem.empty();
            const char* title = game.title >= 0 ? Games::Title(game.title).name : "";
            float right = box.r() - 18 * u;
            right -= Draw::Text(dl, right, box.y + 21 * u, 25 * u, ok ? IM_COL32(45, 51, 48, 215) : IM_COL32(160, 24, 18, 255),
                                ok ? title : "Doesn't work", Draw::Right);
            Draw::Text(dl, box.x + 20 * u, box.y + 13 * u, 35 * u, ok ? Draw::kInk : IM_COL32(45, 51, 48, 150), game.name,
                       Draw::Left, right - box.x - 38 * u);
        }
        if (fit < count) {
            float x = page.x + list + 8 * u, track = fit * h, thumb = track * fit / count;
            float y = page.y + (track - thumb) * first / (count - fit);
            dl->AddRectFilled({x, y}, {x + 6 * u, y + thumb}, IM_COL32(120, 60, 10, 190), 3 * u);
        }

        auto& game = (*games)[chosen];
        Box sheet{page.x + list + 34 * u, page.y, page.w - list - 34 * u, page.h};
        Draw::Plate(dl, sheet, 14 * u, u);
        float x = sheet.x + 32 * u, w = sheet.w - 64 * u, y = sheet.y + 24 * u;
        y += Draw::Paragraph(dl, x, y, w, 46 * u, Draw::kInk, game.name) + 2 * u;
        if (!game.by.empty()) Draw::Text(dl, x, y, 27 * u, Draw::kSoft, "by " + game.by, Draw::Left, w);
        y += 48 * u;
        if (!game.problem.empty()) {
            y += Draw::Paragraph(dl, x, y, w, 30 * u, IM_COL32(160, 24, 18, 255), game.problem) + 12 * u;
            Draw::Paragraph(dl, x, y, w, 26 * u, Draw::kSoft, "In " + game.file);
            return;
        }
        if (!game.how.empty()) y += Draw::Paragraph(dl, x, y, w, 31 * u, Draw::kInk, game.how) + 24 * u;
        int players = Split::Seats();
        bool fits = game.Fits(players);
        Fact(dl, x, y, w * 0.48f, u, "Game", Games::Title(game.title).name, Draw::kInk);
        y += Fact(dl, x + w * 0.5f, y, w * 0.5f, u, "Players",
                  Players(game) + (fits ? "" : ", you're " + std::to_string(players)),
                  fits ? Draw::kInk : IM_COL32(170, 92, 0, 255));
        if (!Games::Title(game.title).map_files && players > Split::kGameSeats)
            Draw::Paragraph(dl, x, y, w, 27 * u, IM_COL32(170, 92, 0, 255), "This Halo takes four: the first four play.");
        if (s_sure_at) {
            float th = 84 * u;
            Box ask{sheet.x + 20 * u, sheet.b() - th - 20 * u, sheet.w - 40 * u, th};
            dl->AddRectFilled({ask.x, ask.y}, {ask.r(), ask.b()}, IM_COL32(255, 244, 214, 255), 10 * u);
            dl->AddRect({ask.x, ask.y}, {ask.r(), ask.b()}, IM_COL32(224, 148, 15, 255), 10 * u, 0, 3 * u);
            Draw::Paragraph(dl, ask.x + 16 * u, ask.y + 8 * u, ask.w - 32 * u, 28 * u, Draw::kInk,
                            "This ends the game you're playing. Press A again to start.", Draw::Center);
        }
    }

    static void DrawVote(ImDrawList* dl, const Box& page, float u) {
        int count = (int)s_choices.size();
        float gap = 22 * u, w = (page.w - gap * (count - 1)) / count;
        for (int i = 0; i < count; ++i) {
            auto& game = s_choices[i];
            Box box{page.x + i * (w + gap), page.y + 6 * u, w, page.h - 12 * u};
            bool won = s_decided_at && i == s_winner, lost = s_decided_at && !won;
            Draw::Shadow(dl, box, 16 * u, 10 * u);
            dl->AddRectFilled({box.x, box.y}, {box.r(), box.b()}, IM_COL32_WHITE, 16 * u);
            float bar = 58 * u;
            Draw::Rect(dl, {box.x, box.y, box.w, bar}, lost ? Draw::kSilver : Draw::kGreen, 16 * u, Draw::Top);
            bool again = game.file == Games::Current().file;
            Draw::Text(dl, box.x + w * 0.5f, box.y + 12 * u, 28 * u, IM_COL32_WHITE,
                       won ? "Next up" : again ? "Again" : Games::Title(game.title).name, Draw::Center, w - 20 * u);
            float x = box.x + 20 * u, in = w - 40 * u, y = box.y + bar + 18 * u;
            y += Draw::Paragraph(dl, x, y, in, 40 * u, Draw::kInk, game.name, Draw::Center) + 12 * u;
            float floor = box.b() - 190 * u;
            std::string how = game.how;
            while (!how.empty() && y + Draw::Paragraph(nullptr, 0, 0, in, 26 * u, 0, how + "...") > floor) {
                size_t cut = how.find_last_of(' ');
                how.resize(cut == how.npos ? 0 : cut);
            }
            if (!how.empty())
                Draw::Paragraph(dl, x, y, in, 26 * u, Draw::kSoft, how.size() < game.how.size() ? how + "..." : how, Draw::Center);
            if (lost) dl->AddRectFilled({box.x, box.y}, {box.r(), box.b()}, IM_COL32(120, 90, 50, 120), 16 * u);
            if (won) dl->AddRect({box.x - 3 * u, box.y - 3 * u}, {box.r() + 3 * u, box.b() + 3 * u}, IM_COL32_WHITE, 19 * u, 0, 8 * u);

            // everyone's marker: filled once it's their vote
            std::vector<int> here;
            for (int seat = 0; seat < kMaxSeats; ++seat)
                if (Votes(seat) && s_ballots[seat].at == i) here.push_back(seat);
            float d = 48 * u, gap_x = 8 * u, line = box.b() - 136 * u;
            for (size_t first = 0; first < here.size(); line += d + 7 * u) {
                size_t end = first;
                float width = -gap_x;
                while (end < here.size() && (end == first || width + gap_x + BadgeWidth(d, here[end]) <= w - 24 * u))
                    width += gap_x + BadgeWidth(d, here[end++]);
                for (float x = box.x + (w - width) * 0.5f; first < end; ++first)
                    x += Badge(dl, x, line, d, here[first], s_ballots[here[first]].cast) + gap_x;
            }
        }
    }

    static void DrawStarting(ImDrawList* dl, const Box& page, float u, ULONGLONG now) {
        auto game = Games::Current();
        Box box = page.Inset(page.w * 0.1f, page.h * 0.06f);
        Draw::Plate(dl, box, 18 * u, u);
        float x = box.x + 60 * u, w = box.w - 120 * u, y = box.y + 46 * u;
        y += Draw::Paragraph(dl, x, y, w, 68 * u, Draw::kInk, game.name, Draw::Center) + 4 * u;
        std::string from = Games::Title(game.title).name;
        if (!game.by.empty()) from += " \xC2\xB7 by " + game.by;
        Draw::Text(dl, box.x + box.w * 0.5f, y, 32 * u, Draw::kSoft, from, Draw::Center, w);
        y += 76 * u;
        if (!game.how.empty()) Draw::Paragraph(dl, x, y, w, 40 * u, Draw::kInk, game.how, Draw::Center);

        auto stage = Games::Now();
        const char* doing = stage == Stage::Leaving ? "Ending the last game"
                          : stage == Stage::Waiting ? "Getting Halo ready" : "Loading";
        float cx = box.x + box.w * 0.5f, by = box.b() - 96 * u;
        Draw::Text(dl, cx, by, 32 * u, Draw::kSoft, doing, Draw::Center);
        for (int i = 0; i < 4; ++i) { // the console's four lights, one after the other
            bool lit = (int)(now / 300 % 4) == i;
            dl->AddCircleFilled({cx + (i - 1.5f) * 34 * u, by + 58 * u}, 9 * u, lit ? IM_COL32(95, 154, 18, 255) : IM_COL32(150, 158, 150, 255));
        }
    }

    static void DrawResults(ImDrawList* dl, const Box& page, float u) {
        auto results = Games::LastResults();
        int count = (int)results.scores.size();
        if (!count) return;
        float y = page.y;
        if (results.teams) {
            int total[2] = {};
            for (auto& s : results.scores)
                if (s.team == 0 || s.team == 1) total[s.team] += s.score;
            float h = 74 * u, w = (page.w - 20 * u) * 0.5f;
            int first = total[1] > total[0];
            for (int k = 0; k < 2; ++k) {
                int team = k ? 1 - first : first;
                Box box{page.x + k * (w + 20 * u), y, w, h};
                Draw::Rect(dl, box, TeamFill(team), 12 * u);
                Draw::Text(dl, box.x + 24 * u, y + 14 * u, 38 * u, IM_COL32_WHITE, TeamName(team));
                Draw::Text(dl, box.r() - 24 * u, y + 10 * u, 44 * u, IM_COL32_WHITE, std::to_string(total[team]), Draw::Right);
            }
            y += h + 14 * u;
        }
        static constexpr struct { const char* name; float at; } kColumns[] = {
            {"Score", 0.60f}, {"Kills", 0.72f}, {"Assists", 0.85f}, {"Deaths", 0.98f}};
        for (auto& c : kColumns) Draw::Engraved(dl, page.x + page.w * c.at, y, 27 * u, c.name, Draw::Right);
        y += 42 * u;
        float h = std::min(78 * u, (page.b() - y) / count), text = std::min(36 * u, h * 0.5f);
        for (int i = 0; i < count; ++i) {
            auto& s = results.scores[i];
            Box box{page.x, y + i * h, page.w, h - 6 * u};
            Draw::Plate(dl, box, 10 * u, u, s.place == 0);
            float mid = box.y + box.h * 0.5f, ty = mid - text * 0.6f;
            if (results.teams && (s.team == 0 || s.team == 1))
                Draw::Rect(dl, {box.x, box.y, 12 * u, box.h}, TeamFill(s.team), 5 * u);
            Draw::Text(dl, box.x + 60 * u, ty, text, Draw::kInk, std::to_string(s.place + 1), Draw::Center);
            if (s.seat >= 0) Draw::Helmet(dl, box.x + 128 * u, mid, box.h * 0.78f, s_who[s.seat].color);
            float named = Draw::Text(dl, box.x + 180 * u, ty, text, Draw::kInk, s.seat >= 0 ? s_who[s.seat].name : "Someone else");
            if (s.seat >= 0) Draw::Text(dl, box.x + 200 * u + named, mid - text * 0.42f, text * 0.7f, Draw::kSoft, s_who[s.seat].tag);
            int values[] = {s.score, s.kills, s.assists, s.deaths};
            for (int c = 0; c < 4; ++c)
                Draw::Text(dl, page.x + page.w * kColumns[c].at, ty, text, Draw::kInk, std::to_string(values[c]), Draw::Right);
        }
    }

    void Render(ImDrawList* dl, const Box& page, float u, ULONGLONG now) {
        switch (s_view) {
            case ViewVote: DrawVote(dl, page, u); break;
            case ViewStarting: DrawStarting(dl, page, u, now); break;
            case ViewResults: DrawResults(dl, page, u); break;
            default: DrawList(dl, page, u);
        }
    }
}
