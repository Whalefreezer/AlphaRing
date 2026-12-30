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
