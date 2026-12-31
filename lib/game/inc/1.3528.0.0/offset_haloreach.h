#pragma once

#include "Offset.h"

DefOffset(OFFSET_HALOREACH_PF_ENGINE, 0x34818)
DefOffset(OFFSET_HALOREACH_PF_WORLD, 0x575AC)
DefOffset(OFFSET_HALOREACH_PF_RENDER, 0xC33F8)//0xC3324

DefOffset(OFFSET_HALOREACH_PF_COOP_JOIN, 0x397354)//0x3971C4
DefOffset(OFFSET_HALOREACH_PF_COOP_REJOIN, 0x394A2C)//0x39489C

DefOffset(OFFSET_HALOREACH_PF_ADD_LOCAL_PLAYER, 0x43DC8)

DefOffset(OFFSET_HALOREACH_PF_GET_SPLITSCREEN_PLAYER_COUNT, 0xC30D0)
DefOffset(OFFSET_HALOREACH_PF_SPLITSCREEN_RESOLUTION_RESOURCE, 0x2CA86C)
DefOffset(OFFSET_HALOREACH_PF_DRAW_SPLITSCREEN_BLACK_BARS, 0x2C6D84)
DefOffset(OFFSET_HALOREACH_PF_UPDATE_PLAYER_HUD_VIEW, 0x2D94BC)
DefOffset(OFFSET_HALOREACH_PF_SELECT_HUD_LAYOUT_SUBRECORD, 0x2D91BC)
DefOffset(OFFSET_HALOREACH_PF_HUD_ANCHOR, 0x2D846C)
DefOffset(OFFSET_HALOREACH_PF_PROJECT_HUD_MARKER, 0x2E1430)
DefOffset(OFFSET_HALOREACH_PF_CAMERA_BASIS, 0x2884BC)
DefOffset(OFFSET_HALOREACH_PF_CAMERA_ASPECT_RECT, 0x287F58)
DefOffset(OFFSET_HALOREACH_PF_COMPUTE_VIEWPORT_RECT, 0x287C5C)
DefOffset(OFFSET_HALOREACH_PF_IS_PLAYER_SLOT_VALID, 0x53F98)
DefOffset(OFFSET_HALOREACH_PF_ASSIGN_PLAYER_SLOT, 0x53D7C)
DefOffset(OFFSET_HALOREACH_PF_FIND_PLAYER_SLOT, 0xC3140)
DefOffset(OFFSET_HALOREACH_PF_UPDATE_LOOK_BLEND, 0xC777C)
DefOffset(OFFSET_HALOREACH_PF_GET_CONTROLLER_RECORD, 0x23F70)
DefOffset(OFFSET_HALOREACH_DAT_SHARED_INPUT_FLAG, 0x2DFBE84)
DefOffset(OFFSET_HALOREACH_PF_SET_SHARED_INPUT_FLAG, 0x5C980)
DefOffset(OFFSET_HALOREACH_DAT_TLS_INDEX, 0xC17B18)
DefOffset(OFFSET_HALOREACH_DAT_CURRENT_HUD_PLAYER, 0xD1F71C)
DefOffset(OFFSET_HALOREACH_DAT_CURRENT_HUD_RESOLUTION, 0xD1F710)
DefOffset(OFFSET_HALOREACH_DAT_TAG_SEGMENT_TABLE, 0x4E39F20)
DefOffset(OFFSET_HALOREACH_PF_APPLY_RAW_INPUT, 0xC88C8)
// Native FOV baseline seam (docs/REVERSE_ENGINEERING.md, "Halo Reach split-screen FOV").
// APPLY_RAW_INPUT above is the same function the observer loop calls first
// per slot (it copies the director camera command into the slot record).
DefOffset(OFFSET_HALOREACH_PF_GET_FOV_BASELINE, 0xC8554)
DefOffset(OFFSET_HALOREACH_PF_DIRECTOR_UPDATE, 0xC4458)
DefOffset(OFFSET_HALOREACH_PF_DIRECTOR_SLOT_PREUPDATE, 0xC5040)
DefOffset(OFFSET_HALOREACH_PF_OBSERVER_UPDATE, 0xC7F98)
DefOffset(OFFSET_HALOREACH_PF_UPDATE_PLAYER_FRAME, 0x26C204)
DefOffset(OFFSET_HALOREACH_PF_BUILD_VIEW_MATRICES, 0x28AF8C)
DefOffset(OFFSET_HALOREACH_PF_UPDATE_PLAYER_FRAME_INNER, 0x26C6DC)
DefOffset(OFFSET_HALOREACH_PF_RT_POOL_INIT, 0x266F90)
DefOffset(OFFSET_HALOREACH_PF_RT_POOL_RELEASE, 0x2670FC)
DefOffset(OFFSET_HALOREACH_DAT_RT_SCRATCH_DEPTH, 0x4E38CA8)
DefOffset(OFFSET_HALOREACH_PF_RT_DESC_PATCH, 0x266D60)
DefOffset(OFFSET_HALOREACH_PF_RT_REQUEST, 0x2D4220)
DefOffset(OFFSET_HALOREACH_PF_RT_COMPUTE_SIZE, 0x2663B8)
DefOffset(OFFSET_HALOREACH_PF_RT_CREATE, 0x2669E8)
DefOffset(OFFSET_HALOREACH_PF_UPLOAD_CONSTANT, 0x271200)
DefOffset(OFFSET_HALOREACH_PF_LOADOUT_TEMPLATE_RESOLVE,  0x2EEB94)
DefOffset(OFFSET_HALOREACH_PF_LOADOUT_TEMPLATE_RESOLVE2, 0x2EEC90)
DefOffset(OFFSET_HALOREACH_PF_LOADOUT_BUILD, 0x2C9E00)
// Generic per-window CUI draw (FUN_1802aab24). Per-player call site is
// UpdatePlayerFrame 0x26CEE4; windows 4/5 come from 0x26FCE5 / 0x26FACD.
DefOffset(OFFSET_HALOREACH_PF_CUI_WINDOW_DRAW, 0x2AAB24)

