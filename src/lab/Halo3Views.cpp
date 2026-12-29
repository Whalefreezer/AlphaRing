#include "Lab.h"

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

    constexpr int kViewSize = 0x2820;
    struct Region { float x0, y0, x1, y1; int variant; };

    static bool s_drawing = false;
    alignas(16) static unsigned char s_saved[kViewSize];
    static Region s_table[16];
    static bool s_patched = false;

    static Region Cell(int index) {
        float x = (float)(index % 3), y = (float)(index / 3);
        return {x / 3, y / 3, (x + 1) / 3, (y + 1) / 3, 3};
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
            if ((lab->grid != 0) != s_patched && VirtualProtect(table, sizeof(Region) * 20, PAGE_READWRITE, &old)) {
                if (!s_patched) {
                    memcpy(s_table, table + 4, sizeof(s_table));
                    for (int players = 1; players <= 4; ++players)
                        for (int slot = 0; slot < players; ++slot) table[players * 4 + slot] = Cell(slot);
                } else {
                    memcpy(table + 4, s_table, sizeof(s_table));
                }
                s_patched = !s_patched;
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
        if (lab->extras <= 0) return;

        __int64 module = entry_draw.m_target - entry_draw.m_offset;
        auto own = (unsigned char*)(module + OFFSET_VIEWS);
        int players = *(int*)(view + 0x27EC), type = *(int*)(view + 0x27F0), user = *(int*)(own + 0x27F4);
        auto region = (Region*)(module + OFFSET_HALO3_PV_SPLITSCREEN_TABLE) + players * 4;
        auto cameras = *(unsigned char**)(lab->tls + 0x578) + 0x11C;
        long long start = Now();
        s_drawing = true;
        Region saved = *region;
        memcpy(s_saved, own, kViewSize);
        DWORD old;
        VirtualProtect(region, sizeof(Region), PAGE_READWRITE, &old);
        for (int i = 0; i < lab->extras && i < Lab::kExtras; ++i) {
            *region = Cell(players + i);
            float camera[0x3D0 / 4];
            memcpy(camera, cameras, sizeof(camera));
            // position at 0, forward at 10, up at 13
            if (i < 4 && Lab::g_bodies[i].here) {
                auto& body = Lab::g_bodies[i];
                float cp = cosf(body.pitch), sp = sinf(body.pitch), cy = cosf(body.yaw), sy = sinf(body.yaw);
                memcpy(camera, body.eye, 12);
                camera[10] = cy * cp, camera[11] = sy * cp, camera[12] = sp;
                camera[13] = -cy * sp, camera[14] = -sy * sp, camera[15] = cp;
                for (int k = 0; k < 3; ++k) camera[k] -= camera[10 + k] * lab->back;
            } else if (!lab->same) {
                float a = lab->yaw * (i + 1), c = cosf(a), s = sinf(a);
                for (int v : {10, 13}) {
                    float x = camera[v], y = camera[v + 1];
                    camera[v] = x * c - y * s, camera[v + 1] = x * s + y * c;
                }
                for (int k = 0; k < 3; ++k) camera[k] -= camera[10 + k] * lab->back;
            }
            ((void (*)(void*, int, int, int, int, void*))(module + OFFSET_HALO3_PF_VIEW_SETUP))(own, 0, players, type, user, camera);
            own[0x2814] = i + 1 == lab->extras || i + 1 == Lab::kExtras;
            view_prepare(own, 0);
            ((view_draw_t)entry_draw.m_pOriginal)(own);
        }
        memcpy(own, s_saved, kViewSize);
        *region = saved;
        s_drawing = false;
        lab->extra_ticks = Now() - start;
    }
}

#endif
