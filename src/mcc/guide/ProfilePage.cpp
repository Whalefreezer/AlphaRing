#define NOMINMAX
#include "ProfilePage.h"

#include "common.h"

#include "mcc/mcc.h"
#include "mcc/settings/MenuSettings.h"

#include <algorithm>
#include <cmath>

namespace MCC::Guide::ProfilePage {
    namespace Settings = AlphaRing::MenuSettings;
    using MCC::Splitscreen::kMaxSeats;
    using Settings::kLongestName;
    using Settings::kLongestTag;

    enum class Entry { None, Name, Tag };
    struct State {
        bool choosing = false; // with a profile already: the list, for another
        Entry entry = Entry::None;
        bool creating = false; // what's typed is for a new profile
        std::string name, tag;
        int key = 0, columns = 10;
        const void* sure = nullptr; // A pressed once: on a profile someone has, or this profile, to delete it
        ULONGLONG sure_at = 0;
    };
    static State s_states[kMaxSeats];

    void Reset(int seat) { s_states[seat] = {}; }

    static Settings::Seat& SeatAt(int seat) { return Settings::State().seats[seat]; }

    // ---------------------------------------------------------------- the rows

    std::vector<Row> Rows(int seat) {
        auto& s = s_states[seat];
        if (s.sure && GetTickCount64() - s.sure_at > 6000) s.sure = nullptr;
        auto mine = SeatAt(seat).profile;
        std::vector<Row> rows;
        if (mine && !s.choosing) {
            auto& person = mine->person;
            rows.push_back({RowId::Name, "Name", person.name, false, 0, "A"});
            rows.push_back({RowId::Tag, "Tag", person.tag.empty() ? "None" : person.tag, false, 0, "A"});
            rows.push_back({RowId::UsualTeam, "Usual team", person.usual_team < 0 ? "Either" : TeamName(person.usual_team), true});
            rows.push_back({RowId::ChooseProfile, "Change profile", "", false, 0, "A"});
            rows.push_back({RowId::Guest, "Play as a guest", "", false, 0, "A"});
            rows.push_back({RowId::DeleteProfile, s.sure == mine ? "Gone for good?" : "Delete profile",
                            s.sure == mine ? "Yes" : "", false, 0, "A"});
            return rows;
        }
        for (auto& profile : Settings::People()) {
            if (profile.get() == mine) continue;
            int at = Settings::SeatOfProfile(*profile);
            Row row{RowId::Person, profile->person.name, profile->person.tag};
            if (s.sure == profile.get()) row.value = "Swap seats?", row.button = "A";
            else if (at >= 0) row.value = "Is player " + std::to_string(at + 1);
            row.person = profile.get();
            rows.push_back(row);
        }
        // those nobody plays as come first
        std::stable_partition(rows.begin(), rows.end(), [](const Row& row) { return Settings::SeatOfProfile(*(Settings::Profile*)row.person) < 0; });
        rows.push_back({RowId::NewProfile, "New profile", "", false, 0, "A"});
        return rows;
    }

    static void StartTyping(State& s, Entry entry) {
        s.entry = entry;
        s.key = 0;
        s.sure = nullptr;
    }

    Did Press(int seat, const Row& row, ULONGLONG now) {
        auto& s = s_states[seat];
        auto& here = SeatAt(seat);
        const auto choose = [&](Settings::Profile* profile) {
            int other = profile ? Settings::SeatOfProfile(*profile) : -1;
            Settings::Choose(seat, profile);
            if (other >= 0) Reset(other);
            Reset(seat);
            MarkChanged(true);
            return Did::Chose;
        };
        switch (row.id) {
            case RowId::Person: {
                auto profile = (Settings::Profile*)row.person;
                if (Settings::SeatOfProfile(*profile) >= 0 && s.sure != profile) { // someone else has it
                    s.sure = profile;
                    s.sure_at = now;
                    return Did::Something;
                }
                return choose(profile);
            }
            case RowId::Guest:
                return choose(nullptr);
            case RowId::NewProfile:
                s.creating = true;
                s.name.clear();
                StartTyping(s, Entry::Name);
                return Did::Something;
            case RowId::Name:
            case RowId::Tag:
                s.creating = false;
                s.name = here.person().name;
                s.tag = here.person().tag;
                StartTyping(s, row.id == RowId::Name ? Entry::Name : Entry::Tag);
                return Did::Something;
            case RowId::ChooseProfile:
                s = {};
                s.choosing = true;
                return Did::Something;
            case RowId::DeleteProfile:
                if (s.sure != here.profile) {
                    s.sure = here.profile;
                    s.sure_at = now;
                    return Did::Something;
                }
                Settings::Delete(*here.profile);
                Reset(seat);
                MarkChanged(true);
                return Did::Chose;
            case RowId::UsualTeam:
                return ProfilePage::Turn(seat, row.id, 1) ? Did::Something : Did::Nothing;
            default:
                return Did::Nothing;
        }
    }

