#include "Extra.h"

#include "common.h"
#include "input/TestPads.h"
#include "mcc/splitscreen/Views.h"

#include <algorithm>
#include <cstring>
#include <d3d11.h>
#include <intrin.h>

// The thread that draws. The renderer (OFFSET_HALO3_PF_RENDER) sets up a view object for each user, then prepares and
// draws each. After the last one, one of those objects is set up again with an extra player's camera and place on the
// screen, prepared and drawn with their bank in place, and put back.
namespace Halo3::Entry::Extra {
    EntryFeature("Halo 3 extra players: views", OFFSET_HALO3_PV_SPLITSCREEN_TABLE, OFFSET_HALO3_PF_VIEW_SETUP,
                 OFFSET_HALO3_PV_VIEWS, OFFSET_HALO3_RENDER_VIEW_COUNT_RETURN, OFFSET_HALO3_PV_D3D_DEVICE,
                 OFFSET_HALO3_PF_QUERY_NEW, OFFSET_HALO3_PV_HIDDEN_WALLS, OFFSET_HALO3_PV_HIDDEN_LIGHTS,
                 OFFSET_HALO3_PV_VIEW_NEEDS, OFFSET_HALO3_PF_FILL_RECT, OFFSET_HALO3_PV_SCREEN_SIZE);
    static const bool s_part = Part(entry_feature_offsets);

    constexpr int kViewSize = 0x2820;
    struct View {
        unsigned char* at;
        int Index() const { return *(int*)(at + 0x27E8); }
        int Count() const { return *(int*)(at + 0x27EC); }
        int Type() const { return *(int*)(at + 0x27F0); }
        unsigned char& Last() const { return at[0x2814]; } // its drawing finishes the frame
    };

    static Bank s_banks[kBanks];  // this frame's
    static int s_bank = 0;        // whose views are being drawn, while s_drawing
    static int s_extras = 0;      // views on the grid beyond the four
    static bool s_draws = false;  // ... which can be drawn this frame
    static bool s_drawing = false;

    static ID3D11Device* Device() { return *At<ID3D11Device*>(OFFSET_HALO3_PV_D3D_DEVICE); }

    // ---- where the views are: the game's table, a row of four for each number of players

    struct Region { float x0, y0, x1, y1; int variant; };
    constexpr int kColumns = MCC::Splitscreen::kGridColumns;

    static Region* Row() { return At<Region>(OFFSET_HALO3_PV_SPLITSCREEN_TABLE) + kUsers * 4; }

    static Region Cell(int index) {
        float n = kColumns, x = (float)(index % kColumns), y = (float)(index / kColumns);
        return {x / n, y / n, (x + 1) / n, (y + 1) / n, 3};
    }

    static void ArrangeGrid(bool grid) {
        static Region s_own[kUsers];
        static bool s_grid = false;
        static __int64 s_module = 0; // loaded anew, its table is the game's own again
        if (s_module != Module()) s_module = Module(), s_grid = false;
        DWORD old;
        if (grid == s_grid || !VirtualProtect(Row(), sizeof(s_own), PAGE_READWRITE, &old)) return;
        if (grid) memcpy(s_own, Row(), sizeof(s_own));
        for (int i = 0; i < kUsers; ++i) Row()[i] = grid ? Cell(i) : s_own[i];
        s_grid = grid;
    }

    bool PaintGrid() {
        if (!s_extras) return false;
        auto screen = At<short>(OFFSET_HALO3_PV_SCREEN_SIZE);
        int width = screen[0], height = screen[2];
        const auto fill = [](int left, int top, int right, int bottom) {
            short rect[4] = {(short)top, (short)left, (short)bottom, (short)right};
            Call(OFFSET_HALO3_PF_FILL_RECT, (short*)rect, 0xFF000000u);
        };
        for (int cell = kUsers + s_extras; cell < kColumns * kColumns; ++cell) { // nobody's: else what was last there stays
            int x = cell % kColumns, y = cell / kColumns;
            fill(width * x / kColumns, height * y / kColumns, width * (x + 1) / kColumns, height * (y + 1) / kColumns);
        }
        for (int i = 1; i < kColumns; ++i) {
            int x = width * i / kColumns, y = height * i / kColumns;
            fill(x - 1, 0, x + 1, height);
            fill(0, y - 1, width, y + 1);
        }
        return true;
    }