// Split-screen render-quality throttle (FUN_180270258). Called once per frame
// from UpdateAllPlayerViews at 0xC358E. Selects one 0x50-byte record by
// GetSplitscreenPlayerCount() - index (count-1) - and copies it to the live
// block, which 0x270349 is the only writer of in the whole DLL.
//
// Source preference inside the selector:
//   USE_STATIC != 0                          -> STATIC_TABLE
//   [SCENARIO_GLOBALS]+0x724 is a valid tagref -> that tag's block
//   else [ENGINE_GLOBALS]+0x554 -> body +0x64 -> that tag's block
//   any of those missing, or block shorter than the player count -> STATIC_TABLE
DefOffset(OFFSET_HALOREACH_PF_APPLY_RENDER_THROTTLE,       0x270258)
// The selector's own CALL GetSplitscreenPlayerCount, and the production seam:
// on this build the site is E8 6D 2E E5 FF (CALL 0xC30D0), so B8 01 00 00 00
// (MOV EAX, 1) is an exact 5-byte replacement that pins the record index to the
// 1-player entry. Build-specific, and CPatch does not verify the original bytes
// before writing - same as every other entry in the embed patch list.
DefOffset(OFFSET_HALOREACH_PF_RENDER_THROTTLE_COUNT_CALL,  0x27025E)
DefOffset(OFFSET_HALOREACH_DAT_RENDER_THROTTLE_LIVE,       0xCA0240)   // 0x50 bytes
DefOffset(OFFSET_HALOREACH_DAT_RENDER_THROTTLE_TABLE,      0xB43E40)   // 4 x 0x50, index = count-1
DefOffset(OFFSET_HALOREACH_DAT_RENDER_THROTTLE_USE_STATIC, 0x4E389B0)  // byte, !=0 forces STATIC_TABLE
DefOffset(OFFSET_HALOREACH_DAT_SCENARIO_GLOBALS,           0xC1A230)   // ptr; tagref at +0x724
DefOffset(OFFSET_HALOREACH_DAT_ENGINE_GLOBALS,             0xC1A238)   // ptr; tagref at +0x554
DefOffset(OFFSET_HALOREACH_DAT_TAG_INDEX_TABLE,            0xC1A600)   // ptr; 8-byte entries, handle at +4

