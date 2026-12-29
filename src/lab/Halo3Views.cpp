#include "Halo3Banks.h"

#ifdef ALPHARING_LAB

// Step 1: views beyond the game's four, drawn in the same frame. The renderer (OFFSET_HALO3_PF_RENDER) sets up one view
// object per player, then prepares and draws each. After the last one this sets one of those objects up again with
// another camera and another rectangle, draws it, and puts it back.
#include "mcc/module/entry/halo3/halo3.h"

namespace Halo3::Entry::LabViews {
    DefOffset(OFFSET_VIEWS, 0x2D2F680)
    DefOffset(OFFSET_VIEW_PREPARE, 0x1854C8)
    DefOffset(OFFSET_VIEW_DRAW, 0x286A14)
    DefOffset(OFFSET_VIEW_COUNT, 0x185394)

    EntryFeature("Halo 3 views beyond four (lab)", OFFSET_HALO3_PV_SPLITSCREEN_TABLE, OFFSET_HALO3_PF_VIEW_SETUP);

    constexpr int kViewSize = 0x2820;
    struct Region { float x0, y0, x1, y1; int variant; };

    static bool s_drawing = false;
    alignas(16) static unsigned char s_saved[kViewSize];
    static Region s_table[16];
    static int s_columns = 0; // the table's, once it isn't the game's own

    static Region Cell(int index, int columns) {
        float n = (float)columns, x = (float)(index % columns), y = (float)(index / columns);
        return {x / n, y / n, (x + 1) / n, (y + 1) / n, 3};
    }

    static long long Now() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }

    // Called once a frame, before the views are set up.
    Halo3Entry(entry_count, OFFSET_VIEW_COUNT, int*, view_count, int* out) {
        auto result = ((view_count_t)entry_count.m_pOriginal)(out);
        __int64 module = entry_count.m_target - entry_count.m_offset;
        if (auto lab = Lab::Get()) {
            static long long s_last;
            LARGE_INTEGER f; QueryPerformanceFrequency(&f);
            long long now = Now();
            lab->ticks = now - s_last, s_last = now;
            lab->frequency = f.QuadPart;
            lab->module = module;
            lab->tls = (*(long long**)(__readgsqword(0x58) + 8ull * *(unsigned*)(module + 0xA39F9C))) ?
                       *(long long*)(__readgsqword(0x58) + 8ull * *(unsigned*)(module + 0xA39F9C)) : 0;

            auto table = (Region*)(module + OFFSET_HALO3_PV_SPLITSCREEN_TABLE);
            DWORD old;
            int columns = Lab::Columns(*lab);
            if (columns != s_columns && VirtualProtect(table, sizeof(Region) * 20, PAGE_READWRITE, &old)) {
                if (!s_columns) memcpy(s_table, table + 4, sizeof(s_table));
                if (!columns) memcpy(table + 4, s_table, sizeof(s_table));
                else for (int players = 1; players <= 4; ++players)
                    for (int slot = 0; slot < players; ++slot) table[players * 4 + slot] = Cell(slot, columns);
                s_columns = columns;
            }
        }
        return result;
    }

    // The game marks its last view, and that view's drawing acts on it: the mark belongs to the last extra one.
    Halo3Entry(entry_prepare, OFFSET_VIEW_PREPARE, void, view_prepare, unsigned char* view, int index) {
        auto lab = Lab::Get();
        if (lab && lab->extras > 0 && !s_drawing) view[0x2814] = 0;
        ((view_prepare_t)entry_prepare.m_pOriginal)(view, index);
    }

    Halo3Entry(entry_draw, OFFSET_VIEW_DRAW, void, view_draw, unsigned char* view) {
        auto lab = Lab::Get();
        ((view_draw_t)entry_draw.m_pOriginal)(view);
        if (s_drawing || !lab || *(int*)(view + 0x27E8) + 1 != *(int*)(view + 0x27EC)) return;
        ++lab->frames;
        auto game = *(unsigned char**)(Lab::Banks::GameData(entry_draw.m_target - entry_draw.m_offset) + 0x48);
        if (!game || game[0x10] != 2) { // not multiplayer: no players beyond the seats
            lab->extras = lab->grid = lab->bodies = 0;
            return;
        }
        lab->seats = *(int*)(view + 0x27EC), lab->seen = GetTickCount();
        if (lab->extras <= 0) return;

        __int64 module = entry_draw.m_target - entry_draw.m_offset;
        auto views = (unsigned char*)(module + OFFSET_VIEWS);
        auto tls = Lab::Banks::GameData(module);
        int players = *(int*)(view + 0x27EC), type = *(int*)(view + 0x27F0);
        auto table = (Region*)(module + OFFSET_HALO3_PV_SPLITSCREEN_TABLE) + players * 4;
        long long start = Now();
        s_drawing = true;

        // Players five to eight are drawn as users 0 to 3, with their bank in place of the first. This thread's game state
        // is a copy the game renews each frame, so nothing need be kept but what the views keep themselves (exposure).
        static Lab::Banks::Bank s_first, s_second;
        static unsigned char s_view_first[0xDA0], s_view_second[0xDA0];
        static bool s_has_view = false;
        bool banked = Lab::Banks::Drawn(tls, s_second);
        ++lab->log[banked ? 11 : 12];
        auto kept = *(unsigned char**)(tls + 0x510);
        if (banked) {
            Lab::Banks::Save(tls, s_first);
            memcpy(s_view_first, kept, sizeof(s_view_first));
            Lab::Banks::Load(tls, s_second);
            if (s_has_view) memcpy(kept, s_view_second, sizeof(s_view_second));
        }
        DWORD old;
        VirtualProtect(table, sizeof(Region) * 4, PAGE_READWRITE, &old);
        int count = lab->extras < Lab::kExtras ? lab->extras : Lab::kExtras;
        for (int i = 0; i < count; ++i) {
            int seat = banked && i < 4 ? i : 0;
            auto own = views + seat * kViewSize;
            Region saved = table[seat];
            memcpy(s_saved, own, kViewSize);
            table[seat] = Cell(players + i, s_columns ? s_columns : 3);
            float camera[0x3D0 / 4];
            memcpy(camera, *(unsigned char**)(tls + 0x578) + 0x11C + seat * 0x3D0, sizeof(camera) - 0x11C);
            if (!lab->same && !(banked && Lab::g_bodies[seat].here)) { // position at 0, forward at 10, up at 13
                float a = lab->yaw * (i + 1), c = cosf(a), s = sinf(a);
                for (int v : {10, 13}) {
                    float x = camera[v], y = camera[v + 1];
                    camera[v] = x * c - y * s, camera[v + 1] = x * s + y * c;
                }
            }
            for (int k = 0; k < 3; ++k) camera[k] -= camera[10 + k] * lab->back;
            ((void (*)(void*, int, int, int, int, void*))(module + OFFSET_HALO3_PF_VIEW_SETUP))(own, seat, players, type, seat, camera);
            own[0x2814] = i + 1 == count;
            view_prepare(own, seat);
            ((view_draw_t)entry_draw.m_pOriginal)(own);
            memcpy(own, s_saved, kViewSize);
            table[seat] = saved;
        }
        if (banked) {
            memcpy(s_view_second, kept, sizeof(s_view_second)), s_has_view = true;
            memcpy(kept, s_view_first, sizeof(s_view_first));
            Lab::Banks::Load(tls, s_first);
        }
        lab->log[10] = GetCurrentThreadId();
        s_drawing = false;
        lab->extra_ticks = Now() - start;
    }
}

#endif
