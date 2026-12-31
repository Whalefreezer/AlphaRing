#pragma once

#include "Offset.h"


DefOffset(OFFSET_HALO4_PF_ENGINE, 0x616A8)
DefOffset(OFFSET_HALO4_PF_WORLD, 0x9A51C)//0x9A508
DefOffset(OFFSET_HALO4_PF_RENDER, 0x12259C)//0x12251C

DefOffset(OFFSET_HALO4_PF_COOP_JOIN, 0x56671C)//0x566794
DefOffset(OFFSET_HALO4_PF_COOP_REJOIN, 0x4E311B)//0x4E301B
DefOffset(OFFSET_HALO4_PF_COOP_PLAYER_LIMIT, 0x3F5D7)

DefOffset(OFFSET_HALO4_PF_ADD_LOCAL_PLAYER, 0x7D948)

#define OFFSET_HALO4_V_ENTRY_PLAYERS 0x1
#define OFFSET_HALO4_V_ENTRY_PLAYERS_ACTION 0x22

// c_splitscreen_config::m_config_table; the black-bar patches rewrite entries 8, 9 and 12 (0xE84E50, 0xE84E64, 0xE84EA0)
DefOffset(OFFSET_HALO4_PV_SPLITSCREEN_TABLE, 0xE84DB0)//0xE84DA0

// Left/Right split screen and each view's title-safe box (mcc/splitscreen/LeftRight); see offset_halo3.h for the signatures
DefOffset(OFFSET_HALO4_PV_SCREEN_SIZE, 0xE84608)
DefOffset(OFFSET_HALO4_PF_SPLITSCREEN_PLAYER_COUNT, 0x122188)
DefOffset(OFFSET_HALO4_PF_DRAW_SPLITSCREEN_BARS, 0x3C66D4)
DefOffset(OFFSET_HALO4_PF_FILL_RECT, 0x12D694)
DefOffset(OFFSET_HALO4_PF_RENDER_SETUP_1, 0x34D224) // (int, int) - the bar painter calls it with (0, 1) ...
DefOffset(OFFSET_HALO4_PF_RENDER_SETUP_2, 0x34D14C) // (int) - ... and this with 0, before drawing
DefOffset(OFFSET_HALO4_PF_RT_VARIANT_SIZE, 0x37E8B4) // (descriptor*, int* w, int* h, int* w2, int* h2, int* face, int index)
DefOffset(OFFSET_HALO4_PF_RT_POOL_RELEASE, 0x37F610)
DefOffset(OFFSET_HALO4_PF_RT_POOL_INIT, 0x37F3A8)
DefOffset(OFFSET_HALO4_PF_HUD_LAYOUT, 0x3BD78C) // int (int user) - the HUD layout by the view's table variant: 0x80076 full, 0x80077 half, 0x80078 quarter
DefOffset(OFFSET_HALO4_PF_COMPUTE_VIEWPORT_RECT, 0x38EE74) // (int slot, int players, short view[4], short box[4]) - a view and its title-safe box, as Reach's
DefOffset(OFFSET_HALO4_VIEWMODEL_ASPECT_DIVIDE, 0x34ED96) // divss xmm5, xmm0 - the first-person camera's field of view, times the screen's aspect, over the view's (in 0x34EC44)