    bool Turn(int seat, RowId row, int step) {
        auto& here = SeatAt(seat);
        if (row != RowId::UsualTeam || !here.profile) return false;
        int& team = here.profile->person.usual_team;
        team = (team + 1 + step + 3) % 3 - 1;
        here.team_due = team >= 0;
        MarkChanged(false);
        return true;
    }

    // ---------------------------------------------------------------- typing

    static constexpr char kLetters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    static constexpr int kLetterCount = (int)sizeof(kLetters) - 1;
    enum Key { KeySpace = kLetterCount, KeyDelete, KeyDone }; // after the letters; a tag has no space

    static bool IsTag(const State& s) { return s.entry == Entry::Tag; }
    static std::vector<int> Keys(const State& s) {
        std::vector<int> keys(kLetterCount);
        for (int i = 0; i < kLetterCount; ++i) keys[i] = i;
        if (!IsTag(s)) keys.push_back(KeySpace);
        keys.push_back(KeyDelete);
        keys.push_back(KeyDone);
        return keys;
    }

    bool Typing(int seat) { return seat >= 0 && seat < kMaxSeats && s_states[seat].entry != Entry::None; }

    void Type(int seat, char c) {
        auto& s = s_states[seat];
        auto& text = IsTag(s) ? s.tag : s.name;
        bool room = (int)text.size() < (IsTag(s) ? kLongestTag : kLongestName);
        if (c == '\b') {
            if (text.empty()) return;
            do text.pop_back(); while (!text.empty() && ((unsigned char)text.back() & 0xC0) == 0x80); // a whole one
        } else if (c == ' ') {
            if (IsTag(s) || !room || text.empty() || text.back() == ' ') return Play(SndDenied);
            text += ' ';
        } else {
            if (!room) return Play(SndDenied);
            // names are written as names are: Anna B
            bool first = IsTag(s) || text.empty() || text.back() == ' ';
            text += (char)(first ? toupper(c) : tolower(c));
        }
        Play(SndMove);
    }

    static Did Done(int seat) {
        auto& s = s_states[seat];
        auto profile = SeatAt(seat).profile;
        if (s.entry == Entry::Name) {
            while (!s.name.empty() && s.name.back() == ' ') s.name.pop_back();
            if (s.name.empty()) return Notice("Type a name first."), Did::Something;
            if (Settings::NameTaken(s.name, s.creating ? nullptr : profile))
                return Notice("There's a " + s.name + " already."), Did::Something;
            if (s.creating) {
                s.tag = Settings::SuggestTag(s.name);
                StartTyping(s, Entry::Tag);
                s.key = (int)Keys(s).size() - 1; // it may well do as it is
                return Play(SndSelect), Did::Something;
            }
        }
        bool created = s.creating;
        if (created) Settings::Create(seat, s.name, s.tag);
        else if (profile && IsTag(s)) Settings::SetTag(profile->person, s.tag);
        else if (profile) profile->person.name = s.name;
        Settings::ApplyPlayer(seat);
        Reset(seat);
        MarkChanged(true);
        Play(SndSelect);
        return created ? Did::Chose : Did::Something;
    }

    static void Back(State& s) {
        if (s.creating && IsTag(s)) StartTyping(s, Entry::Name);
        else s.entry = Entry::None, s.creating = false;
        Play(SndPage);
    }

