/**
 * gd_unlock_internal.hpp — what the unlock code reads of the rest of the game
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "../network/pong_live_manager.hpp"
#include "../pong_controls.hpp"
#include "rage/game_loop_types.h"

extern gameLoop* g_pShell;                      // @ 0x825EAB30

extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

const int kControllerCount = 4;
