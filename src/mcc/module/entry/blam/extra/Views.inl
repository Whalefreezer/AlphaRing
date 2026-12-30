// Part of a game's extra/Views.cpp, after its Extra.h. That gives:
//   kNeeds, kNeedsUser             where in EXTRA_VIEW_NEEDS what the last view needs is, and its user; each user's are at +0x10
//   kExposureSize, kExposureNext   a user's part of the state in SlotExposure, and where the next frame's number is in it
//   EXTRA_D3D_DEVICE, _HIDDEN_WALLS, _HIDDEN_LIGHTS, _VIEW_NEEDS, _QUERY_NEW, _TEXTURE_READABLE,
//   _EXPOSURE_ADAPT, _EXPOSURE_KEEP   offsets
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
        constexpr int kLights = 0x2C08; // a user's: how many, entries of 0x28 bytes, two tables of indices
        constexpr int kLightEntries = 0x100, kLightEntrySize = 0x28;
        struct Set {
            alignas(16) unsigned char walls[kWalls];
            alignas(16) unsigned char lights[kUsers][kLights];
            int needs, user, needed[kUsers]; // what the last view drew needs, whose that was; each user's
        };
        static Set s_sets[kBanks];
        static void* s_device = nullptr;

        static void Swap(int bank) {
            auto& set = s_sets[bank];
            const auto swap = [](unsigned char* theirs, int size, unsigned char* own) { std::swap_ranges(own, own + size, theirs); };
            swap(set.walls, sizeof(set.walls), At<unsigned char>(EXTRA_HIDDEN_WALLS));
            swap(set.lights[0], sizeof(set.lights), At<unsigned char>(EXTRA_HIDDEN_LIGHTS));
            std::swap(set.needs, *At<int>(EXTRA_VIEW_NEEDS, kNeeds)), std::swap(set.user, *At<int>(EXTRA_VIEW_NEEDS, kNeedsUser));
            std::swap_ranges(set.needed, set.needed + kUsers, At<int>(EXTRA_VIEW_NEEDS, 0x10));
        }

        // Outside of a swap. As the game does when it has a new device; the queries stay for as long as that.
        static void Ready() {
            if (s_device == Device()) return;
            const auto new_query = [](unsigned char* entry) { Call(EXTRA_QUERY_NEW, (void*)entry); }; // lets go of the old
            for (auto& set : s_sets) {
                for (int i = 0; i < kEntries; ++i) {
                    memset(set.walls + i * kEntrySize, 0, 8);
                    new_query(set.walls + i * kEntrySize);
                }
                auto keys = set.walls + kEntries * kEntrySize;
                memset(keys, 0xFF, kKeysSize);
                memset(keys + kKeysSize, 0, kWalls - kEntries * kEntrySize - kKeysSize);
                for (auto& lights : set.lights) {
                    *(int*)lights = 0;
                    for (int i = 0; i < kLightEntries; ++i) new_query(lights + i * kLightEntrySize + 0x10);
                    memset(lights + 0x2808, 0, 0x200), memset(lights + 0x2A08, 0xFF, 0x200);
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
        static ID3D11Texture2D* s_own[1 + kBanks][kUsers][kFrames];
        static ID3D11Device* s_device = nullptr;
        static unsigned char s_kept[kBanks][kUsers * kSize]; // the game keeps the rest of it in its state, for four
        static bool s_has_kept[kBanks];

        static thread_local ID3D11Texture2D** s_slot = nullptr; // while Adapt or Keep runs: the view's own
        static thread_local bool s_keeps = false;

        static ID3D11Texture2D** Slot(unsigned char* exposure) {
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
    }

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
