#include "common.h"
#include "input/TestPads.h"
#include "mcc/splitscreen/Views.h"

#include <algorithm>
#include <cstring>
#include <d3d11.h>
#include <intrin.h>

// The thread that draws. The renderer (AT(PF_RENDER)) sets up a view for each user, draws it, and puts it on
// the screen. After the last one the same is done for the extra players, each with a view of their own and their bank in
// place.
namespace EXTRA_NAMESPACE {
    EntryFeature(EXTRA_NAME " extra players: views", AT(PV_SPLITSCREEN_TABLE), AT(PV_VIEWS),
                 AT(RENDER_VIEW_COUNT_RETURN), AT(RENDER_VIEWS_DONE_RETURN),
                 AT(RENDER_VIEW_COPY_RETURN),
                 AT(PF_UPDATE_PLAYER_FRAME), AT(PF_VIEW_DRAW), AT(PV_VIEW_CAMERA), AT(PV_VIEW_PLACE),
                 AT(PF_RENDER_SETUP_1), AT(PF_RENDER_SETUP_2), AT(PF_VIEW_TO_SCREEN_6), AT(PF_FILL_RECT),
                 AT(PV_SCREEN_SIZE), AT(PV_HIDDEN_WALLS), AT(PV_HIDDEN_LIGHTS),
                 AT(PV_VIEW_NEEDS), AT(PF_QUERY_NEW), AT(PF_EXPOSURE_ADAPT),
                 AT(PF_EXPOSURE_KEEP), AT(PF_EXPOSURE_COPY), AT(PF_SURFACE),
                 AT(PV_EXPOSURE_COPY_ID), AT(PV_POINTERS), AT(PV_D3D_DEVICE));
    static const bool s_part = Part(entry_feature_offsets);

    constexpr int kViewSize = 0xAD0, kViewFirst = 0x389, kViewPlace = 0x468;
    constexpr int kViewType = 2; // of more than one

    static Bank s_banks[kBanks];  // this frame's
    static int s_extras = 0;      // views on the grid beyond the four
    static bool s_draws = false;  // ... which can be drawn this frame

    // ---- where the views are
    //
    // The game draws each view to a target a quarter of the screen in size, and puts that where the view belongs. So each
    // is drawn just as with four players, HUD, arms and all, and goes into a cell of the grid, a little smaller.

    constexpr int kColumns = MCC::Splitscreen::kGridColumns;
    struct Place { float left, right, top, bottom; };

    static Place Cell(int index) {
        float n = kColumns, x = (float)(index % kColumns), y = (float)(index / kColumns);
        return {x / n, (x + 1) / n, y / n, (y + 1) / n};
    }

