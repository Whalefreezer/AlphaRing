#include "Extra.h"

#include "common.h"
#include "input/TestPads.h"
#include "mcc/splitscreen/Views.h"

#include <algorithm>
#include <cstring>
#include <intrin.h>

// The thread that draws. The renderer (OFFSET_HALO3ODST_PF_RENDER) sets up a view object for each user, then prepares and
// draws each. After the last one, one of those objects is set up again with an extra player's camera and place on the
// screen, prepared and drawn with their bank in place, and put back.
namespace Halo3ODST::Entry::Extra {
    EntryFeature("ODST extra players: views", OFFSET_HALO3ODST_PV_SPLITSCREEN_TABLE, OFFSET_HALO3ODST_PF_VIEW_SETUP,
                 OFFSET_HALO3ODST_PV_VIEWS, OFFSET_HALO3ODST_RENDER_VIEW_COUNT_RETURN, OFFSET_HALO3ODST_PV_D3D_DEVICE,
                 OFFSET_HALO3ODST_PV_HIDDEN_LIGHTS,
                 OFFSET_HALO3ODST_PV_VIEW_NEEDS, OFFSET_HALO3ODST_PF_FILL_RECT, OFFSET_HALO3ODST_PV_SCREEN_SIZE,
                 OFFSET_HALO3ODST_PF_TEXTURE_READABLE, OFFSET_HALO3ODST_PF_EXPOSURE_ADAPT, OFFSET_HALO3ODST_PF_EXPOSURE_KEEP);
    static const bool s_part = Part(entry_feature_offsets);

    constexpr int kViewSize = 0x2810;
    struct View {
        unsigned char* at;
        int Index() const { return *(int*)(at + 0x27F0); }
        int Count() const { return *(int*)(at + 0x27F4); }
        int Type() const { return *(int*)(at + 0x27F8); }
        unsigned char& Last() const { return at[0x280C]; } // its drawing finishes the frame
    };

    static Bank s_banks[kBanks];  // this frame's
    static int s_extras = 0;      // views on the grid beyond the four
    static bool s_draws = false;  // ... which can be drawn this frame
    static bool s_drawing = false;

    // ---- where the views are: the game's table, a row of four for each number of players

    struct Region { float x0, y0, x1, y1; int variant; };
    constexpr int kColumns = MCC::Splitscreen::kGridColumns;

    static Region* Row() { return At<Region>(OFFSET_HALO3ODST_PV_SPLITSCREEN_TABLE) + kUsers * 4; }

    static Region Cell(int index) {
        float n = kColumns, x = (float)(index % kColumns), y = (float)(index / kColumns);
        return {x / n, y / n, (x + 1) / n, (y + 1) / n, 3};
    }

    static void ArrangeGrid(bool grid) {
        static Region s_own[kUsers];
        // The table itself says which it holds: a module loaded anew has the game's own, wherever it's loaded.
        bool is_grid = Row()[0].x1 == Cell(0).x1;
        DWORD old;
        if (grid == is_grid || !VirtualProtect(Row(), sizeof(s_own), PAGE_READWRITE, &old)) return;
        if (grid) memcpy(s_own, Row(), sizeof(s_own));
        for (int i = 0; i < kUsers; ++i) Row()[i] = grid ? Cell(i) : s_own[i];
    }

