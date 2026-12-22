/**
 * pong_states_internal.hpp — declarations shared by the credits, legals and
 * dialog screens
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "pong_context.hpp"
#include "pong_states.hpp"
#include "rage/game_loop_types.h"

extern gameLoop* g_pShell;                  // @ 0x825EAB30
extern void* g_ui_context;                  // @ 0x8271A81C  decides which screen is drawn and fades it
extern void* g_pScreenCaptureMgr;           // @ 0x8271A344  rage::atSingleton<pongScreenCaptureMgr>

extern void rage_debugLog(const void* fmt, ...);                    // @ 0x8240E6D0, no-op in the shipped game
extern void fsmMachine_SetNextState(void* machine, int stateIndex); // @ 0x82222800 (was hsmContext_SetNextState)
extern void SendContextMessage(int message, int targets, int argumentCount, int arguments); // @ 0x8225E6E0
extern void DismissPageGroup(void* uiContext);                      // @ 0x82306000

enum ScreenMessage {
    MESSAGE_DIALOG_ENTERED = 0x803,
    MESSAGE_DIALOG_LEFT = 0x804,
    MESSAGE_CREDITS_ENTERED = 0x805,
    MESSAGE_CREDITS_LEFT = 0x806,
};
const int kMessageTargetsUi = 0x40;
