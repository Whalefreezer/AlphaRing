#include "Halo3Banks.h"

#ifdef ALPHARING_LAB

// Step 1: views beyond the game's four, drawn in the same frame. The renderer (OFFSET_HALO3_PF_RENDER) sets up one view
// object per player, then prepares and draws each. After the last one this sets one of those objects up again with
// another camera and another rectangle, draws it, and puts it back.
#include <algorithm>
#include <intrin.h>
#include <d3d11.h>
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

    // What the renderer remembers of a user from one frame to the next, and it knows only four: whether each wall piece
    // and each light was hidden when it last asked the graphics card. Players five to eight have a set of their own; with
    // one set, what is hidden from player 5 went missing now and then for player 1.
    namespace Memory {
        constexpr int kEntries = 0xFFD, kKeys = kEntries * 4, kUsers = 4, kLights = 0x100;
        constexpr int kQueryNew = 0x2AB6D4, kDevice = 0x46BB830; // void ({_, query*}*): makes the query anew
        struct Part { int at, size; };
        constexpr Part kWalls{0xAB37A0, 0x147CC}, // 16 bytes an entry, with its query; who has it (FFFFFFFF: free); a bit for
                                                  // each entry a user has; how many
                       kLight{0xAC7F90, 0x2C08 * kUsers}, // a user's: how many, entries of 0x28 bytes, two tables of indices
                       kNeeds{0x46BBAE0, 8}, kNeeded{0x46BBAF0, 4 * kUsers}; // what the last view drew needs; each user's
        constexpr Part kParts[] = {kWalls, kLight, kNeeds, kNeeded};
        alignas(16) static unsigned char s_walls[kWalls.size], s_light[kLight.size], s_needs[kNeeds.size], s_needed[kNeeded.size];
        static unsigned char* const s_other[] = {s_walls, s_light, s_needs, s_needed};
        static void* s_device = nullptr;

        static void Swap(__int64 module) {
            for (int i = 0; i < 4; ++i) {
                auto own = (unsigned char*)(module + kParts[i].at);
                std::swap_ranges(own, own + kParts[i].size, s_other[i]);
            }
        }

        // Outside of a swap. As the game does when it has a new device; the queries stay for as long as that.
        static void Ready(__int64 module) {
            auto device = *(void**)(module + kDevice);
            if (device == s_device) return;
            auto query = (void (*)(void*))(module + kQueryNew); // lets go of the one there
            for (int i = 0; i < kEntries; ++i) {
                memset(s_walls + i * 16, 0, 8);
                query(s_walls + i * 16);
            }
            memset(s_walls + kEntries * 16, 0xFF, kKeys);
            memset(s_walls + kEntries * 16 + kKeys, 0, kWalls.size - kEntries * 16 - kKeys);
            for (int u = 0; u < kUsers; ++u) {
                auto light = s_light + u * 0x2C08;
                *(int*)light = 0;
                for (int i = 0; i < kLights; ++i) query(light + i * 0x28 + 0x10);
                memset(light + 0x2808, 0, 0x200), memset(light + 0x2A08, 0xFF, 0x200);
            }
            memset(s_needs, 0, sizeof(s_needs)), memset(s_needed, 0, sizeof(s_needed));
            s_device = device;
        }
    }

    static Lab::Banks::Bank s_second;
    static int s_extras = 0; // this frame's, whatever the switch says by the time they are drawn
    static bool s_banked = false, s_draws = false; // this frame: the players beyond the seats are at hand; are drawn

    static long long Now() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }

    // How bright a view turned out is read back three frames later, from one of 16 textures all views take in turn: enough
    // for four views, not for six. So what is kept for reading is the view's own: three for each of eight.
    namespace Exposure {
        DefOffset(OFFSET_ADAPT, 0x287288)     // void (settings*, exposure*, flags, 4 floats): reads the oldest
        DefOffset(OFFSET_KEEP, 0x287634)      // void (exposure*, int surface): copies the surface to be read later
        DefOffset(OFFSET_READABLE, 0x2A2258)  // ID3D11Resource* (texture*): the texture's copy the CPU can read
        constexpr int kSize = 0x368, kNext = 0x110;

        static ID3D11Texture2D* s_own[2][4][3];
        static void* s_device = nullptr;
        static thread_local ID3D11Texture2D** s_slot = nullptr; // while one of the two runs: the view's own
        static thread_local bool s_keeps = false;

        static ID3D11Texture2D** Slot(__int64 module, unsigned char* exposure) {
            if (auto device = *(void**)(module + Memory::kDevice); device != s_device) {
                for (auto& bank : s_own) for (auto& user : bank) for (auto& texture : user)
                    if (texture) texture->Release(), texture = nullptr;
                s_device = device;
            }
            auto at = exposure - *(unsigned char**)(Lab::Banks::GameData(module) + 0x510);
            int next = *(int*)(exposure + kNext);
            return at >= 0 && at < 4 * kSize && next >= 0 && next < 3 ? &s_own[s_drawing][at / kSize][next] : nullptr;
        }

        Halo3Entry(entry_readable, OFFSET_READABLE, ID3D11Resource*, readable, void* texture) {
            auto theirs = ((readable_t)entry_readable.m_pOriginal)(texture);
            if (!s_slot) return theirs;
            if (!*s_slot && s_keeps && theirs) { // made like the game's
                D3D11_TEXTURE2D_DESC desc;
                ((ID3D11Texture2D*)theirs)->GetDesc(&desc);
                ((ID3D11Device*)s_device)->CreateTexture2D(&desc, nullptr, s_slot);
            }
            return *s_slot ? *s_slot : theirs;
        }

        Halo3Entry(entry_adapt, OFFSET_ADAPT, void, adapt, void* settings, unsigned char* exposure, unsigned flags,
                   float a, float b, float c, float d) {
            s_slot = Slot(entry_adapt.m_target - entry_adapt.m_offset, exposure), s_keeps = false;
            ((adapt_t)entry_adapt.m_pOriginal)(settings, exposure, flags, a, b, c, d);
            s_slot = nullptr;
        }

        Halo3Entry(entry_keep, OFFSET_KEEP, void, keep, unsigned char* exposure, int surface) {
            s_slot = Slot(entry_keep.m_target - entry_keep.m_offset, exposure), s_keeps = true;
            ((keep_t)entry_keep.m_pOriginal)(exposure, surface);
            s_slot = nullptr;
        }
    }

    // Called by the renderer once a frame, before the views are set up. (By others too, at any time: the grid must not
    // change under a frame being drawn.)
    constexpr int kRenderCount = 0x18561A; // where the renderer's call returns to
    Halo3Entry(entry_count, OFFSET_VIEW_COUNT, int*, view_count, int* out) {
        auto result = ((view_count_t)entry_count.m_pOriginal)(out);
        __int64 module = entry_count.m_target - entry_count.m_offset;
        if (auto lab = Lab::Get(); lab && (__int64)_ReturnAddress() == module + kRenderCount) {
            s_extras = lab->extras < Lab::kExtras ? lab->extras : Lab::kExtras;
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
        if (!s_drawing && index == 0) {
            auto tls = Lab::Banks::GameData(entry_prepare.m_target - entry_prepare.m_offset);
            s_draws = lab && s_extras > 0;
            if (s_draws) {
                s_banked = Lab::Banks::Drawn(tls, s_second) && !(lab->skip > 0 && lab->frames % lab->skip == 0);
                ++lab->log[s_banked ? 11 : 12];
                // Not there for a frame: what these views showed last stays, rather than another player's picture.
                if (!s_banked && lab->bodies > 0) s_draws = false;
            }
        }
        if (s_draws && !s_drawing) view[0x2814] = 0;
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
        if (!s_draws) return;

        __int64 module = entry_draw.m_target - entry_draw.m_offset;
        auto views = (unsigned char*)(module + OFFSET_VIEWS);
        auto tls = Lab::Banks::GameData(module);
        int players = *(int*)(view + 0x27EC), type = *(int*)(view + 0x27F0);
        auto table = (Region*)(module + OFFSET_HALO3_PV_SPLITSCREEN_TABLE) + players * 4;
        long long start = Now();
        s_drawing = true;

        // Players five to eight are drawn as users 0 to 3, with their bank in place of the first. This thread's game state
        // is a copy the game renews each frame, so nothing need be kept but what the views keep themselves (exposure).
        static Lab::Banks::Bank s_first;
        static unsigned char s_view_first[0xDA0], s_view_second[0xDA0];
        static bool s_has_view = false;
        bool banked = s_banked;
        auto kept = *(unsigned char**)(tls + 0x510);
        if (banked) {
            Lab::Banks::Save(tls, s_first);
            memcpy(s_view_first, kept, sizeof(s_view_first));
            Lab::Banks::Load(tls, s_second);
            if (s_has_view) memcpy(kept, s_view_second, sizeof(s_view_second));
        }
        Memory::Ready(module);
        bool apart = !lab->off;
        if (apart) Memory::Swap(module);
        DWORD old;
        VirtualProtect(table, sizeof(Region) * 4, PAGE_READWRITE, &old);
        int count = s_extras;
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
        if (apart) Memory::Swap(module);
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