    bool PaintGrid() {
        if (!s_extras) return false;
        auto screen = At<short>(OFFSET_HALO3ODST_PV_SCREEN_SIZE);
        int width = screen[0], height = screen[2];
        const auto fill = [](int left, int top, int right, int bottom) {
            short rect[4] = {(short)top, (short)left, (short)bottom, (short)right};
            Call(OFFSET_HALO3ODST_PF_FILL_RECT, (short*)rect, 0xFF000000u);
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
    constexpr int kExposureSize = 0x254, kExposureNext = 0x114;
}

#define EXTRA_D3D_DEVICE OFFSET_HALO3ODST_PV_D3D_DEVICE
#define EXTRA_HIDDEN_LIGHTS OFFSET_HALO3ODST_PV_HIDDEN_LIGHTS
#define EXTRA_VIEW_NEEDS OFFSET_HALO3ODST_PV_VIEW_NEEDS
#define EXTRA_TEXTURE_READABLE OFFSET_HALO3ODST_PF_TEXTURE_READABLE
#define EXTRA_EXPOSURE_ADAPT OFFSET_HALO3ODST_PF_EXPOSURE_ADAPT
#define EXTRA_EXPOSURE_KEEP OFFSET_HALO3ODST_PF_EXPOSURE_KEEP
#include "mcc/module/entry/blam/extra/Views.inl"

namespace Halo3ODST::Entry::Extra {
    // ---- drawing

    // The renderer asks once a frame, before it sets the views up. (Others do at any time: the grid must not change under
    // a frame being drawn.)
    Halo3ODSTEntry(entry_count, OFFSET_HALO3ODST_PF_VIEW_COUNT, int*, view_count, int* out) {
        auto result = ((view_count_t)entry_count.m_pOriginal)(out);
        if ((__int64)_ReturnAddress() != Module() + OFFSET_HALO3ODST_RENDER_VIEW_COUNT_RETURN) return result;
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

    Halo3ODSTEntry(entry_prepare, OFFSET_HALO3ODST_PF_VIEW_PREPARE, void, view_prepare, unsigned char* view, int index) {
        // the game marks its last view: with more to come the mark is for the last of those
        if (s_draws && !s_drawing) View{view}.Last() = 0;
        ((view_prepare_t)entry_prepare.m_pOriginal)(view, index);
    }

    static void DrawExtra(GameData data, int extra, int type) {
        alignas(16) static unsigned char s_view[kViewSize];
        int user = extra % kUsers;
        View view{At<unsigned char>(OFFSET_HALO3ODST_PV_VIEWS, user * kViewSize)};
        Region region = Row()[user];
        memcpy(s_view, view.at, kViewSize);
        Row()[user] = Cell(kUsers + extra);
        Call(OFFSET_HALO3ODST_PF_VIEW_SETUP, (void*)view.at, user, kUsers, type, user,
             (void*)(data[SlotObservers] + user * kObserverSize + kObserverCamera));
        view.Last() = extra + 1 == s_extras;
        ((view_prepare_t)entry_prepare.m_pOriginal)(view.at, user);
        Call(OFFSET_HALO3ODST_PF_VIEW_DRAW, view.at); // its hook does nothing while s_drawing
        memcpy(view.at, s_view, kViewSize);
        Row()[user] = region;
    }

    // How far each view's visor (the outlines round friend and foe) has faded in, in place of the four's.
    struct KeptVision {
        inline static unsigned char s_vision[kBanks][kVisionSize];
        inline static unsigned s_of[kBanks]; // the match it's of
        unsigned char *vision, own[kVisionSize];
        int bank;
        explicit KeptVision(GameData data) : vision(data[SlotVision]), bank(t_bank) {
            if (!vision) return;
            memcpy(own, vision, kVisionSize);
            if (s_of[bank] == s_match) memcpy(vision, s_vision[bank], kVisionSize);
            s_of[bank] = s_match;
        }
        ~KeptVision() {
            if (vision) memcpy(s_vision[bank], vision, kVisionSize), memcpy(vision, own, kVisionSize);
        }
        KeptVision(const KeptVision&) = delete;
    };

    // This thread's game state is a copy the game renews each frame, so nothing need be kept but what the views keep in it
    // themselves (exposure, the visor).
    static void DrawExtras(int type) {
        static Bank s_own;
        auto data = Data();
        Save(data, s_own);
        Memory::Ready();
        s_drawing = true;
        for (int first = 0; first < s_extras; first += kUsers) {
            t_bank = first / kUsers;
            Load(data, s_banks[t_bank]);
            Kept kept(data);
            KeptVision vision(data);
            for (int extra = first; extra < s_extras && extra < first + kUsers; ++extra) DrawExtra(data, extra, type);
        }
        t_bank = -1;
        s_drawing = false;
        Load(data, s_own);
    }

    Halo3ODSTEntry(entry_draw, OFFSET_HALO3ODST_PF_VIEW_DRAW, void, view_draw, unsigned char* at) {
        ((view_draw_t)entry_draw.m_pOriginal)(at);
        View view{at};
        if (s_drawing || view.Index() + 1 != view.Count()) return;
        LARGE_INTEGER start;
        QueryPerformanceCounter(&start);
        if (s_draws && view.Count() == kUsers) DrawExtras(view.Type());
#ifdef ALPHARING_TEST
        if (auto test = AlphaRing::Input::TestPads::Get(); test && Multiplayer(Data())) {
            test->Drew(view.Count(), s_extras, start.QuadPart, Module(), Data().base);
        }
#endif
    }

    // Any of the module's hooks says where it is.
    __int64 Module() { return entry_draw.m_target - entry_draw.m_offset; }
}
