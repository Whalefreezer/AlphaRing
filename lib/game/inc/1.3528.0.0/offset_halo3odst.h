#pragma once

#include "Offset.h"

DefOffset(OFFSET_HALO3ODST_PF_ENGINE, 0xC0520)//0xC0424
DefOffset(OFFSET_HALO3ODST_PF_WORLD, 0x109F78)//0x109E70
DefOffset(OFFSET_HALO3ODST_PF_RENDER, 0x1B4708)//0x1B4608

DefOffset(OFFSET_HALO3ODST_PF_COOP_JOIN, 0x1258C)

DefOffset(OFFSET_HALO3ODST_PF_ADD_LOCAL_PLAYER, 0xFBFE4)//0xFBEE4

#define OFFSET_HALO3ODST_DAT_SKINNING_POOL 0x46AC274
#define OFFSET_HALO3ODST_PF_SKINNING_POOL_ALLOCATE 0x2CCFBC

#define OFFSET_HALO3ODST_V_ENTRY_PLAYERS 0x2
#define OFFSET_HALO3ODST_V_ENTRY_PLAYERS_ACTION 0xB

// spawning (mcc/spawn; the Halo 3 functions and globals of the same names, matched by signature and call order)
DefOffset(OFFSET_HALO3ODST_PV_TAGS_HEADER, 0x20F3068)
DefOffset(OFFSET_HALO3ODST_PV_TAG_BASE, 0x2022AA8)
DefOffset(OFFSET_HALO3ODST_PV_TAG_NAMES, 0xA9EFC8)
DefOffset(OFFSET_HALO3ODST_PV_SCENARIO, 0xA9C9B8)
DefOffset(OFFSET_HALO3ODST_PF_OBJECT_PLACEMENT_DATA_NEW, 0x37C954)
DefOffset(OFFSET_HALO3ODST_PF_OBJECT_NEW, 0x37CF34)
DefOffset(OFFSET_HALO3ODST_PF_OBJECT_POST_CREATE, 0x20B80)
DefOffset(OFFSET_HALO3ODST_PF_AI_PLACE, 0x5BE6A0) // (int ai_index, bool); ai index type 4 = a squad's single location
DefOffset(OFFSET_HALO3ODST_PF_TAG_LOADED, 0x14D4C8) // bool (int tag): in the loaded zone set (object_new refuses others)
DefOffset(OFFSET_HALO3ODST_PF_PLAYER_OF_INPUT_USER, 0x108EA8) // as Halo 3's (player mapping globals: slot +0x108, set at 0x108D44)

// c_splitscreen_config::m_config_table; the black-bar patches rewrite entries 8, 9 and 12 (0x8F1FB0, 0x8F1FC4, 0x8F2000)
DefOffset(OFFSET_HALO3ODST_PV_SPLITSCREEN_TABLE, 0x8F1F10)//0x8F1F20

// Left/Right split screen and each view's title-safe box (mcc/splitscreen/LeftRight); see offset_halo3.h for the signatures
DefOffset(OFFSET_HALO3ODST_PV_SCREEN_SIZE, 0x8F0278)
DefOffset(OFFSET_HALO3ODST_PF_SPLITSCREEN_PLAYER_COUNT, 0x313AF0)
DefOffset(OFFSET_HALO3ODST_PF_DRAW_SPLITSCREEN_BARS, 0x303C54)
DefOffset(OFFSET_HALO3ODST_PF_FILL_RECT, 0x1BA498)
DefOffset(OFFSET_HALO3ODST_PF_RT_CREATE, 0x2A2C64) // (target*, int sizes[], descriptor*, int variant, int)
DefOffset(OFFSET_HALO3ODST_PF_RT_POOL_RELEASE, 0x2A3400)
DefOffset(OFFSET_HALO3ODST_PF_RT_POOL_INIT, 0x2A30F0)
DefOffset(OFFSET_HALO3ODST_PF_HUD_RESOLUTION, 0x32DD0C)
DefOffset(OFFSET_HALO3ODST_PF_HUD_LAYOUT, 0x3284B4) // record* - +0x94 int canvas width, height; 0x110 bytes
DefOffset(OFFSET_HALO3ODST_PF_VIEW_SETUP, 0x2ABAC8) // void (view*, int slot, int players, int, int, void*) - as Halo 3's
DefOffset(OFFSET_HALO3ODST_PF_TITLE_SAFE, 0x29F634) // void (short rect[4]) - the screen's title-safe box, 5% in from each edge
DefOffset(OFFSET_HALO3ODST_VIEW_SETUP_TITLE_SAFE_RETURN, 0x2ABB14) // where the view setup's call to it returns