// Halo 4's HUD in a Left/Right half (module/entry/halo4/hud_fit.cpp)
DefOffset(OFFSET_HALO4_PF_HUD_UPDATE, 0x3BCF88) // (hud*, int user) - updates a user's HUD screens
DefOffset(OFFSET_HALO4_PF_HUD_RENDER, 0x3F7A7C) // (?, int user, ?, ?) - draws a user's HUD
DefOffset(OFFSET_HALO4_PF_UI_WIDE, 0x3DBB8C) // bool () - the screen is wider than 16:9
DefOffset(OFFSET_HALO4_PF_UI_ASPECT, 0x3DBBEC) // float (bool inverse) - the screen's aspect over 16:9's (or its inverse)
DefOffset(OFFSET_HALO4_PF_UI_EXTRA_WIDTH, 0x3DBC40) // float () - UI units either side of a 1280-wide layout on a wider screen
DefOffset(OFFSET_HALO4_PF_UI_EXTRA_HEIGHT, 0x3DBC98) // float () - ... either side of a 720-high layout on a narrower one
DefOffset(OFFSET_HALO4_PF_UI_ANCHOR, 0x3FD3E8) // (element*, context*) - places an element anchored to the screen's edges
DefOffset(OFFSET_HALO4_PF_UI_FIT_RANGE, 0x4224F0) // (widget*, context*) - fits a widget's extent to the screen's shape
DefOffset(OFFSET_HALO4_PF_UI_USER_INDEX, 0x3A7BDC) // int (int user id) - the local user index of a UI context's user (+0x28)
DefOffset(OFFSET_HALO4_PF_UI_SCREEN_RENDER, 0x3D6184) // (screen*, context*) - draws a UI screen, translated by the extra width/height
DefOffset(OFFSET_HALO4_VT_HUD_RETICLE_GROUP, 0xD6C2D0) // the vtable of the widget group holding the crosshair
DefOffset(OFFSET_HALO4_VT_UI_GROUP, 0xD7DE70) // the vtable of a UI screen's top-level widget groups