// MCC quality-tier post-process. The throttle tail is its only caller: it
// rewrites the live block in place as clamp(field * tierMultiplier, lo, hi),
// the multiplier chosen per category from the MCC graphics setting bytes at
// 0x29F5909-0x29F5912. Runs only when the gate pointer is non-null.
// Signature: void(unused, const void* src, void* dst) - src and dst are the
// same buffer at the native call site.
DefOffset(OFFSET_HALOREACH_PF_APPLY_QUALITY_TIER,          0x3AEF8)
DefOffset(OFFSET_HALOREACH_DAT_QUALITY_TIER_GATE,          0xC1A100)

// The MCC graphics setting bytes the tier pass reads: 10 bytes,
// 0x29F5909..0x29F5912. Per category 0 = low/off (and ORs feature-disable bits
// into the live flags word), 2 = high, anything else = x1.0 passthrough.
// Read-only in this DLL - no writer exists here; the MCC host pushes them in.
//   +0 aniso  +1 lighting  +2 effects  +3 shadows  +4 detail/LOD
//   +5 (flags 0x28 only)   +6 water    +7 (unused by the tier pass)
//   +8 (flags 0x400)       +9 (flags 0x800)
DefOffset(OFFSET_HALOREACH_DAT_MCC_QUALITY_SETTINGS,       0x29F5909)
#define OFFSET_HALOREACH_V_MCC_QUALITY_SETTING_COUNT    10

// Every skinned object drawn in a frame (any view, shadows too) gets its bone
// matrices from one pool of 0x35C00 bytes (nodes x 0x30 + 0x48 each), reset
// every frame. The allocator (0x25093C: mov ecx, 0x35C00 ... shl r10d, 0x12)
// returns frame << 18 | byte offset, or -1 once it's full (the last 0x5000 are
// kept for its flagged callers); users address it with lea reg, [pool] and
// `and reg, 0x3FFFF`. haloreach/skinning.cpp moves it to a bigger buffer.
DefOffset(OFFSET_HALOREACH_DAT_SKINNING_POOL,           0xC51C40)
DefOffset(OFFSET_HALOREACH_PF_SKINNING_POOL_ALLOCATE,   0x25093C)

#define OFFSET_HALOREACH_V_ENTRY_PLAYERS 0x3
#define OFFSET_HALOREACH_V_ENTRY_PLAYERS_ACTION 0x23
#define OFFSET_HALOREACH_V_ENTRY_SPLIT_SCREEN 0x2B

// Split-screen layout (mcc/module/patch/SplitscreenConfigStore, haloreach/blackbars.cpp, loadout.cpp)
DefOffset(OFFSET_HALOREACH_PV_SPLITSCREEN_TABLE, 0xB43C40) // c_splitscreen_config::m_config_table, {x0, y0, x1, y1, variant}[players * 4 + slot]
DefOffset(OFFSET_HALOREACH_PV_SCREEN_SIZE, 0xB43A90) // int width, height of the backbuffer the views are laid out on
DefOffset(OFFSET_HALOREACH_PF_FILL_RECT, 0xD3774) // void (short rect[4] {top, left, bottom, right}, unsigned argb)
DefOffset(OFFSET_HALOREACH_PF_RENDER_SETUP_1, 0x274488) // (int, int) - the bar painter calls it with (0, 1) ...
DefOffset(OFFSET_HALOREACH_PF_RENDER_SETUP_2, 0x2743A4) // (int) - ... and this with 0, before drawing

