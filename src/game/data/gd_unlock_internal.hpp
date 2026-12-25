/**
 * gd_unlock_internal.hpp — what the unlock code reads of the rest of the game
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "../network/pong_live_manager.hpp"
#include "../pong_controls.hpp"
#include "rage/debug_log.h"
#include "rage/game_loop_types.h"

extern gameLoop* g_pShell;                      // @ 0x825EAB30

const int kControllerCount = 4;
