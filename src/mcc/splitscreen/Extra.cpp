#include "Extra.h"

#include "Splitscreen.h"

#include "common.h"

#include "global/Global.h"
#include "input/Input.h"
#include "mcc/CGameManager.h"
#include "mcc/settings/MenuSettings.h"

#include <algorithm>
#include <atomic>
#include <cstring>

namespace MCC::Splitscreen::Extra {
    static std::atomic<int> s_wanted{0};
    static std::atomic<int> s_pads[kExtras];
    static std::atomic<ULONGLONG> s_hosted_at{0};

    static SRWLOCK s_lock = SRWLOCK_INIT; // s_settings; an SRW lock as in Hud.cpp
    static Settings s_settings[kExtras];

    void Publish() {
        auto& state = AlphaRing::MenuSettings::State();
        for (int extra = 0; extra < kExtras; ++extra) {
            int seat = kGameSeats + extra;
            s_pads[extra] = state.seats[seat].pad;
            auto own = CGameManager::get_profile(seat);
            auto look = CGameManager::get_profile(AlphaRing::MenuSettings::SharesPlayerOne(seat) ? 0 : seat);
            auto profile = look->profile;
            memcpy(profile.ServiceTag, own->profile.ServiceTag, sizeof(profile.ServiceTag)); // never player 1's
            auto& kept = s_settings[extra]; // written on this thread only
            wchar_t name[sizeof(kept.name) / sizeof(wchar_t)] = {};
            wcsncpy_s(name, own->name, _TRUNCATE);
            if (kept.version && kept.id == own->id && kept.team == state.seats[seat].team && !wcscmp(kept.name, name) &&
                !memcmp(&kept.profile, &profile, sizeof(kept.profile)) &&
                !memcmp(&kept.mapping, &look->mapping, sizeof(kept.mapping)))
                continue;
            AcquireSRWLockExclusive(&s_lock);
            ++kept.version;
            kept.id = own->id;
            kept.team = state.seats[seat].team;
            memcpy(kept.name, name, sizeof(name));
            memcpy(&kept.profile, &profile, sizeof(kept.profile));
            memcpy(&kept.mapping, &look->mapping, sizeof(kept.mapping));
            ReleaseSRWLockExclusive(&s_lock);
        }
        s_wanted = std::max(state.playerCount - kGameSeats, 0); // last: a new player's controller and settings come first
    }

    // A match that ends, or a map that loads, stops saying so.
    bool Hosted() { return GetTickCount64() - s_hosted_at < 1500; }
    void Host() { s_hosted_at = GetTickCount64(); }

    int ShownSeats() {
        int seats = Seats();
        return Hosted() ? seats : std::min(seats, kGameSeats);
    }

    int Wanted() { return AlphaRing::Global::MCC::Splitscreen()->b_override ? s_wanted.load() : 0; }

    bool Read(int extra, XINPUT_GAMEPAD& gamepad) {
        XINPUT_STATE state;
        bool there = extra >= 0 && extra < kExtras && ReadForGame(s_pads[extra], &state);
        gamepad = there ? state.Gamepad : XINPUT_GAMEPAD{};
        return there;
    }

    void Rumble(int extra, const XINPUT_VIBRATION& vibration) {
        if (int pad = extra >= 0 && extra < kExtras ? s_pads[extra].load() : kNoPad; pad >= 0) {
            auto copy = vibration;
            AlphaRing::Input::SetState(pad, &copy);
        }
    }

    bool Changed(int extra, unsigned version, Settings& settings) {
        if (extra < 0 || extra >= kExtras) return false;
        AcquireSRWLockShared(&s_lock);
        bool changed = s_settings[extra].version != version;
        if (changed) memcpy(&settings, &s_settings[extra], sizeof(settings));
        ReleaseSRWLockShared(&s_lock);
        return changed;
    }
}