// Split-screen render targets (haloreach/splitscreen_rt.cpp)
DefOffset(OFFSET_HALOREACH_DAT_RT_DESC_TABLE, 0xBB9230) // the pool's target descriptors, 0x58 each
DefOffset(OFFSET_HALOREACH_DAT_RT_STOCK_FRAC_W, 0xA8AE58) // float 0.805208325: RT_COMPUTE_SIZE's two-player width ...
DefOffset(OFFSET_HALOREACH_DAT_RT_STOCK_FRAC_H, 0xA8AD74) // float 0.5: ... and height (a shared constant, read only)

// CUI canvas scale (haloreach/cui_canvas_scale.cpp)
DefOffset(OFFSET_HALOREACH_DAT_CUI_CANVAS_SCALE, 0xB4BBD8) // float x, y: backbuffer size over the 1152x720 canvas
DefOffset(OFFSET_HALOREACH_DAT_CUI_CANVAS_CACHE_W, 0x4E38C8C) // int backbuffer width the scale was worked out for ...
DefOffset(OFFSET_HALOREACH_DAT_CUI_CANVAS_CACHE_H, 0x4E38C94) // int ... and height
DefOffset(OFFSET_HALOREACH_V_CUI_WINDOW_DRAW_RETURN, 0x26CEE9) // where UpdatePlayerFrame's (per-player) call to CUI_WINDOW_DRAW returns

// HUD layout (haloreach/hud_layout_probe.cpp, hud_anchor.cpp)
DefOffset(OFFSET_HALOREACH_V_SELECT_HUD_LAYOUT_RETURN, 0x2D95DF) // where UpdatePlayerHudView's call to SELECT_HUD_LAYOUT_SUBRECORD returns
DefOffset(OFFSET_HALOREACH_DAT_HUD_VIEW_BOUNDS, 0xD1F6D0) // short y0, x0, y1, x1 of the slot whose HUD is laid out
DefOffset(OFFSET_HALOREACH_PV_HUD_CANVAS, 0xD1F6F0) // float width, height of that slot's HUD virtual canvas
DefOffset(OFFSET_HALOREACH_DAT_HUD_BASIS, 0xD1F740) // float4[5], ending where the next begins
DefOffset(OFFSET_HALOREACH_DAT_HUD_SCREEN_SCALE_AND_OFFSET, 0xD1F790) // chud_screen_scale_and_offset: float xInset, yInset, halfW, halfH

// Per-player HUD (mcc/hud; the player is DAT_CURRENT_HUD_PLAYER, the canvas PV_HUD_CANVAS). Where the per-widget
// get_hud_element_transform call (0x2D93A4, widget anchor -> element) returns. UpdatePlayerHudView already asks for the
// motion sensor (element 1) once per view and bakes the answer into the radar centre the dish and blips draw from, so a
// dish widget asking again here would get it twice.
DefOffset(OFFSET_HALOREACH_V_HUD_WIDGET_TRANSFORM_RETURN, 0x2D9443)

// Dev Tools' resolution/FOV table dump (mcc/module/Module.cpp)
DefOffset(OFFSET_HALOREACH_PF_GET_SPLITSCREEN_SLOT_TOKEN, 0x53EC8) // unsigned (int slot)
DefOffset(OFFSET_HALOREACH_PF_RESOLVE_HUD_PROFILE, 0x2C2F60) // int (unsigned token)
DefOffset(OFFSET_HALOREACH_DAT_PLAYER_VIEW_CONTAINER, 0x4E38C68) // the per-player view container*
DefOffset(OFFSET_HALOREACH_DAT_VIEW_CONTEXT, 0x4E389A8) // void*, SELECT_HUD_LAYOUT_SUBRECORD's context

