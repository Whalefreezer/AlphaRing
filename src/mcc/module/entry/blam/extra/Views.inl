// Part of a game's extra/Views.cpp, after its Extra.h. That gives:
//   kNeeds, kNeedsUser, kNeeded    where in EXTRA_VIEW_NEEDS what the last view needs is, its user, and each user's
//   kLightSets, kLightEntries      the memory of hidden lights: one for each user or one for all, and for how many
//   EXTRA_ENTRIES                  the game's EntrySet*
//   kExposureSize, kExposureNext   a user's part of the state in SlotExposure, and where the next frame's number is in it
//   EXTRA_D3D_DEVICE, _HIDDEN_WALLS, _HIDDEN_LIGHTS, _VIEW_NEEDS, _QUERY_NEW, _TEXTURE_READABLE,
//   _EXPOSURE_ADAPT, _EXPOSURE_KEEP   offsets; without _HIDDEN_WALLS the game has no such memory of walls, without
//   _QUERY_NEW no function for it
//   or, where the game keeps the readable copy with its texture, for _TEXTURE_READABLE: EXTRA_COPY_ID (what it's kept
//   under), _EXPOSURE_COPY (makes it), _SURFACE (a surface by number), ID3D11Resource* TextureOf(const int* surface)
//
// The thread that draws: while a bank's views are drawn, a Kept lives.

#include "common.h"

#include <algorithm>
#include <cstring>
#include <d3d11.h>

namespace EXTRA_NAMESPACE {
    static ID3D11Device* Device() { return *At<ID3D11Device*>(EXTRA_D3D_DEVICE); }

    // ---- what the renderer remembers of a user from one frame to the next
    //
    // It knows only four: whether each wall piece and each light was hidden from them when it last asked the graphics card.
    // Each bank has a set of its own; with one for all, what is hidden from player 5 went missing now and then for player 1.
    namespace Memory {
        constexpr int kEntries = 0xFFD, kEntrySize = 16, kKeysSize = kEntries * 4; // the walls: entries with their query,
        constexpr int kWalls = 0x147CC; // who has each (FFFFFFFF: free), a bit for each entry a user has, how many
        constexpr int kLightEntrySize = 0x28, kTable = kLightEntries * 2;
        constexpr int kTables = 8 + kLightEntries * kLightEntrySize, kLights = kTables + 2 * kTable; // how many, entries, two tables of indices
        struct Set {
            alignas(16) unsigned char walls[kWalls];
            alignas(16) unsigned char lights[kLightSets][kLights];
            int needs, user, needed[kUsers]; // what the last view drew needs, whose that was; each user's
        };
        static Set s_sets[kBanks];
        static void* s_device = nullptr;

        static void Swap(int bank) {
            auto& set = s_sets[bank];
            const auto swap = [](unsigned char* theirs, int size, unsigned char* own) { std::swap_ranges(own, own + size, theirs); };
#ifdef EXTRA_HIDDEN_WALLS
            swap(set.walls, sizeof(set.walls), At<unsigned char>(EXTRA_HIDDEN_WALLS));
#endif
            swap(set.lights[0], sizeof(set.lights), At<unsigned char>(EXTRA_HIDDEN_LIGHTS));
            std::swap(set.needs, *At<int>(EXTRA_VIEW_NEEDS, kNeeds)), std::swap(set.user, *At<int>(EXTRA_VIEW_NEEDS, kNeedsUser));
            std::swap_ranges(set.needed, set.needed + kUsers, At<int>(EXTRA_VIEW_NEEDS, kNeeded));
        }

