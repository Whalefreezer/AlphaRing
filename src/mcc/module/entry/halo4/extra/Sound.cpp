#include "Extra.h"

#include <cstring>
#include <mutex>

// Halo 4's sounds are played by Wwise, which knows eight listeners. The game places the first four at its users' cameras
// and tells every sound who of them listens; the others here are the extra players'. (A ninth player hears what the rest
// do.)
namespace Halo4::Entry::Extra {
    EntryFeature("Halo 4 extra players: sound", OFFSET_HALO4_PF_LISTENER_SET, OFFSET_HALO4_PV_LISTENERS);
    static const bool s_part = Part(entry_feature_offsets);

    constexpr int kListeners = 8;
    struct Listener { float forward[3], up[3], position[3]; };
    static std::mutex s_mutex;
    static Listener s_listeners[kListeners - kUsers];
    static bool s_listens[kListeners - kUsers];

    void ClearEars() {
        std::lock_guard<std::mutex> lock(s_mutex);
        memset(s_listens, 0, sizeof(s_listens));
    }

    void Listen(int extra, const unsigned char* observer) {
        if (extra >= kListeners - kUsers) return;
        auto camera = (const float*)(observer + kObserverCamera);
        std::lock_guard<std::mutex> lock(s_mutex);
        const auto set = [](float (&to)[3], const float* from) { to[0] = -from[0], to[1] = from[1], to[2] = from[2]; }; // left-handed
        set(s_listeners[extra].position, camera);
        set(s_listeners[extra].forward, camera + 10);
        set(s_listeners[extra].up, camera + 13);
        s_listens[extra] = true;
    }

    Halo4SplitscreenEntry(entry_listeners, OFFSET_HALO4_PF_LISTENERS_UPDATE, void, listeners_update, bool all) {
        ((listeners_update_t)entry_listeners.m_pOriginal)(all);
        if (t_bank >= 0 || !Available() || !Multiplayer(Data())) return;
        std::lock_guard<std::mutex> lock(s_mutex);
        for (int i = 0; i < kListeners - kUsers; ++i) {
            if (!s_listens[i]) continue;
            Call(OFFSET_HALO4_PF_LISTENER_SET, (const void*)&s_listeners[i], kUsers + i);
            *At<unsigned>(OFFSET_HALO4_PV_LISTENERS) |= 1u << (kUsers + i);
        }
    }
}