    bool PaintGrid() {
        if (!s_extras) return false;
        Call(AT(PF_RENDER_SETUP_1), 0, 1);
        Call(AT(PF_RENDER_SETUP_2), 0);
        auto screen = At<int>(AT(PV_SCREEN_SIZE));
        int width = screen[0], height = screen[1];
        const auto fill = [](int left, int top, int right, int bottom) {
            short rect[4] = {(short)top, (short)left, (short)bottom, (short)right};
            Call(AT(PF_FILL_RECT), (short*)rect, 0xFF000000u);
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

    constexpr int kNeeds = 0, kNeedsUser = 4, kNeeded = 0xC;
    constexpr int kLightSets = 1, kLightEntries = 0x400;
    constexpr int kExposureSize = 0x3BC, kExposureNext = 0x200;

    // A surface is a view of its texture, as a number of four bytes: which 4 GB, and where in them.
    static ID3D11Resource* TextureOf(const int* surface) {
        unsigned number = *surface;
        auto view = (ID3D11View*)(At<unsigned char*>(AT(PV_POINTERS))[number >> 28] + number * 4ull);
        ID3D11Resource* texture = nullptr;
        if (view) view->GetResource(&texture);
        return texture;
    }
}

#define EXTRA_D3D_DEVICE AT(PV_D3D_DEVICE)
#define EXTRA_HIDDEN_WALLS AT(PV_HIDDEN_WALLS)
#define EXTRA_HIDDEN_LIGHTS AT(PV_HIDDEN_LIGHTS)
#define EXTRA_VIEW_NEEDS AT(PV_VIEW_NEEDS)
#define EXTRA_QUERY_NEW AT(PF_QUERY_NEW)
#define EXTRA_EXPOSURE_ADAPT AT(PF_EXPOSURE_ADAPT)
#define EXTRA_EXPOSURE_KEEP AT(PF_EXPOSURE_KEEP)
#define EXTRA_EXPOSURE_COPY AT(PF_EXPOSURE_COPY)
#define EXTRA_SURFACE AT(PF_SURFACE)
#define EXTRA_COPY_ID AT(PV_EXPOSURE_COPY_ID)
#include "mcc/module/entry/blam/extra/Views.inl"

namespace EXTRA_NAMESPACE {
    // ---- drawing

    // The renderer asks once a frame, before it sets the views up. (Others do at any time.)
    EXTRA_ENTRY(entry_count, AT(PF_SPLITSCREEN_PLAYER_COUNT), int, view_count) {
        if (t_bank >= 0) return kUsers; // its views and HUDs are a quarter each, however many sit there
        int result = ((view_count_t)entry_count.m_pOriginal)();
        if ((__int64)_ReturnAddress() != Module() + AT(RENDER_VIEW_COUNT_RETURN)) return result;
        auto data = Data();
        auto drawn = Available() && Multiplayer(data) && result == kUsers ? Take(data, s_banks) : Drawn::Nobody;
        s_draws = drawn == Drawn::Here;
        if (drawn == Drawn::Late) return result; // what these views showed last stays, for a frame
        s_extras = 0;
        if (s_draws)
            for (int extra = 0; extra < kExtras; ++extra)
                if (s_banks[extra / kUsers].Map().player[extra % kUsers] != kNone) s_extras = extra + 1;
        return result;
    }

    // The renderer's own copies of its four views to the screen.
    EXTRA_ENTRY(entry_copy, AT(PF_VIEW_TO_SCREEN_6), void, view_copy, void* a, void* b, const float* place,
                   const float* from) {
        alignas(16) Place cell;
        if (t_bank < 0 && s_extras && (__int64)_ReturnAddress() == Module() + AT(RENDER_VIEW_COPY_RETURN)) {
            auto at = (const unsigned char*)place - At<unsigned char>(AT(PV_VIEWS), kViewPlace);
            cell = Cell((int)(at / kViewSize));
            place = &cell.left;
        }
        ((view_copy_t)entry_copy.m_pOriginal)(a, b, place, from);
    }

#ifdef EXTRA_VIEW_ONTO_SCREEN
    static ::AlphaRing::Feature onto_screen{EXTRA_NAME " extra players: views onto the screen", {AT(PF_VIEW_ONTO_SCREEN)}};
    static const bool s_onto_screen = Part(onto_screen);

    // What the renderer does after drawing each view: from its target onto the screen, at the place the view says.
    static void ToScreen(unsigned char* view, Place place) {
        memcpy(view + kViewPlace, &place, sizeof(place));
        Call(AT(PF_VIEW_ONTO_SCREEN), (void*)view);
    }
#else
    static ::AlphaRing::Feature onto_screen{EXTRA_NAME " extra players: views onto the screen", {
        AT(PV_VIEW_TARGET), AT(PV_VIEW_TEXTURES), AT(PV_VIEW_TEXTURE), AT(PV_VIEW_TEXTURE_KEY), AT(PV_VIEW_TEXTURE_CHANGED),
        AT(PF_VIEW_TO_SCREEN_1), AT(PF_VIEW_TO_SCREEN_2), AT(PF_VIEW_TO_SCREEN_3), AT(PF_VIEW_TO_SCREEN_4),
        AT(PF_VIEW_TO_SCREEN_5), AT(PF_UPLOAD_CONSTANT)}};
    static const bool s_onto_screen = Part(onto_screen);

    // What the renderer does after drawing each view (0x122CE7 in Halo 4): from its target onto the screen.
    static void ToScreen(unsigned char*, Place place) {
        auto& target = *At<int>(AT(PV_VIEW_TARGET));
        int size = target;
        if (!size) return;
        auto textures = At<unsigned char>(AT(PV_VIEW_TEXTURES));
        unsigned flags = *(unsigned*)textures;
        int which = flags & 0x100 ? *(int*)(textures + 0x58) : 0;
        if (flags & 8) which *= 2;
        if (flags & 0x20) which = which * 4 + size;
        auto texture = *(unsigned char**)(textures + 0x50) + which * 0xA8ll;
        Call(AT(PF_VIEW_TO_SCREEN_1), 0, 0, 0, 0, 0);
        target = 0;
        Call(AT(PF_RENDER_SETUP_1), 0, 1);
        *At<int>(AT(PV_VIEW_TEXTURE_KEY)) = -1;
        *At<void*>(AT(PV_VIEW_TEXTURE)) = *(void**)(texture + 0x18);
        *At<unsigned>(AT(PV_VIEW_TEXTURE_CHANGED)) |= 1;
        Call(AT(PF_VIEW_TO_SCREEN_2), 0, 1, 1, 1);
        Call(AT(PF_VIEW_TO_SCREEN_3), 0, 1);
        Call(AT(PF_VIEW_TO_SCREEN_4), 0);
        if (Call<bool>(AT(PF_VIEW_TO_SCREEN_5), 0x33, 7, 0, 0)) {
            alignas(16) const float white[4] = {1, 1, 1, 1}, whole[4] = {0, 1, 0, 1};
            Call(AT(PF_UPLOAD_CONSTANT), 0x3B0001, (const float*)white, 16);
            Call(AT(PF_VIEW_TO_SCREEN_6), 0, 0, (const float*)&place.left, (const float*)whole);
        }
        Call(AT(PF_VIEW_TO_SCREEN_1), 0, 0, 0, 0, 0);
        target = size;
        Call(AT(PF_VIEW_TO_SCREEN_1), 7, 1, 0, 0, 0);
    }
#endif

    struct Region { float x0, y0, x1, y1; int variant; }; // the game's table: four for each number of players

    static void DrawExtra(GameData data, int extra) {
        alignas(16) static unsigned char s_views[kExtras][kViewSize]; // it keeps the last frame's camera
        static unsigned s_ready[kExtras]; // for which match
        int user = extra % kUsers;
        auto view = s_views[extra];
        if (s_ready[extra] != s_match) memcpy(view, At<unsigned char>(AT(PV_VIEWS), user * kViewSize), kViewSize);
        s_ready[extra] = s_match;
        Call(AT(PF_UPDATE_PLAYER_FRAME), (void*)view, user, kUsers, kViewType, user,
             (void*)(data[SlotObservers] + user * kObserverSize + kObserverCamera));
        auto region = At<Region>(AT(PV_SPLITSCREEN_TABLE))[kUsers * 4 + user]; // as the renderer does
        auto place = At<float>(AT(PV_VIEW_PLACE));
        place[0] = region.x0, place[1] = region.y0, place[2] = region.x1 - region.x0, place[3] = region.y1 - region.y0;
        view[kViewFirst] = false;
        // by its number the game knows its first view, before which it does what is for all of a frame's
        Call(AT(PF_VIEW_DRAW), (void*)At<char>(AT(PV_VIEW_CAMERA)), (void*)view, std::max(user, 1));
        ToScreen(view, Cell(kUsers + extra));
    }

    // This thread's game state is a copy the game renews each frame, so nothing need be kept but what the views keep in it
    // themselves (exposure).
    static void DrawExtras() {
        static Bank s_own;
        auto data = Data();
        Save(data, s_own);
        Memory::Ready();
        for (int first = 0; first < s_extras; first += kUsers) {
            t_bank = first / kUsers;
            Load(data, s_banks[t_bank]);
            Kept kept(data);
            for (int extra = first; extra < s_extras && extra < first + kUsers; ++extra) DrawExtra(data, extra);
        }
        t_bank = -1;
        Load(data, s_own);
    }

    EXTRA_ENTRY(entry_done, AT(PF_VIEWS_DONE), void, views_done, void* a, void* b, int c) {
        if ((__int64)_ReturnAddress() == Module() + AT(RENDER_VIEWS_DONE_RETURN)) {
            LARGE_INTEGER start;
            QueryPerformanceCounter(&start);
            if (s_draws && s_extras) DrawExtras();
#ifdef ALPHARING_TEST
            if (auto test = AlphaRing::Input::TestPads::Get())
                test->Drew(Map(Data()).views, s_extras, start.QuadPart, Module(), Data().base);
#endif
        }
        ((views_done_t)entry_done.m_pOriginal)(a, b, c);
    }

    // Any of the module's hooks says where it is.
    __int64 Module() { return entry_done.m_target - entry_done.m_offset; }
}
