/**
 * gd_unlock_internal.hpp — what the unlock code reads of the rest of the game
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "../network/pong_live_manager.hpp"
#include "../pong_controls.hpp"
#include "rage/game_loop_types.h"

extern ControllerRecords* g_pInputDataMgr;      // @ 0x8271A31C
extern gameLoop* g_pShell;                      // @ 0x825EAB30

extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

const int kControllerCount = 4;
