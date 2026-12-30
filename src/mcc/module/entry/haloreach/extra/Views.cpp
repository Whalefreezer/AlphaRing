#include "Extra.h"

#include "common.h"
#include "input/TestPads.h"
#include "mcc/splitscreen/Views.h"

#include <algorithm>
#include <cstring>
#include <intrin.h>

// The thread that draws. The renderer (OFFSET_HALOREACH_PF_RENDER) sets up a view for each user, draws it, and puts it on
// the screen. After the last one the same is done for the extra players, each with a view of their own and their bank in
// place.
namespace HaloReach::Entry::Extra {
    EntryFeature("Reach extra players: views", OFFSET_HALOREACH_PV_SPLITSCREEN_TABLE, OFFSET_HALOREACH_PV_VIEWS,
                 OFFSET_HALOREACH_RENDER_VIEW_COUNT_RETURN, OFFSET_HALOREACH_RENDER_VIEWS_DONE_RETURN,
                 OFFSET_HALOREACH_RENDER_VIEW_COPY_RETURN,
                 OFFSET_HALOREACH_PF_UPDATE_PLAYER_FRAME, OFFSET_HALOREACH_PV_VIEW_CAMERA, OFFSET_HALOREACH_PV_VIEW_PLACE,
                 OFFSET_HALOREACH_PV_VIEW_TARGET, OFFSET_HALOREACH_PV_VIEW_TEXTURES, OFFSET_HALOREACH_PV_VIEW_TEXTURE,
                 OFFSET_HALOREACH_PV_VIEW_TEXTURE_KEY, OFFSET_HALOREACH_PV_VIEW_TEXTURE_CHANGED,
                 OFFSET_HALOREACH_PF_RENDER_SETUP_1, OFFSET_HALOREACH_PF_RENDER_SETUP_2, OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_1,
                 OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_2, OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_3,
                 OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_4, OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_5,
                 OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_6, OFFSET_HALOREACH_PF_UPLOAD_CONSTANT, OFFSET_HALOREACH_PF_FILL_RECT,
                 OFFSET_HALOREACH_PV_SCREEN_SIZE, OFFSET_HALOREACH_PV_HIDDEN_WALLS, OFFSET_HALOREACH_PV_HIDDEN_LIGHTS,
                 OFFSET_HALOREACH_PV_VIEW_NEEDS, OFFSET_HALOREACH_PF_QUERY_NEW, OFFSET_HALOREACH_PF_TEXTURE_READABLE,
                 OFFSET_HALOREACH_PF_EXPOSURE_ADAPT, OFFSET_HALOREACH_PF_EXPOSURE_KEEP, OFFSET_HALOREACH_PV_D3D_DEVICE);
    static const bool s_part = Part(entry_feature_offsets);

    constexpr int kViewSize = 0xA40, kViewLast = 0xA30, kViewPlace = 0x478;
    constexpr int kViewType = 2; // of more than one

    static Bank s_banks[kBanks];  // this frame's
    static int s_extras = 0;      // views on the grid beyond the four
    static bool s_draws = false;  // ... which can be drawn this frame
    static bool s_drawing = false;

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
        Call(OFFSET_HALOREACH_PF_RENDER_SETUP_1, 0, 1);
        Call(OFFSET_HALOREACH_PF_RENDER_SETUP_2, 0);
        auto screen = At<short>(OFFSET_HALOREACH_PV_SCREEN_SIZE);
        int width = screen[0], height = screen[2];
        const auto fill = [](int left, int top, int right, int bottom) {
            short rect[4] = {(short)top, (short)left, (short)bottom, (short)right};
            Call(OFFSET_HALOREACH_PF_FILL_RECT, (short*)rect, 0xFF000000u);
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

    constexpr int kNeeds = 0, kNeedsUser = 8, kNeeded = 0x10;
    constexpr int kLightSets = kUsers, kLightEntries = 0x100;
    constexpr int kExposureSize = 0x334, kExposureNext = 0x200;
}

#define EXTRA_D3D_DEVICE OFFSET_HALOREACH_PV_D3D_DEVICE
#define EXTRA_HIDDEN_WALLS OFFSET_HALOREACH_PV_HIDDEN_WALLS
#define EXTRA_HIDDEN_LIGHTS OFFSET_HALOREACH_PV_HIDDEN_LIGHTS
#define EXTRA_VIEW_NEEDS OFFSET_HALOREACH_PV_VIEW_NEEDS
#define EXTRA_QUERY_NEW OFFSET_HALOREACH_PF_QUERY_NEW
#define EXTRA_TEXTURE_READABLE OFFSET_HALOREACH_PF_TEXTURE_READABLE
#define EXTRA_EXPOSURE_ADAPT OFFSET_HALOREACH_PF_EXPOSURE_ADAPT
#define EXTRA_EXPOSURE_KEEP OFFSET_HALOREACH_PF_EXPOSURE_KEEP
#include "mcc/module/entry/blam/extra/Views.inl"

namespace HaloReach::Entry::Extra {
    // ---- drawing