// Players beyond the four (halo4/extra; docs/EXTRA_PLAYERS.md). A "user" is one of the four local players.
DefOffset(OFFSET_HALO4_DAT_TLS_INDEX, 0x1057218)      // unsigned: the thread's game state is in this TLS slot
DefOffset(OFFSET_HALO4_PF_PLAYERS_UPDATE, 0x82330)    // void (update*): what every player does this tick: +8 which act, +0x10 how, 0x100 each
DefOffset(OFFSET_HALO4_PF_PLAYER_BACK, 0x7E468)       // void (int player, options*, bool) - one who had left
DefOffset(OFFSET_HALO4_PF_PLAYER_LEFT, 0x9184C)       // void (int player, bool)
DefOffset(OFFSET_HALO4_PF_PLAYER_SET_CONFIGURATION, 0x7DE00) // void (int player, const configuration*)
DefOffset(OFFSET_HALO4_PF_CONTROL_SET_UNIT, 0xA8294)  // void (int user, int unit)
DefOffset(OFFSET_HALO4_PF_OUTPUT_SET_UNIT, 0xA8398)   // void (int user, int unit)
DefOffset(OFFSET_HALO4_PF_FP_SET_UNIT, 0x3B7D68)      // bool (int user, int unit, bool)
DefOffset(OFFSET_HALO4_PF_HUD_SET_UNIT, 0x1CD2A4)     // void (int user, int unit)
DefOffset(OFFSET_HALO4_PF_CONTROL_UPDATE, 0x62A0C)    // void (float, float dt, float game_dt) - the users' input to what they do
DefOffset(OFFSET_HALO4_PV_PREFERENCES, 0x2E94AD0)     // the users', 0x18C each; their input at +0xF04, 0x7E8 each
DefOffset(OFFSET_HALO4_PF_INPUT_READ, 0x13FA88)       // void () - every controller's state to the users' input
DefOffset(OFFSET_HALO4_PV_CONTROLLERS, 0x28ACA70)     // unsigned: which are there; then their states, 0x3C each
DefOffset(OFFSET_HALO4_PV_INPUT_KIND, 0x28AC6C4)      // int[4]: 0 a controller, else keyboard and mouse
DefOffset(OFFSET_HALO4_PV_NO_KEYBOARD, 0x3716EB0)     // bool: the keyboard isn't the game's now
DefOffset(OFFSET_HALO4_DAT_SHARED_INPUT_FLAG, 0x28AC6D4) // bool: every user has the same input
DefOffset(OFFSET_HALO4_PF_CONTROL_USER, 0xA6BA8)      // void (int player, int user, int controller, float dt, float game_dt)
DefOffset(OFFSET_HALO4_PF_CONTROL_ACTION, 0xA7BD8)    // void (int user, action*)
DefOffset(OFFSET_HALO4_PF_CONTROL_DONE, 0xAC794)      // void (int user)
DefOffset(OFFSET_HALO4_PF_RUMBLE, 0x1460C8)           // four 16 bit motors (rumble*) - a user's
DefOffset(OFFSET_HALO4_PF_RUMBLE_FUNCTION, 0x1E7B64)  // void (function*) - one of its eight goes on
DefOffset(OFFSET_HALO4_PF_PREFERENCES_DEFAULT, 0x1408B0) // void (preferences*)
DefOffset(OFFSET_HALO4_PF_PREFERENCES_ACTION, 0x7634C)   // int (char) - the game's number for an action of MCC's mapping
DefOffset(OFFSET_HALO4_PF_SETTINGS_LOAD, 0x3FAC68)       // void (int user, settings*) - from the user's MCC profile
DefOffset(OFFSET_HALO4_PF_SETTINGS_APPEARANCE, 0x3C9DB0) // void (const settings*, appearance*)
DefOffset(OFFSET_HALO4_PF_TICK_EFFECTS, 0x1E5BB0)     // void () - the end of a tick, after the users' arms
DefOffset(OFFSET_HALO4_PF_FP_TICK_USER, 0x3B56A8)     // void (int user)
DefOffset(OFFSET_HALO4_PF_DIRECTOR_UPDATE, 0x10A448)  // void (float dt)
DefOffset(OFFSET_HALO4_PF_OBSERVER_UPDATE, 0x1260D8)  // void (float dt)
DefOffset(OFFSET_HALO4_PF_FP_FRAME, 0x3B1A74)         // void () - each user's arms, after the cameras
DefOffset(OFFSET_HALO4_PV_FP_DIRTY, 0x4969C18)        // char: it has something to do
DefOffset(OFFSET_HALO4_PF_FRAME_RUMBLE, 0x145C48)     // void (float dt) - the last per-user step of a frame but for the HUD
DefOffset(OFFSET_HALO4_RENDER_VIEW_COUNT_RETURN, 0x122627) // where the renderer's call to SPLITSCREEN_PLAYER_COUNT returns
DefOffset(OFFSET_HALO4_PF_UPDATE_PLAYER_FRAME, 0x374C84) // void (view*, int index, int count, int type, int user, camera*)
DefOffset(OFFSET_HALO4_PF_VIEW_DRAW, 0x1222F4)        // void (camera*, view*, int index)
DefOffset(OFFSET_HALO4_PF_VIEWS_DONE, 0x3828D0)       // void (void*, int, int) - after the renderer's last view (and elsewhere)
DefOffset(OFFSET_HALO4_RENDER_VIEWS_DONE_RETURN, 0x122E66)
DefOffset(OFFSET_HALO4_PV_VIEWS, 0x30AD1C0)           // the users' views, 0xAD0 each
DefOffset(OFFSET_HALO4_PV_VIEW_CAMERA, 0x10DAFE0)     // the camera of the one being drawn
DefOffset(OFFSET_HALO4_PV_VIEW_PLACE, 0x10BA6F0)      // float x, y, width, height: ... and its place on the screen
// a view's own target onto the screen: what the renderer does after each view
DefOffset(OFFSET_HALO4_PV_VIEW_TARGET, 0x4969950)     // int: which size of target it draws to; 0: the screen itself
DefOffset(OFFSET_HALO4_PV_VIEW_TEXTURES, 0x10DB670)   // the target's textures: flags, ... +0x50 entries of 0xA8 bytes, +0x58 int
DefOffset(OFFSET_HALO4_PV_VIEW_TEXTURE, 0x10CAEC0)    // the texture to draw from
DefOffset(OFFSET_HALO4_PV_VIEW_TEXTURE_KEY, 0xE84BF0) // int: ... and what it was, -1: set it again
DefOffset(OFFSET_HALO4_PV_VIEW_TEXTURE_CHANGED, 0x10C362C) // unsigned: a bit for each
DefOffset(OFFSET_HALO4_PF_VIEW_TO_SCREEN_1, 0x34D2C0) // void (int, int, int, int unused, int)
DefOffset(OFFSET_HALO4_PF_VIEW_TO_SCREEN_2, 0x374408) // void (int, int, int, int)
DefOffset(OFFSET_HALO4_PF_VIEW_TO_SCREEN_3, 0x3744BC) // void (int, int)
DefOffset(OFFSET_HALO4_PF_VIEW_TO_SCREEN_4, 0x34D8CC) // void (int)
DefOffset(OFFSET_HALO4_PF_VIEW_TO_SCREEN_5, 0x341DD8) // bool (int shader, int, int, int)
DefOffset(OFFSET_HALO4_PF_VIEW_TO_SCREEN_6, 0x38AFCC) // void (int, int, const float place[4], const float from[4])
DefOffset(OFFSET_HALO4_RENDER_VIEW_COPY_RETURN, 0x122DEF) // where the renderer's own call to it returns
DefOffset(OFFSET_HALO4_PF_UPLOAD_CONSTANT, 0x383CF8)  // void (int which, const float*, int size)
// ... what happens to a player reaches their user
DefOffset(OFFSET_HALO4_PF_NEXT_USER, 0x95DAC)        // bool ({player, user}*) - the next user who has the player
DefOffset(OFFSET_HALO4_NEXT_USER_RETURN_SPAWN_1, 0x87C1D) // where these ask it for the first, and the next
DefOffset(OFFSET_HALO4_NEXT_USER_RETURN_SPAWN_2, 0x87C65)
DefOffset(OFFSET_HALO4_NEXT_USER_RETURN_SPAWN_3, 0x87CFE)
DefOffset(OFFSET_HALO4_NEXT_USER_RETURN_SPAWN_4, 0x87D54)
DefOffset(OFFSET_HALO4_NEXT_USER_RETURN_HUD, 0x85ABD)     // the HUD is reset
DefOffset(OFFSET_HALO4_NEXT_USER_RETURN_CAMERA, 0x10AE24) // the camera turns with a new body
DefOffset(OFFSET_HALO4_NEXT_USER_RETURN_MESSAGE, 0x12D9E0) // text on the HUD
DefOffset(OFFSET_HALO4_NEXT_USER_RETURN_DEATH, 0x1CCF83)
DefOffset(OFFSET_HALO4_NEXT_USER_RETURN_EFFECT_1, 0x104C5A) // an effect's screen flash, shake, rumble
DefOffset(OFFSET_HALO4_NEXT_USER_RETURN_EFFECT_2, 0x104CBB)
DefOffset(OFFSET_HALO4_NEXT_USER_RETURN_SHAKE_1, 0x1E6532)  // the same for damage
DefOffset(OFFSET_HALO4_NEXT_USER_RETURN_SHAKE_2, 0x1E65D5)
DefOffset(OFFSET_HALO4_NEXT_USER_RETURN_RUMBLE_1, 0x1E6090)
DefOffset(OFFSET_HALO4_NEXT_USER_RETURN_RUMBLE_2, 0x1E60D8)
DefOffset(OFFSET_HALO4_PF_UNIT_HURT, 0x5F59B4)       // void (int unit, damage*)
DefOffset(OFFSET_HALO4_PF_UNIT_ZOOM_OFF, 0x5F3A54)   // void (int unit, bool)
DefOffset(OFFSET_HALO4_PF_PLAYER_PLACE, 0x80ADC)     // void (int player, const vector* forward, const vector* up) - turns them there
// ... first person arms
DefOffset(OFFSET_HALO4_PF_FP_EVENT, 0x3B399C)        // void (int unit, int, int event, int hand, bool) - fire, reload, melee...
DefOffset(OFFSET_HALO4_PF_FP_HIDE, 0x3B3890)         // void (int unit, bool)
DefOffset(OFFSET_HALO4_PF_FP_OBJECT_GONE, 0x3B3388)  // void (int object) - a weapon or unit is deleted
DefOffset(OFFSET_HALO4_PF_FP_POSE, 0x134178)         // bool (int user, int weapon, int hand, node**, int* count) - between ticks
DefOffset(OFFSET_HALO4_PF_FP_SWAY, 0x1345B4)         // bool (int user, node*) - what the arms do to the camera
DefOffset(OFFSET_HALO4_PF_FP_DIRECTION, 0x1343E4)    // bool (int user, int which, float out[3]) - likewise the aim
DefOffset(OFFSET_HALO4_PV_INTERPOLATION, 0x10BA800)  // the store with the poses of the last ticks*
DefOffset(OFFSET_HALO4_PF_NODE_BLEND, 0x1331E8)      // void (node* from, node* to, float, node* out)
// ... effects, drawn for the eyes of one user or of nobody in particular (-1)
DefOffset(OFFSET_HALO4_PF_FP_USER_WITH_WEAPON, 0x3B2B2C) // int (int weapon, bool)
DefOffset(OFFSET_HALO4_FP_MARKERS_HOLDER_RETURN, 0x3B2D66) // where the search for a marker on it asks that
DefOffset(OFFSET_HALO4_PF_EFFECTS_FP_WEAPON, 0xFF138) // void (int user, int weapon, bool comes)
DefOffset(OFFSET_HALO4_PF_PARTICLES_SORT, 0x27BDE0)  // void (int user)
DefOffset(OFFSET_HALO4_PF_EFFECTS_DRAW, 0xFD754)     // void (int user, int pass)
DefOffset(OFFSET_HALO4_PF_CAMERA_OF_USER, 0x12662C)  // camera* (int user)
DefOffset(OFFSET_HALO4_PV_SORTING_CAMERA, 0x4969770) // camera*: the one particles are sorted for
// ... shader constants
DefOffset(OFFSET_HALO4_PF_CONSTANTS_WRITE, 0x383AB4) // void (buffer*, int offset, const void*, int size)
DefOffset(OFFSET_HALO4_PF_CONSTANTS_SEND, 0x3840A8) // bool (list*) - those a shader uses, if changed, to the graphics card
DefOffset(OFFSET_HALO4_PV_CONSTANT_BUFFERS, 0x30BA220) // 0x30 bytes each: +8 the contents, +0x18 ID3D11Buffer*
// ... what the renderer remembers of each user
DefOffset(OFFSET_HALO4_PV_HIDDEN_WALLS, 0x1102910)   // which wall pieces were hidden from whom (blam/extra/Views.inl)
DefOffset(OFFSET_HALO4_PV_HIDDEN_LIGHTS, 0x10F1C50)  // ... and which lights
DefOffset(OFFSET_HALO4_PV_VIEW_NEEDS, 0x4969BB4)     // what the last view drew needs, at +4 its user, at +0xC int[4] each user's
DefOffset(OFFSET_HALO4_PF_QUERY_NEW, 0x3A3C34)       // void ({_, query*}*) - a new occlusion query, letting go of the old
DefOffset(OFFSET_HALO4_PF_EXPOSURE_ADAPT, 0x359768)  // void (settings*, exposure*, flags, 4 floats) - reads the oldest
DefOffset(OFFSET_HALO4_PF_EXPOSURE_KEEP, 0x380FD0)   // int (int from, exposure*, int, int, bool) - measures the view, to be read later
DefOffset(OFFSET_HALO4_PF_EXPOSURE_COPY, 0x388DFC)   // void (surface*) - ... with a copy the CPU can read, kept with the texture
DefOffset(OFFSET_HALO4_PV_EXPOSURE_COPY_ID, 0xD5F8B8) // GUID: ... under this
DefOffset(OFFSET_HALO4_PF_SURFACE, 0x34D498)         // surface* (surface* out, int which)
DefOffset(OFFSET_HALO4_PV_POINTERS, 0x496A180)       // void*[16]: a number of four bytes is a pointer: [its first 4 bits] + 4 times it
DefOffset(OFFSET_HALO4_PV_D3D_DEVICE, 0x49698A8)     // ID3D11Device*
// ... HUDs
DefOffset(OFFSET_HALO4_PV_HUDS, 0x30FA400)           // {int time, [6] of 0x1038}*
DefOffset(OFFSET_HALO4_PF_UI_NEW, 0x3AB830)          // void () - makes them, and the rest of the UI
DefOffset(OFFSET_HALO4_PF_UI_DELETE, 0x3AC1B4)       // void ()
DefOffset(OFFSET_HALO4_PF_HUD_USER_NEW, 0x3BBEDC)    // void* (one of the six)
DefOffset(OFFSET_HALO4_PF_HUD_USER_DELETE, 0x3BBFA4) // void (one of the six)
DefOffset(OFFSET_HALO4_PF_HUD_STEP, 0xCBC2C)         // void (float dt) - which screens each user has
DefOffset(OFFSET_HALO4_PF_HUD_STEP_REST, 0xCAFEC)    // void (float dt) - its end, once for all
DefOffset(OFFSET_HALO4_PF_HUD_SCREENS, 0x3BC678)     // int (huds, int user, unsigned* kinds, bool first) - what's in them; how many are left
DefOffset(OFFSET_HALO4_PF_HUDS, 0x3ACCF8)            // void () - what to draw of each (0x3BD4F0)
DefOffset(OFFSET_HALO4_PF_HUD_DRAW, 0x3BAED4)        // void (ui*, int target, int user, int layer, void** result, bool)
DefOffset(OFFSET_HALO4_PF_UI_LIST_REMOVE, 0x3EF2E4)  // bool (list*, screen*)
DefOffset(OFFSET_HALO4_PF_UI_COMMANDS_CLEAR, 0x3EED50) // void (commands*)
DefOffset(OFFSET_HALO4_PV_HUD_FADES, 0x1117170)      // int[4], float[4]
DefOffset(OFFSET_HALO4_PF_IN_GAME, 0x9BC08)          // bool ()
DefOffset(OFFSET_HALO4_PF_POOL_NEW, 0x6FE348)        // void* (const char* name, size_t, 0, allocator*)
DefOffset(OFFSET_HALO4_UI_POOL_NEW_RETURN, 0x3A76D4) // ... for the UI
DefOffset(OFFSET_HALO4_PF_HUD_KEEP, 0x3EA7AC)        // void (keeper*) - in a match, makes the HUD of each user without
// ... sound
DefOffset(OFFSET_HALO4_PF_LISTENERS_UPDATE, 0x59B00) // void (bool) - puts Wwise's listeners at the users' cameras
DefOffset(OFFSET_HALO4_PF_LISTENER_SET, 0x9B8250)    // int (const float[9] forward, up, position; int which) - AK::SoundEngine::SetListenerPosition
DefOffset(OFFSET_HALO4_PV_LISTENERS, 0x4968798)      // unsigned: a bit for each that's there, for this frame's sounds
// void (int object) - an object is deleted: what players aim at, their cameras, their rumble
DefOffset(OFFSET_HALO4_PF_PLAYERS_OBJECT_GONE, 0x915D0)
DefOffset(OFFSET_HALO4_PF_DIRECTOR_OBJECT_GONE, 0x10B488)
DefOffset(OFFSET_HALO4_PF_RUMBLE_OBJECT_GONE, 0x1E5CD0)