        // Outside of a swap. As the game does when it has a new device; the queries stay for as long as that.
        static void Ready() {
            if (s_device == Device()) return;
#ifdef EXTRA_QUERY_NEW
            const auto new_query = [](unsigned char* entry) { Call(EXTRA_QUERY_NEW, (void*)entry); }; // lets go of the old
#else
            const auto new_query = [](unsigned char* entry) {
                auto& query = *(ID3D11Query**)(entry + 8);
                if (query) query->Release(), query = nullptr;
                D3D11_QUERY_DESC desc = {D3D11_QUERY_OCCLUSION, 0};
                Device()->CreateQuery(&desc, &query);
            };
#endif
            for (auto& set : s_sets) {
#ifdef EXTRA_HIDDEN_WALLS
                for (int i = 0; i < kEntries; ++i) {
                    memset(set.walls + i * kEntrySize, 0, 8);
                    new_query(set.walls + i * kEntrySize);
                }
                auto keys = set.walls + kEntries * kEntrySize;
                memset(keys, 0xFF, kKeysSize);
                memset(keys + kKeysSize, 0, kWalls - kEntries * kEntrySize - kKeysSize);
#endif
                for (auto& lights : set.lights) {
                    *(int*)lights = 0;
                    for (int i = 0; i < kLightEntries; ++i) new_query(lights + i * kLightEntrySize + 0x10);
                    memset(lights + kTables, 0, kTable), memset(lights + kTables + kTable, 0xFF, kTable);
                }
                set.needs = set.user = 0, memset(set.needed, 0, sizeof(set.needed));
            }
            s_device = Device();
        }
    }

    // ---- brightness
    //
    // How bright a view turned out is read back three frames later, from one of 16 textures all views take in turn: enough
    // for four views, not for six. So what is kept for reading is the view's own: three for each.
    namespace Exposure {
        constexpr int kSize = kExposureSize, kNext = kExposureNext, kFrames = 3;
#ifdef EXTRA_TEXTURE_READABLE
        using Copy = ID3D11Texture2D;
#else
        using Copy = IUnknown; // the game's own holder of it, which hangs on the texture
#endif
        static Copy* s_own[1 + kBanks][kUsers][kFrames];
        static ID3D11Device* s_device = nullptr;
        static unsigned char s_kept[kBanks][kUsers * kSize]; // the game keeps the rest of it in its state, for four
        static bool s_has_kept[kBanks];

        static thread_local Copy** s_slot = nullptr; // while Adapt or Keep runs: the view's own

        static Copy** Slot(unsigned char* exposure) {
            if (Device() != s_device) {
                for (auto& bank : s_own) for (auto& user : bank) for (auto& texture : user)
                    if (texture) texture->Release(), texture = nullptr;
                s_device = Device();
            }
            auto at = exposure - Data()[SlotExposure];
            int next = *(int*)(exposure + kNext);
            return at >= 0 && at < kUsers * kSize && next >= 0 && next < kFrames ?
                   &s_own[1 + t_bank][at / kSize][next] : nullptr;
        }

#ifdef EXTRA_TEXTURE_READABLE
        static thread_local bool s_keeps = false;

        EXTRA_ENTRY(entry_readable, EXTRA_TEXTURE_READABLE, ID3D11Resource*, texture_readable, void* texture) {
            auto theirs = ((texture_readable_t)entry_readable.m_pOriginal)(texture);
            if (!s_slot) return theirs;
            if (!*s_slot && s_keeps && theirs) { // made like the game's
                D3D11_TEXTURE2D_DESC desc;
                ((ID3D11Texture2D*)theirs)->GetDesc(&desc);
                s_device->CreateTexture2D(&desc, nullptr, s_slot);
            }
            return *s_slot ? *s_slot : theirs;
        }

        EXTRA_ENTRY(entry_adapt, EXTRA_EXPOSURE_ADAPT, void, exposure_adapt, void* settings, unsigned char* exposure,
                   unsigned flags, float a, float b, float c, float d) {
            s_slot = Slot(exposure), s_keeps = false;
            ((exposure_adapt_t)entry_adapt.m_pOriginal)(settings, exposure, flags, a, b, c, d);
            s_slot = nullptr;
        }

