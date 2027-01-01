#pragma once

#include "Offset.h"
DefOffset(OFFSET_MCC_PF_MODULELOAD, 0x1E423C) /*0x442394*/
DefOffset(OFFSET_MCC_PF_MODULEUNLOAD, 0x1E45A0) /*0x4426F8*/
DefOffset(OFFSET_MCC_PF_DELTA_TIME, 0x5A16AC) /*0x59ECEC*/
DefOffset(OFFSET_MCC_PF_GET_PROFILE, 0x38CF54) /*0x2D3094*/
DefOffset(OFFSET_MCC_PV_WINDOWFOCUSED, 0x3CAF8D8) /*0x3CAB860*/
DefOffset(OFFSET_MCC_PF_GET_INDEX_BY_XUID, 0x38A09C) /*0x2D01DC*/ // (void*, xuid) - a player's index (mcc/splitscreen)
DefOffset(OFFSET_MCC_PV_GAME_ENGINE, 0x4000BA0) /*0x3FFCAA8*/ // CGameEngine*
DefOffset(OFFSET_MCC_PV_GAME_MANAGER, 0x3F7B190) /*0x3F76E50*/ // CGameManager, the host's static instance
DefOffset(OFFSET_MCC_PV_DEVICE_MANAGER, 0x4001B78) /*0x3FFFFF8*/ // CDeviceManager*
DefOffset(OFFSET_MCC_PV_IS_IN_GAME, 0x4000B9F) /*0x3FFCAA7*/ // bool
DefOffset(OFFSET_MCC_PV_GAME_GLOBAL, 0x4000BC8) /*0x3FFCAC0*/ // CGameGlobal*
DefOffset(OFFSET_MCC_PF_LAUNCH, 0x1EF2B8) // (CGameGlobal*, block of 0x2BF58) - starts a game (mcc/games/Launch.cpp)
DefOffset(OFFSET_MCC_PF_LAUNCH_EMPTY, 0x1E6330) // (block)
DefOffset(OFFSET_MCC_PF_LAUNCH_FILL, 0x46BCC4) // (block, char) - fills in the session's players
DefOffset(OFFSET_MCC_PF_GAMES_LOADING, 0x1E4C90) // bool (games) - MCC still has games to load or unload
DefOffset(OFFSET_MCC_PV_GAMES, 0x4000BC0) // games*, MCC's list of the games' DLLs
DefOffset(OFFSET_MCC_PF_TICK, 0x1F95F8) // called all the time on MCC's own thread, at the menus too
DefOffset(OFFSET_MCC_PF_STARTUP_MOVIES, 0x17F3574) // (movie player) - reads the startup videos' list and sets them up (mcc/Startup.cpp)
DefOffset(OFFSET_MCC_PV_MENU_STATES, 0x4001648) // states*, the menus' state machine
DefOffset(OFFSET_MCC_PF_MENU_STATE_IS, 0x3CF668) // bool (states, int) - is this the one they're in?
DefOffset(OFFSET_MCC_PV_SIGN_IN, 0x4001578) // who is signed in, and signing in
DefOffset(OFFSET_MCC_PF_BOOT_MOVIES_DONE, 0x1FDFBC) // () - the logo videos are over; does nothing in another state

DefOffset(OFFSET_MCC_WS_PF_MODULELOAD, 0x1DFD5C) /*0x42F168*/
DefOffset(OFFSET_MCC_WS_PF_MODULEUNLOAD, 0x1E00C0) /*0x42F4CC*/
DefOffset(OFFSET_MCC_WS_PF_DELTA_TIME, 0x585CBC) /*0x5829AC*/
DefOffset(OFFSET_MCC_WS_PF_GET_PROFILE, 0x376F58) /*0x1E04E4*/
DefOffset(OFFSET_MCC_WS_PF_GET_INDEX_BY_XUID, 0x374164) /*0x2BD620*/
DefOffset(OFFSET_MCC_WS_PV_GAME_ENGINE, 0x3E4F9F8) /*0x3E4B048*/
DefOffset(OFFSET_MCC_WS_PV_GAME_MANAGER, 0x3DCA200) /*0x3DC54D0*/
DefOffset(OFFSET_MCC_WS_PV_DEVICE_MANAGER, 0x3E509C0) /*0x3E4E590*/
DefOffset(OFFSET_MCC_WS_PV_IS_IN_GAME, 0x3E4F9F7) /*0x3E4B047*/
DefOffset(OFFSET_MCC_WS_PV_GAME_GLOBAL, 0x3E4FA18) /*0x3E4B060*/