    // ---- what the renderer remembers of a user from one frame to the next
    //
    // It knows only four: whether each wall piece and each light was hidden from them when it last asked the graphics card.
    // Each bank has a set of its own; with one for all, what is hidden from player 5 went missing now and then for player 1.
    namespace Memory {
        constexpr int kEntries = 0xFFD, kEntrySize = 16, kKeysSize = kEntries * 4; // the walls: entries with their query,
        constexpr int kWalls = 0x147CC; // who has each (FFFFFFFF: free), a bit for each entry a user has, how many
        constexpr int kLights = 0x2C08; // a user's: how many, entries of 0x28 bytes, two tables of indices
        constexpr int kLightEntries = 0x100, kLightEntrySize = 0x28, kNeeds = 8;
        struct Set {
            alignas(16) unsigned char walls[kWalls];
            alignas(16) unsigned char lights[kUsers][kLights];
            unsigned char needs[kNeeds], needed[kUsers * 4]; // what the last view drew needs; each user's
        };
        static Set s_sets[kBanks];
        static void* s_device = nullptr;

        static void Swap(int bank) {
            auto& set = s_sets[bank];
            const auto swap = [](unsigned char* theirs, int size, unsigned char* own) { std::swap_ranges(own, own + size, theirs); };
            swap(set.walls, sizeof(set.walls), At<unsigned char>(OFFSET_HALO3_PV_HIDDEN_WALLS));
            swap(set.lights[0], sizeof(set.lights), At<unsigned char>(OFFSET_HALO3_PV_HIDDEN_LIGHTS));
            swap(set.needs, sizeof(set.needs), At<unsigned char>(OFFSET_HALO3_PV_VIEW_NEEDS));
            swap(set.needed, sizeof(set.needed), At<unsigned char>(OFFSET_HALO3_PV_VIEW_NEEDS, 0x10));
        }