    // The renderer asks once a frame, before it sets the views up. (Others do at any time.)
    HaloReachEntry(entry_count, OFFSET_HALOREACH_PF_GET_SPLITSCREEN_PLAYER_COUNT, int, view_count) {
        int result = ((view_count_t)entry_count.m_pOriginal)();
        if ((__int64)_ReturnAddress() != Module() + OFFSET_HALOREACH_RENDER_VIEW_COUNT_RETURN) return result;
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

    HaloReachEntry(entry_draw, OFFSET_HALOREACH_PF_VIEW_DRAW, void, view_draw, void* camera, unsigned char* view, int index) {
        // the game marks its last view: with more to come the mark is for the last of those
        if (s_draws && s_extras && !s_drawing) view[kViewLast] = 0;
        ((view_draw_t)entry_draw.m_pOriginal)(camera, view, index);
    }

    // The renderer's own copies of its four views to the screen.
    HaloReachEntry(entry_copy, OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_6, void, view_copy, void* a, void* b, const float* place,
                   const float* from) {
        alignas(16) Place cell;
        if (s_extras && (__int64)_ReturnAddress() == Module() + OFFSET_HALOREACH_RENDER_VIEW_COPY_RETURN) {
            auto at = (const unsigned char*)place - At<unsigned char>(OFFSET_HALOREACH_PV_VIEWS, kViewPlace);
            cell = Cell((int)(at / kViewSize));
            place = &cell.left;
        }
        ((view_copy_t)entry_copy.m_pOriginal)(a, b, place, from);
    }

    // What the renderer does after drawing each view (0xC3735): from its target onto the screen.
    static void ToScreen(Place place) {
        auto& target = *At<int>(OFFSET_HALOREACH_PV_VIEW_TARGET);
        int size = target;
        if (!size) return;
        auto textures = At<unsigned char>(OFFSET_HALOREACH_PV_VIEW_TEXTURES);
        unsigned flags = *(unsigned*)textures;
        int which = flags & 0x100 ? *(int*)(textures + 0x58) : 0;
        if (flags & 8) which *= 2;
        if (flags & 0x20) which = which * 4 + size;
        auto texture = *(unsigned char**)(textures + 0x50) + which * 0x88ll;
        Call(OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_1, 0, 0, 0);
        target = 0;
        Call(OFFSET_HALOREACH_PF_RENDER_SETUP_1, 0, 1);
        *At<long long>(OFFSET_HALOREACH_PV_VIEW_TEXTURE_KEY) = -1;
        *At<void*>(OFFSET_HALOREACH_PV_VIEW_TEXTURE) = *(void**)(texture + 0x18);
        *At<unsigned>(OFFSET_HALOREACH_PV_VIEW_TEXTURE_CHANGED) |= 1;
        Call(OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_2, 0, 1, 1, 1);
        Call(OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_3, 0, 1);
        Call(OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_4, 0);
        if (Call<bool>(OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_5, 0x33, 7, 0, 0, 0ll)) {
            alignas(16) const float white[4] = {1, 1, 1, 1}, whole[4] = {0, 1, 0, 1};
            Call(OFFSET_HALOREACH_PF_UPLOAD_CONSTANT, 0x6A0001, (const float*)white, 16);
            Call(OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_6, 0, 0, (const float*)&place.left, (const float*)whole);
        }
        Call(OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_1, 0, 0, 0);
        target = size;
        Call(OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_1, 9, 1, 0);
    }

    struct Region { float x0, y0, x1, y1; int variant; }; // the game's table: four for each number of players

    static void DrawExtra(GameData data, int extra) {
        alignas(16) static unsigned char s_views[kExtras][kViewSize]; // it keeps the last frame's camera
        static unsigned s_ready[kExtras]; // for which match
        int user = extra % kUsers;
        auto view = s_views[extra];
        if (s_ready[extra] != s_match) memcpy(view, At<unsigned char>(OFFSET_HALOREACH_PV_VIEWS, user * kViewSize), kViewSize);
        s_ready[extra] = s_match;
        Call(OFFSET_HALOREACH_PF_UPDATE_PLAYER_FRAME, (void*)view, user, kUsers, kViewType, user,
             (void*)(data[SlotObservers] + user * kObserverSize + kObserverCamera));
        auto region = At<Region>(OFFSET_HALOREACH_PV_SPLITSCREEN_TABLE)[kUsers * 4 + user]; // as the renderer does
        auto place = At<float>(OFFSET_HALOREACH_PV_VIEW_PLACE);
        place[0] = region.x0, place[1] = region.y0, place[2] = region.x1 - region.x0, place[3] = region.y1 - region.y0;
        view[kViewLast] = extra + 1 == s_extras;
        // by its number the game knows its first view, before which it does what is for all of a frame's
        Call(OFFSET_HALOREACH_PF_VIEW_DRAW, (void*)At<char>(OFFSET_HALOREACH_PV_VIEW_CAMERA), (void*)view, std::max(user, 1));
        ToScreen(Cell(kUsers + extra));
    }

    // This thread's game state is a copy the game renews each frame, so nothing need be kept but what the views keep in it
    // themselves (exposure).
    static void DrawExtras() {
        static Bank s_own;
        auto data = Data();
        Save(data, s_own);
        Memory::Ready();
        s_drawing = true;
        for (int first = 0; first < s_extras; first += kUsers) {
            t_bank = first / kUsers;
            Load(data, s_banks[t_bank]);
            Kept kept(data);
            for (int extra = first; extra < s_extras && extra < first + kUsers; ++extra) DrawExtra(data, extra);
        }
        t_bank = -1;
        s_drawing = false;
        Load(data, s_own);
    }

    HaloReachEntry(entry_done, OFFSET_HALOREACH_PF_VIEWS_DONE, void, views_done, void* a, void* b, int c) {
        if ((__int64)_ReturnAddress() == Module() + OFFSET_HALOREACH_RENDER_VIEWS_DONE_RETURN) {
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
    __int64 Module() { return entry_draw.m_target - entry_draw.m_offset; }
}