    Did Input(int seat, Pad& pad) {
        auto& s = s_states[seat];
        if (s.entry == Entry::None) {
            if (!s.choosing || !(pad.pressed & XINPUT_GAMEPAD_B)) return Did::Nothing;
            Reset(seat);
            Play(SndPage);
            return Did::Something;
        }
        auto keys = Keys(s);
        int count = (int)keys.size(), columns = s.columns, rows = (count + columns - 1) / columns;
        if (pad.x || pad.y) {
            int row = s.key / columns, column = s.key % columns;
            const auto last = [&](int r) { return std::min(columns, count - r * columns) - 1; };
            if (pad.x) column = (column + pad.x + last(row) + 1) % (last(row) + 1);
            if (pad.y) row = (row + pad.y + rows) % rows, column = std::min(column, last(row));
            s.key = row * columns + column;
            Play(SndMove);
        }
        int key = keys[std::clamp(s.key, 0, count - 1)];
        bool a = pad.pressed & XINPUT_GAMEPAD_A;
        if ((pad.pressed & XINPUT_GAMEPAD_START) || (a && key == KeyDone)) return Done(seat);
        if (pad.pressed & XINPUT_GAMEPAD_B) Back(s);
        else if ((pad.pressed & XINPUT_GAMEPAD_X) || (a && key == KeyDelete)) Type(seat, '\b');
        else if ((pad.pressed & XINPUT_GAMEPAD_Y) || (a && key == KeySpace)) Type(seat, ' ');
        else if (a) Type(seat, kLetters[key]);
        return Did::Something;
    }

    void Draw(ImDrawList* dl, const Draw::Box& box, float text, int seat, bool card, ULONGLONG now) {
        auto& s = s_states[seat];
        auto keys = Keys(s);
        int count = (int)keys.size();

        // what's typed, on a line of its own
        auto& typed = IsTag(s) ? s.tag : s.name;
        const char* caption = IsTag(s) ? "Your tag" : "Your name";
        float line = text * 1.7f, left = box.x + text * 0.5f, x = left;
        dl->AddRectFilled({box.x, box.y}, {box.r(), box.y + line}, IM_COL32(255, 255, 255, 235), text * 0.3f);
        dl->AddRect({box.x, box.y}, {box.r(), box.y + line}, IM_COL32(120, 130, 124, 255), text * 0.3f, 0, 1.5f);
        if (typed.empty()) Draw::Text(dl, x + text * 0.3f, box.y + text * 0.22f, text, IM_COL32(89, 97, 91, 170), caption);
        else x += Draw::Text(dl, x, box.y + text * 0.22f, text, Draw::kInk, typed, Draw::Left, box.w - text);
        if (now / 500 % 2) dl->AddRectFilled({x + 2, box.y + text * 0.3f}, {x + 2 + std::max(2.0f, text * 0.08f), box.y + line - text * 0.3f}, Draw::kInk);
        std::string left_over = std::to_string((IsTag(s) ? kLongestTag : kLongestName) - (int)typed.size());
        Draw::Text(dl, box.r() - text * 0.4f, box.y + text * 0.4f, text * 0.75f, Draw::kSoft, left_over, Draw::Right);

        // the hints, a line at the bottom, then the letters in what's left: about as wide as high
        // In a card of nine they go, for letters large enough to read: every hint has its key.
        float hint = box.h < text * 8 ? 0 : text * 1.05f;
        if (hint) MCC::Guide::Hints(dl, box.x + box.w * 0.5f, box.b() - hint, hint, box.w, card ? Draw::kInk : IM_COL32(252, 253, 250, 255),
                                    {{"X", "Delete"}, {"B", "Back"}, {"START", IsTag(s) && s.creating ? "Create" : s.creating ? "Next" : "Done"}}, true);
        float top = box.y + line + text * 0.25f, room = box.b() - hint - text * 0.3f - top;
        int columns = 7;
        float best = 1e9f;
        for (int c : {6, 7, 8, 10, 13}) {
            float shape = (box.w / c) / (room / ((count + c - 1) / c)), off = std::abs(std::log(shape / 1.25f));
            if (off < best) best = off, columns = c;
        }
        s.columns = columns;
        int rows = (count + columns - 1) / columns;
        float w = box.w / columns, h = std::min(room / rows, w * 1.3f), size = std::min(h * 0.72f, w * 0.72f);
        for (int i = 0; i < count; ++i) {
            Draw::Box key{box.x + (i % columns) * w, top + (i / columns) * h, w - 2, h - 2};
            bool chosen = i == s.key;
            if (chosen) Draw::Rect(dl, key, Draw::kGreen, std::min(w, h) * 0.18f);
            const char letter[2] = {keys[i] < kLetterCount ? kLetters[keys[i]] : '\0', 0};
            std::string label = keys[i] == KeySpace ? "_" : keys[i] == KeyDelete ? "<" : keys[i] == KeyDone ? "OK" : letter;
            float fit = std::min(size, size * (w * 0.86f) / std::max(1.0f, Draw::Width(size, label)));
            Draw::Text(dl, key.x + key.w * 0.5f, key.y + (key.h - fit * 1.25f) * 0.5f, fit, chosen ? IM_COL32_WHITE : Draw::kInk, label, Draw::Center);
        }
    }
}