        EXTRA_ENTRY(entry_keep, EXTRA_EXPOSURE_KEEP, void, exposure_keep, unsigned char* exposure, int surface) {
            s_slot = Slot(exposure), s_keeps = true;
            ((exposure_keep_t)entry_keep.m_pOriginal)(exposure, surface);
            s_slot = nullptr;
        }
#else
        // The view's own holder hangs on the texture while the game copies to it, or reads it.
        template <class F> static void With(const int* surface, F&& run) {
            ID3D11Resource* texture = s_slot ? TextureOf(surface) : nullptr;
            if (!texture) return run();
            auto& id = *At<GUID>(EXTRA_COPY_ID);
            const auto get = [&] {
                IUnknown* held = nullptr;
                UINT size = sizeof(held);
                texture->GetPrivateData(id, &size, &held);
                return held; // ours to let go of
            };
            auto theirs = get();
            texture->SetPrivateDataInterface(id, *s_slot);
            run();
            if (*s_slot) (*s_slot)->Release();
            *s_slot = get(); // the first time, the game has made it
            texture->SetPrivateDataInterface(id, theirs);
            if (theirs) theirs->Release();
            texture->Release();
        }

        EXTRA_ENTRY(entry_copy, EXTRA_EXPOSURE_COPY, void, exposure_copy, int* surface) {
            With(surface, [&] { ((exposure_copy_t)entry_copy.m_pOriginal)(surface); });
        }

        EXTRA_ENTRY(entry_adapt, EXTRA_EXPOSURE_ADAPT, void, exposure_adapt, void* settings, unsigned char* exposure,
                   unsigned flags, float a, float b, float c, float d) {
            s_slot = Slot(exposure);
            int number = s_slot ? *(int*)(exposure + kNext - kFrames * 4 - 4 + *(int*)(exposure + kNext) * 4) : kNone, surface = 0;
            if (number == kNone) s_slot = nullptr;
            else Call(EXTRA_SURFACE, (int*)&surface, number);
            With(&surface, [&] { ((exposure_adapt_t)entry_adapt.m_pOriginal)(settings, exposure, flags, a, b, c, d); });
            s_slot = nullptr;
        }

        EXTRA_ENTRY(entry_keep, EXTRA_EXPOSURE_KEEP, int, exposure_keep, int from, unsigned char* exposure, int to, int to_too, bool keeps) {
            s_slot = Slot(exposure);
            int result = ((exposure_keep_t)entry_keep.m_pOriginal)(from, exposure, to, to_too, keeps);
            s_slot = nullptr;
            return result;
        }
#endif
    }

    // The match is over and the game's DLL goes: what's kept points into it, and is of that match. The next comes afresh.
    static unsigned s_match = 1;
    static void Forget() {
        for (auto& bank : Exposure::s_own) for (auto& user : bank) for (auto& copy : user)
            if (copy) copy->Release(), copy = nullptr;
        Exposure::s_device = nullptr;
        memset(Exposure::s_has_kept, 0, sizeof(Exposure::s_has_kept));
        Memory::s_device = nullptr;
        ++s_match;
    }
    static const bool s_forgets = (EXTRA_ENTRIES->on_remove(&Forget), true);

    // What the renderer keeps of a bank's users, in place of the four's. (Memory::Ready() before the first.)
    struct Kept {
        unsigned char own_exposure[sizeof(Exposure::s_kept[0])];
        explicit Kept(GameData data) : exposure(data[SlotExposure]), bank(t_bank) {
            memcpy(own_exposure, exposure, sizeof(own_exposure));
            if (Exposure::s_has_kept[bank]) memcpy(exposure, Exposure::s_kept[bank], sizeof(own_exposure));
            Memory::Swap(bank);
        }
        ~Kept() {
            Memory::Swap(bank);
            memcpy(Exposure::s_kept[bank], exposure, sizeof(own_exposure)), Exposure::s_has_kept[bank] = true;
            memcpy(exposure, own_exposure, sizeof(own_exposure));
        }
        Kept(const Kept&) = delete;
    private:
        unsigned char* exposure;
        int bank;
    };
}