        // Outside of a swap. As the game does when it has a new device; the queries stay for as long as that.
        static void Ready() {
            if (s_device == Device()) return;
            const auto new_query = [](unsigned char* entry) { Call(OFFSET_HALO3_PF_QUERY_NEW, (void*)entry); }; // lets go of the old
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
                memset(set.needs, 0, sizeof(set.needs)), memset(set.needed, 0, sizeof(set.needed));
            }
            s_device = Device();
        }
    }

    // ---- brightness
    //
    // How bright a view turned out is read back three frames later, from one of 16 textures all views take in turn: enough
    // for four views, not for six. So what is kept for reading is the view's own: three for each.
    namespace Exposure {
        constexpr int kSize = 0x368, kNext = 0x110, kFrames = 3;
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
                   &s_own[s_drawing ? 1 + s_bank : 0][at / kSize][next] : nullptr;
        }

        Halo3Entry(entry_readable, OFFSET_HALO3_PF_TEXTURE_READABLE, ID3D11Resource*, texture_readable, void* texture) {
            auto theirs = ((texture_readable_t)entry_readable.m_pOriginal)(texture);
            if (!s_slot) return theirs;
            if (!*s_slot && s_keeps && theirs) { // made like the game's
                D3D11_TEXTURE2D_DESC desc;
                ((ID3D11Texture2D*)theirs)->GetDesc(&desc);
                s_device->CreateTexture2D(&desc, nullptr, s_slot);
            }
            return *s_slot ? *s_slot : theirs;
        }

        Halo3Entry(entry_adapt, OFFSET_HALO3_PF_EXPOSURE_ADAPT, void, exposure_adapt, void* settings, unsigned char* exposure,
                   unsigned flags, float a, float b, float c, float d) {
            s_slot = Slot(exposure), s_keeps = false;
            ((exposure_adapt_t)entry_adapt.m_pOriginal)(settings, exposure, flags, a, b, c, d);
            s_slot = nullptr;
        }

        Halo3Entry(entry_keep, OFFSET_HALO3_PF_EXPOSURE_KEEP, void, exposure_keep, unsigned char* exposure, int surface) {
            s_slot = Slot(exposure), s_keeps = true;
            ((exposure_keep_t)entry_keep.m_pOriginal)(exposure, surface);
            s_slot = nullptr;
        }
    }

    // ---- drawing

    // The renderer asks once a frame, before it sets the views up. (Others do at any time: the grid must not change under
    // a frame being drawn.)
    Halo3Entry(entry_count, OFFSET_HALO3_PF_VIEW_COUNT, int*, view_count, int* out) {
        auto result = ((view_count_t)entry_count.m_pOriginal)(out);
        if ((__int64)_ReturnAddress() != Module() + OFFSET_HALO3_RENDER_VIEW_COUNT_RETURN) return result;
        auto data = Data();
        auto drawn = Available() && Multiplayer(data) ? Take(data, s_banks) : Drawn::Nobody;
        s_draws = drawn == Drawn::Here;
        if (drawn == Drawn::Late) return result; // what these views showed last stays, for a frame
        s_extras = 0;
        if (s_draws)
            for (int extra = 0; extra < kExtras; ++extra)
                if (s_banks[extra / kUsers].Map().player[extra % kUsers] != kNone) s_extras = extra + 1;
        ArrangeGrid(s_extras > 0);
        return result;
    }

    Halo3Entry(entry_prepare, OFFSET_HALO3_PF_VIEW_PREPARE, void, view_prepare, unsigned char* view, int index) {
        // the game marks its last view: with more to come the mark is for the last of those
        if (s_draws && !s_drawing) View{view}.Last() = 0;
        ((view_prepare_t)entry_prepare.m_pOriginal)(view, index);
    }

    static void DrawExtra(GameData data, int extra, int type) {
        alignas(16) static unsigned char s_view[kViewSize];
        int user = extra % kUsers;
        View view{At<unsigned char>(OFFSET_HALO3_PV_VIEWS, user * kViewSize)};
        Region region = Row()[user];
        memcpy(s_view, view.at, kViewSize);
        Row()[user] = Cell(kUsers + extra);
        Call(OFFSET_HALO3_PF_VIEW_SETUP, (void*)view.at, user, kUsers, type, user,
             (void*)(data[SlotObservers] + user * kObserverSize + kObserverCamera));
        view.Last() = extra + 1 == s_extras;
        ((view_prepare_t)entry_prepare.m_pOriginal)(view.at, user);
        Call(OFFSET_HALO3_PF_VIEW_DRAW, view.at); // its hook does nothing while s_drawing
        memcpy(view.at, s_view, kViewSize);
        Row()[user] = region;
    }

    // This thread's game state is a copy the game renews each frame, so nothing need be kept but what the views keep in it
    // themselves (exposure).
    static void DrawExtras(int type) {
        static Bank s_own;
        static unsigned char s_own_exposure[sizeof(Exposure::s_kept[0])];
        auto data = Data();
        auto exposure = data[SlotExposure];
        Save(data, s_own);
        memcpy(s_own_exposure, exposure, sizeof(s_own_exposure));
        Memory::Ready();
        s_drawing = true;
        for (int first = 0; first < s_extras; first += kUsers) {
            s_bank = t_bank = first / kUsers;
            Load(data, s_banks[s_bank]);
            auto& kept = Exposure::s_kept[s_bank];
            if (Exposure::s_has_kept[s_bank]) memcpy(exposure, kept, sizeof(kept));
            Memory::Swap(s_bank);
            for (int extra = first; extra < s_extras && extra < first + kUsers; ++extra) DrawExtra(data, extra, type);
            Memory::Swap(s_bank);
            memcpy(kept, exposure, sizeof(kept)), Exposure::s_has_kept[s_bank] = true;
        }
        t_bank = -1;
        s_drawing = false;
        memcpy(exposure, s_own_exposure, sizeof(s_own_exposure));
        Load(data, s_own);
    }

    Halo3Entry(entry_draw, OFFSET_HALO3_PF_VIEW_DRAW, void, view_draw, unsigned char* at) {
        ((view_draw_t)entry_draw.m_pOriginal)(at);
        View view{at};
        if (s_drawing || view.Index() + 1 != view.Count()) return;
        LARGE_INTEGER start;
        QueryPerformanceCounter(&start);
        if (s_draws && view.Count() == kUsers) DrawExtras(view.Type());
#ifdef ALPHARING_TEST
        if (auto test = AlphaRing::Input::TestPads::Get(); test && Multiplayer(Data())) {
            static long long s_last;
            LARGE_INTEGER now, frequency;
            QueryPerformanceCounter(&now), QueryPerformanceFrequency(&frequency);
            test->seats = view.Count(), test->extras = s_extras;
            test->ticks = now.QuadPart - s_last, s_last = now.QuadPart;
            test->extra_ticks = now.QuadPart - start.QuadPart, test->frequency = frequency.QuadPart;
            test->module = Module(), test->tls = (long long)Data().base;
            ++test->frames;
        }
#endif
    }

    // Any of the module's hooks says where it is.
    __int64 Module() { return entry_draw.m_target - entry_draw.m_offset; }
}