// Per-player HUD (mcc/hud); see offset_halo3.h
DefOffset(OFFSET_HALO3ODST_PV_HUD_DRAWING_PLAYER, 0xB1AA04)
DefOffset(OFFSET_HALO3ODST_PV_HUD_CANVAS, 0xB1A9D8)

// Players 5 to 9 in Firefight (halo3odst/extra); as Halo 3's of the same names
DefOffset(OFFSET_HALO3ODST_PV_TLS_INDEX, 0xA8FB1C)
DefOffset(OFFSET_HALO3ODST_PF_PLAYERS_UPDATE, 0xFEA10) // void (update*) - hands each player their action for the tick
DefOffset(OFFSET_HALO3ODST_PF_PLAYER_NEW, 0xFBFE4) // int (int index, options*, bool)
DefOffset(OFFSET_HALO3ODST_PF_PLAYER_BODY, 0xFE0BC) // void (int player) - a new body, when it's time for one
DefOffset(OFFSET_HALO3ODST_PF_SCORE_RECORD, 0x15BE40) // record* (records*, int player, bool make, int* index, bool* made) - 0x340 bytes
DefOffset(OFFSET_HALO3ODST_PF_SCORE_POINTS, 0x15C000) // the same for another list, of 0x110 bytes each, without the first argument
DefOffset(OFFSET_HALO3ODST_PF_SCORE_TOTAL, 0x15A508) // void (bool) - adds up the team's score, once, at the end
DefOffset(OFFSET_HALO3ODST_PF_PLAYER_BACK, 0xFC57C) // void (int player, options*, bool) - one who left
DefOffset(OFFSET_HALO3ODST_PF_PLAYER_LEFT, 0x107470) // void (int player)
DefOffset(OFFSET_HALO3ODST_PF_PLAYER_SET_CONFIGURATION, 0xFC278)
DefOffset(OFFSET_HALO3ODST_PF_PLAYER_PLACE, 0xFDC54) // void (int player, const float* forward) - they face this way: spawn points, teleporters
DefOffset(OFFSET_HALO3ODST_PF_PLAYERS_OBJECT_GONE, 0x1071FC)
DefOffset(OFFSET_HALO3ODST_PF_DIRECTOR_OBJECT_GONE, 0x1524EC)
DefOffset(OFFSET_HALO3ODST_PF_TICK_EFFECTS, 0x1E34FC) // void () - in a tick, right after the first person weapons
DefOffset(OFFSET_HALO3ODST_PF_CONTROL_UPDATE, 0xC1ABC) // void (float, float dt, float game_dt) - the users' input to actions
DefOffset(OFFSET_HALO3ODST_PF_CONTROL_USER, 0x112184) // void (int player, int user, int user, float dt, float game_dt)
DefOffset(OFFSET_HALO3ODST_PF_CONTROL_ACTION, 0x112DB8) // void (int user, action*) - the action a user's control amounts to
DefOffset(OFFSET_HALO3ODST_PF_CONTROL_DONE, 0x115750) // void (int user)
DefOffset(OFFSET_HALO3ODST_PF_CONTROL_SET_UNIT, 0x1133A8) // void (int user, int unit) - a user gets another body, or none
DefOffset(OFFSET_HALO3ODST_PF_OUTPUT_SET_UNIT, 0x1134D8) // void (int user, int unit)
DefOffset(OFFSET_HALO3ODST_PF_INPUT_READ, 0x1B85CC) // bool (int user, raw input*, bool)
DefOffset(OFFSET_HALO3ODST_PV_PREFERENCES, 0x22799F0)
DefOffset(OFFSET_HALO3ODST_PF_PREFERENCES_DEFAULT, 0x1B9328) // void (preferences*)
DefOffset(OFFSET_HALO3ODST_PF_PREFERENCES_ACTION, 0xF08A4) // int (char) - the game's number for an action of MCC's mapping
DefOffset(OFFSET_HALO3ODST_PF_SETTINGS_LOAD, 0x365D24) // void (int user, settings*) - from the user's MCC profile
DefOffset(OFFSET_HALO3ODST_PF_SETTINGS_APPEARANCE, 0x304778) // void (const settings*, c_player_appearance*)
DefOffset(OFFSET_HALO3ODST_PF_DIRECTOR, 0x151B08) // void (float dt)
DefOffset(OFFSET_HALO3ODST_PF_OBSERVER, 0x1AD1AC) // void (float dt) - the cameras
DefOffset(OFFSET_HALO3ODST_PF_HUD_USER, 0x2FA308) // void (void* user's HUD, int user, float dt)
DefOffset(OFFSET_HALO3ODST_PF_FP_FRAME, 0x2E91D4) // void () - first person: the last per-user step of a frame
DefOffset(OFFSET_HALO3ODST_PV_FP_DIRTY, 0x46E5EC0) // char: it has something to do
DefOffset(OFFSET_HALO3ODST_PF_FP_FRAME_USER, 0x2EB1F8) // void (int user)
DefOffset(OFFSET_HALO3ODST_PF_FP_TICK_USER, 0x2EB2B4) // void (int user)
DefOffset(OFFSET_HALO3ODST_PF_FP_SET_UNIT, 0x2ED054) // bool (int user, int unit, bool)
DefOffset(OFFSET_HALO3ODST_PF_FP_EVENT, 0x2EA3FC) // void (int unit, int, int event, int hand) - fire, reload, melee...
DefOffset(OFFSET_HALO3ODST_PF_FP_HIDE, 0x2EA30C) // void (int unit, bool)
DefOffset(OFFSET_HALO3ODST_PF_FP_OBJECT_GONE, 0x2E9FCC) // void (int object) - a weapon or unit is deleted
DefOffset(OFFSET_HALO3ODST_PF_FP_POSE, 0x1B3CB8) // bool (int user, int weapon, int hand, node**, int* count) - between ticks
DefOffset(OFFSET_HALO3ODST_PF_FP_SWAY, 0x1B3F20) // bool (int user, node*) - what the arms do to the camera
DefOffset(OFFSET_HALO3ODST_PV_INTERPOLATION, 0xAB66C0) // the store with the poses of the last ticks*
DefOffset(OFFSET_HALO3ODST_PV_INTERPOLATE, 0x8E6B91) // char: movement is smoothed between ticks
DefOffset(OFFSET_HALO3ODST_PF_NODE_BLEND, 0x1B2AC8) // void (node* from, node* to, float, node* out)
DefOffset(OFFSET_HALO3ODST_PF_NEXT_USER, 0x1093EC) // bool ({player, user}*) - the next user who has the player
DefOffset(OFFSET_HALO3ODST_NEXT_USER_RETURN_EFFECT, 0x1E3CA6) // screen effects, shake, rumble
DefOffset(OFFSET_HALO3ODST_NEXT_USER_RETURN_ZOOM, 0x39715F) // a unit made to stop zooming
DefOffset(OFFSET_HALO3ODST_NEXT_USER_RETURN_DAMAGE, 0x398CCD) // damage
DefOffset(OFFSET_HALO3ODST_NEXT_USER_RETURN_PULL, 0x3ADA4E) // aim pulled by a melee lunge or recoil
DefOffset(OFFSET_HALO3ODST_NEXT_USER_RETURN_HUD, 0x3F87C5) // a message on the HUD
DefOffset(OFFSET_HALO3ODST_NEXT_USER_RETURN_MUZZLE, 0x2E9E4E) // tracers starting at the muzzle seen in first person
DefOffset(OFFSET_HALO3ODST_NEXT_USER_RETURN_HUD_OFF, 0x3EE98E) // their HUD goes ...
DefOffset(OFFSET_HALO3ODST_NEXT_USER_RETURN_HUD_ON, 0x3EEB7C) // ... and comes back
DefOffset(OFFSET_HALO3ODST_PF_RUMBLE, 0x1BE2B0) // uint64 (user's rumble*) - as XINPUT_VIBRATION, and the triggers
DefOffset(OFFSET_HALO3ODST_PV_VIEWS, 0x2D73590) // the four view objects, 0x2810 bytes each
DefOffset(OFFSET_HALO3ODST_PF_VIEW_COUNT, 0x1B4578) // int* (int* out)
DefOffset(OFFSET_HALO3ODST_RENDER_VIEW_COUNT_RETURN, 0x1B4813) // where the renderer's call to it returns
DefOffset(OFFSET_HALO3ODST_PF_VIEW_PREPARE, 0x1B4694) // void (view*, int index)
DefOffset(OFFSET_HALO3ODST_PF_VIEW_DRAW, 0x2AFB10) // void (view*)
DefOffset(OFFSET_HALO3ODST_PV_D3D_DEVICE, 0x46E5BA8) // ID3D11Device*
DefOffset(OFFSET_HALO3ODST_PV_HIDDEN_LIGHTS, 0xB0F820) // which lights were hidden from whom (halo3/extra/Views.cpp)
DefOffset(OFFSET_HALO3ODST_PV_VIEW_NEEDS, 0x46E5E18) // what the last view drew needs, at +8 whose it was, and at +0x10 int[4] each user's
DefOffset(OFFSET_HALO3ODST_PF_EXPOSURE_ADAPT, 0x2B1E90) // void (settings*, exposure*, flags, 4 floats) - reads the oldest
DefOffset(OFFSET_HALO3ODST_PF_EXPOSURE_KEEP, 0x2B2228) // void (exposure*, int surface) - copies the surface to be read later
DefOffset(OFFSET_HALO3ODST_PF_TEXTURE_READABLE, 0x2CCED8) // ID3D11Resource* (texture*) - its copy the CPU can read
DefOffset(OFFSET_HALO3ODST_PF_CONSTANTS_WRITE, 0x2D8BF4) // void (buffer*, int offset, const void*, int size) - shader constants
DefOffset(OFFSET_HALO3ODST_PF_CONSTANTS_SEND, 0x2D91D0) // bool (list*) - those a shader uses, if changed, to the graphics card
DefOffset(OFFSET_HALO3ODST_PV_CONSTANT_BUFFERS, 0x2D7E540) // 0x30 bytes each: +8 the contents, +0x18 ID3D11Buffer*
DefOffset(OFFSET_HALO3ODST_PF_FP_USER_WITH_WEAPON, 0x2E9880) // int (int weapon)
DefOffset(OFFSET_HALO3ODST_PF_FP_MARKERS, 0x2E9928) // short (int weapon, int marker, void* out, short most)
DefOffset(OFFSET_HALO3ODST_PF_EFFECTS_FP_WEAPON, 0x1681E0) // void (int user, int weapon, bool comes)
DefOffset(OFFSET_HALO3ODST_PF_PARTICLES_SORT, 0x248FE4) // void (int user)
DefOffset(OFFSET_HALO3ODST_PF_PARTICLES_DRAW, 0x24A428) // void (int user, int pass)
DefOffset(OFFSET_HALO3ODST_PF_BEAMS_DRAW, 0x24CE60) // void (int user, int pass)
DefOffset(OFFSET_HALO3ODST_PF_TRAILS_DRAW, 0x24E1E0) // void (int user, int pass)
DefOffset(OFFSET_HALO3ODST_PF_CAMERA_OF_USER, 0x1AD6D4) // camera* (int user)
DefOffset(OFFSET_HALO3ODST_PV_SORTING_CAMERA, 0x46E5A50) // camera*: the one particles are sorted for
DefOffset(OFFSET_HALO3ODST_PV_SOUND_STATE, 0xA9F0B8) // the sound state*, with an ear for each user
DefOffset(OFFSET_HALO3ODST_PF_SOUND_NEAREST, 0xB8F40) // int (source*, float nearest, float farthest, float* distance) - an ear, or -1
DefOffset(OFFSET_HALO3ODST_PF_SOUND_DISTANCE, 0xB916C) // float (int ear, source*) - squared
DefOffset(OFFSET_HALO3ODST_PF_SOUND_PLACE, 0x1159A8) // void () - takes the list of sounds and where each is
DefOffset(OFFSET_HALO3ODST_PV_SOUND_PLACES, 0x2191F40) // ... that list
DefOffset(OFFSET_HALO3ODST_PF_SOUND_BSP, 0xA8700) // void* (int)
DefOffset(OFFSET_HALO3ODST_PF_SOUND_MUFFLED, 0x26027C) // float (void* bsp, uint8 from, uint8 to)
DefOffset(OFFSET_HALO3ODST_PV_SOUND_MUFFLED_MAX, 0x889880) // float
DefOffset(OFFSET_HALO3ODST_PF_AXES, 0x13FB94) // void (matrix*, const vector* forward, const vector* up)
DefOffset(OFFSET_HALO3ODST_PF_TO_LOCAL, 0x140F44) // void (const matrix*, const vector*, vector* out)
