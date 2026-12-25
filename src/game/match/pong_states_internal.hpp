/**
 * pong_states_internal.hpp — declarations shared by the credits, legals and
 * dialog screens
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "pong_context.hpp"
#include "pong_states.hpp"
#include "rage/debug_log.h"
#include "rage/game_loop_types.h"
#include "../screen_capture.hpp"
#include "../screen_transition.hpp"

extern gameLoop* g_pShell;                  // @ 0x825EAB30

extern void fsmMachine_SetNextState(void* machine, int stateIndex); // @ 0x82222800 (was hsmContext_SetNextState)
extern void SendContextMessage(int message, int targets, int argumentCount, int arguments); // @ 0x8225E6E0

const int kMessageTargetsUi = 0x40;