// Players beyond the four (haloreach/extra; docs/EXTRA_PLAYERS.md). A "user" is one of the four local players.
DefOffset(OFFSET_HALOREACH_PF_PLAYERS_UPDATE, 0x47050)   // void (update*): what every player does this tick: +8 which act, +0x10 how, 0xA8 each
DefOffset(OFFSET_HALOREACH_PF_PLAYER_SET, 0x4482C)       // void (int player, bool new, bool, options*) - fills one in from its options
DefOffset(OFFSET_HALOREACH_PF_PLAYER_BACK_1, 0x3AA1B0)   // void (int player) - after that, for one who had left: these three
DefOffset(OFFSET_HALOREACH_PF_PLAYER_BACK_2, 0x104ADC)
DefOffset(OFFSET_HALOREACH_PF_PLAYER_BACK_3, 0x68B744)
DefOffset(OFFSET_HALOREACH_PF_PLAYER_LEFT, 0x52514)      // void (int player, bool)
DefOffset(OFFSET_HALOREACH_PF_PLAYER_SET_CONFIGURATION, 0x440A4) // void (int player, const configuration*)
DefOffset(OFFSET_HALOREACH_PF_CONTROL_SET_UNIT, 0x62E5C) // void (int user, int unit)
DefOffset(OFFSET_HALOREACH_PF_OUTPUT_SET_UNIT, 0x62F64)  // void (int user, int unit)
DefOffset(OFFSET_HALOREACH_PF_FP_SET_UNIT, 0x2B421C)     // bool (int user, int unit, bool)
DefOffset(OFFSET_HALOREACH_PF_HUD_SET_UNIT, 0x104F34)    // void (int user, int unit)
DefOffset(OFFSET_HALOREACH_PF_CONTROL_UPDATE, 0x35834)   // void (float, float dt, float game_dt) - the users' input to what they do
DefOffset(OFFSET_HALOREACH_PV_PREFERENCES, 0x287F5F0)    // the users', 0x7C each; their input at +0x9A4, 0x700 each
DefOffset(OFFSET_HALOREACH_PF_INPUT_READ, 0xD1540)       // void () - every controller's state to the users' input
DefOffset(OFFSET_HALOREACH_PV_CONTROLLERS, 0x2DFC220)    // unsigned: which are there; then their states, 0x3C each
DefOffset(OFFSET_HALOREACH_PV_INPUT_KIND, 0x2DFBE74)     // int[4]: 0 a controller, else keyboard and mouse
DefOffset(OFFSET_HALOREACH_PV_NO_KEYBOARD, 0x46EFBC0)    // bool: the keyboard isn't the game's now
DefOffset(OFFSET_HALOREACH_PF_CONTROL_USER, 0x61A38)     // void (int player, int user, int controller, float dt, float game_dt)
DefOffset(OFFSET_HALOREACH_PF_CONTROL_ACTION, 0x628B0)   // void (int user, action*)
DefOffset(OFFSET_HALOREACH_PF_CONTROL_DONE, 0x663BC)     // void (int user)
DefOffset(OFFSET_HALOREACH_PF_RUMBLE, 0xDB19C)           // four 16 bit motors (rumble*) - a user's
DefOffset(OFFSET_HALOREACH_PF_RUMBLE_FUNCTION, 0x163DA4) // void (function*) - one of its eight goes on
DefOffset(OFFSET_HALOREACH_PF_PREFERENCES_DEFAULT, 0xD22EC) // void (preferences*)
DefOffset(OFFSET_HALOREACH_PF_PREFERENCES_ACTION, 0x3C724)  // int (char) - the game's number for an action of MCC's mapping
DefOffset(OFFSET_HALOREACH_PF_SETTINGS_LOAD, 0x2EDA08)      // void (int user, settings*) - from the user's MCC profile
DefOffset(OFFSET_HALOREACH_PF_SETTINGS_APPEARANCE, 0x2C7A18) // void (const settings*, appearance*)
DefOffset(OFFSET_HALOREACH_PF_TICK_EFFECTS, 0x1621E8)    // void () - the end of a tick, after the users' arms
DefOffset(OFFSET_HALOREACH_PF_FP_TICK_USER, 0x2B26C4)    // void (int user)
DefOffset(OFFSET_HALOREACH_PF_FP_FRAME, 0x2B2610)        // void () - first person: the last per-user step of a frame
DefOffset(OFFSET_HALOREACH_PV_FP_DIRTY, 0x4E38B62)       // char: it has something to do
DefOffset(OFFSET_HALOREACH_PF_HUD_USER, 0x2BF11C)        // void (hud*, float dt, bool)
DefOffset(OFFSET_HALOREACH_RENDER_VIEW_COUNT_RETURN, 0xC3463) // where the renderer's call to GET_SPLITSCREEN_PLAYER_COUNT returns
DefOffset(OFFSET_HALOREACH_PF_VIEW_DRAW, 0xC31F4)        // void (camera*, view*, int index)
DefOffset(OFFSET_HALOREACH_PF_VIEWS_DONE, 0x26FA20)      // void (void*, int, int) - after the renderer's last view (and elsewhere)
DefOffset(OFFSET_HALOREACH_RENDER_VIEWS_DONE_RETURN, 0xC3922)
DefOffset(OFFSET_HALOREACH_PV_VIEWS, 0x29F2B90)          // the users' views, 0xA40 each
DefOffset(OFFSET_HALOREACH_PV_VIEW_CAMERA, 0xC9FAE0)     // the camera of the one being drawn
DefOffset(OFFSET_HALOREACH_PV_VIEW_PLACE, 0xC4D890)      // float x, y, width, height: ... and its place on the screen
// a view's own target onto the screen: what the renderer does after each view
DefOffset(OFFSET_HALOREACH_PV_VIEW_TARGET, 0x4E38A08)    // int: which size of target it draws to; 0: the screen itself
DefOffset(OFFSET_HALOREACH_PV_VIEW_TEXTURES, 0xC8E530)   // the target's textures: flags, ... +0x50 entries of 0x88 bytes, +0x58 int
DefOffset(OFFSET_HALOREACH_PV_VIEW_TEXTURE, 0xCA03A0)    // the texture to draw from
DefOffset(OFFSET_HALOREACH_PV_VIEW_TEXTURE_KEY, 0xB44470) // long long: ... and what it was, -1: set it again
DefOffset(OFFSET_HALOREACH_PV_VIEW_TEXTURE_CHANGED, 0xCA02D8) // unsigned: a bit for each
DefOffset(OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_1, 0x274524) // void (int, int, int)
DefOffset(OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_2, 0x274EF8) // void (int, int, int, int)
DefOffset(OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_3, 0x274FAC) // void (int, int)
DefOffset(OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_4, 0x252488) // void (int)
DefOffset(OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_5, 0x252020) // bool (int shader, int, int, int, long long)
DefOffset(OFFSET_HALOREACH_PF_VIEW_TO_SCREEN_6, 0x27378C) // void (int, int, const float place[4], const float from[4])
DefOffset(OFFSET_HALOREACH_RENDER_VIEW_COPY_RETURN, 0xC384A) // where the renderer's own call to it returns
// ... what happens to a player reaches their user
DefOffset(OFFSET_HALOREACH_PF_NEXT_USER, 0x54044)        // bool ({player, user}*) - the next user who has the player
DefOffset(OFFSET_HALOREACH_NEXT_USER_RETURN_SPAWN_1, 0x4B2E0) // where these ask it for the first, and the next
DefOffset(OFFSET_HALOREACH_NEXT_USER_RETURN_SPAWN_2, 0x4B318)
DefOffset(OFFSET_HALOREACH_NEXT_USER_RETURN_HUD, 0x4985F)     // the HUD is reset
DefOffset(OFFSET_HALOREACH_NEXT_USER_RETURN_CAMERA, 0xC4C68)  // the camera turns with a new body
DefOffset(OFFSET_HALOREACH_NEXT_USER_RETURN_MESSAGE, 0xD3A8E) // text on the HUD
DefOffset(OFFSET_HALOREACH_NEXT_USER_RETURN_DEATH, 0x104A21)
DefOffset(OFFSET_HALOREACH_NEXT_USER_RETURN_EFFECT_1, 0x1204C4) // an effect's screen flash, shake, rumble
DefOffset(OFFSET_HALOREACH_NEXT_USER_RETURN_EFFECT_2, 0x120514)
DefOffset(OFFSET_HALOREACH_NEXT_USER_RETURN_SHAKE_1, 0x16279A)  // the same for damage
DefOffset(OFFSET_HALOREACH_NEXT_USER_RETURN_SHAKE_2, 0x16282C)
DefOffset(OFFSET_HALOREACH_NEXT_USER_RETURN_RUMBLE_1, 0x1B4B5B)
DefOffset(OFFSET_HALOREACH_NEXT_USER_RETURN_RUMBLE_2, 0x1B4BA3)
DefOffset(OFFSET_HALOREACH_NEXT_USER_RETURN_HURT, 0x488284)     // everyone's HUD hears who was hurt
DefOffset(OFFSET_HALOREACH_PF_UNIT_HURT, 0x487394)       // void (int unit, damage*)
DefOffset(OFFSET_HALOREACH_PF_UNIT_ZOOM_OFF, 0x485484)   // void (int unit, bool)
DefOffset(OFFSET_HALOREACH_PF_PLAYER_SWAP_WEAPON, 0x50368) // bool (int player, which*)
// ... first person arms
DefOffset(OFFSET_HALOREACH_PF_FP_EVENT, 0x2B0FE8)        // void (int unit, int, int event, int hand) - fire, reload, melee...
DefOffset(OFFSET_HALOREACH_PF_FP_HIDE, 0x2B0EE0)         // void (int unit, bool)
DefOffset(OFFSET_HALOREACH_PF_FP_OBJECT_GONE, 0x2B0B14)  // void (int object) - a weapon or unit is deleted
DefOffset(OFFSET_HALOREACH_PF_FP_POSE, 0xCF1A4)          // bool (int user, int weapon, int hand, node**, int* count) - between ticks
DefOffset(OFFSET_HALOREACH_PF_FP_SWAY, 0xCF51C)          // bool (int user, node*) - what the arms do to the camera
DefOffset(OFFSET_HALOREACH_PF_FP_DIRECTION, 0xCF408)     // bool (int user, int which, float out[3]) - likewise the aim
DefOffset(OFFSET_HALOREACH_PV_INTERPOLATION, 0xC4D958)   // the store with the poses of the last ticks*
DefOffset(OFFSET_HALOREACH_PV_INTERPOLATE, 0xB01604)     // char: movement is smoothed between ticks
DefOffset(OFFSET_HALOREACH_PF_NODE_BLEND, 0xCDFFC)       // void (node* from, node* to, float, node* out)
// ... effects, drawn for the eyes of one user or of nobody in particular (-1)
DefOffset(OFFSET_HALOREACH_PF_FP_USER_WITH_WEAPON, 0x2AFCEC) // int (int weapon)
DefOffset(OFFSET_HALOREACH_FP_MARKERS_HOLDER_RETURN, 0x2AFE29) // where the search for a marker on it asks that
DefOffset(OFFSET_HALOREACH_PF_EFFECTS_FP_WEAPON, 0x11A3C0) // void (int user, int weapon, bool comes)
DefOffset(OFFSET_HALOREACH_PF_PARTICLES_SORT, 0x1D4DB4)  // void (int user)
DefOffset(OFFSET_HALOREACH_PF_EFFECTS_DRAW, 0x119008)    // void (int user, int pass)
DefOffset(OFFSET_HALOREACH_PF_CAMERA_OF_USER, 0xC84EC)   // camera* (int user)
DefOffset(OFFSET_HALOREACH_PV_SORTING_CAMERA, 0x4E30730) // camera*: the one particles are sorted for
// ... sound
DefOffset(OFFSET_HALOREACH_PV_SOUND_STATE, 0xC1A3E8)     // the sound state*, with an ear for each user
DefOffset(OFFSET_HALOREACH_PF_SOUND_NEAREST, 0x28EFC)    // int (source*, float nearest, float farthest, float* distance) - an ear, or -1
DefOffset(OFFSET_HALOREACH_PF_SOUND_DISTANCE, 0x29114)   // float (int ear, source*) - squared
DefOffset(OFFSET_HALOREACH_PF_SOUND_PLACE, 0x66678)      // void () - takes the list of sounds and where each is
DefOffset(OFFSET_HALOREACH_PV_SOUND_PLACES, 0x27A81E0)   // ... that list
DefOffset(OFFSET_HALOREACH_PV_ACTIVE_BSPS, 0x4E2FB2C)    // unsigned: the parts of the map that are loaded, a bit each
DefOffset(OFFSET_HALOREACH_PF_AXES, 0xA7BEC)             // void (matrix*, const vector* forward, const vector* up)
DefOffset(OFFSET_HALOREACH_PF_TO_LOCAL, 0xA8F7C)         // void (const matrix*, const vector*, vector* out)
// ... shader constants
DefOffset(OFFSET_HALOREACH_PF_CONSTANTS_WRITE, 0x270FBC) // void (buffer*, int offset, const void*, int size)
DefOffset(OFFSET_HALOREACH_PF_CONSTANTS_SEND, 0x2715B0) // bool (list*) - those a shader uses, if changed, to the graphics card
DefOffset(OFFSET_HALOREACH_PV_CONSTANT_BUFFERS, 0x29F5A70) // 0x30 bytes each: +8 the contents, +0x18 ID3D11Buffer*
DefOffset(OFFSET_HALOREACH_PF_HINTS, 0x2C47DC)           // void (hints*) - a player's "out of ammo", "hold X to..."
// ... what the renderer remembers of each user
DefOffset(OFFSET_HALOREACH_PV_HIDDEN_WALLS, 0xCFB5F0)    // which wall pieces were hidden from whom (extra/Views.cpp)
DefOffset(OFFSET_HALOREACH_PV_HIDDEN_LIGHTS, 0xD0FDC0)   // ... and which lights
DefOffset(OFFSET_HALOREACH_PV_VIEW_NEEDS, 0x4E38B10)     // what the last view drew needs, at +8 its user, at +0x10 int[4] each user's
DefOffset(OFFSET_HALOREACH_PF_QUERY_NEW, 0x2933A4)       // void ({_, query*}*) - a new occlusion query, letting go of the old
DefOffset(OFFSET_HALOREACH_PF_EXPOSURE_ADAPT, 0x25DE08)  // void (settings*, exposure*, flags, 4 floats) - reads the oldest
DefOffset(OFFSET_HALOREACH_PF_EXPOSURE_KEEP, 0x25E1CC)   // void (exposure*, int surface) - copies the surface to be read later
DefOffset(OFFSET_HALOREACH_PF_TEXTURE_READABLE, 0x28ACC8) // ID3D11Resource* (texture*) - its copy the CPU can read
DefOffset(OFFSET_HALOREACH_PV_D3D_DEVICE, 0x4E38878)     // ID3D11Device*
// void (int object) - an object is deleted: what players aim at, their cameras, their rumble
DefOffset(OFFSET_HALOREACH_PF_PLAYERS_OBJECT_GONE, 0x522F8)
DefOffset(OFFSET_HALOREACH_PF_DIRECTOR_OBJECT_GONE, 0xC527C)
DefOffset(OFFSET_HALOREACH_PF_RUMBLE_OBJECT_GONE, 0x162308)
DefOffset(OFFSET_HALOREACH_PF_PLAYER_PLACE, 0x45AF4) // void (int player, const float* forward, const float* up) - they face this way: spawn points, teleporters
