/**
 * globals_shared.c - Globals that several areas share
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Initial values are those of the executable's image. Where the sources know
 * one object by several names, TT_SAME_OBJECT gives every name the same
 * storage, so a write through one name is seen through the others.
 */

#include <stddef.h>
#include <stdint.h>

#include "platform/symbol_alias.h"

#define TT_ALIGN16 __attribute__((aligned(16)))

// ============================================================================
// Player, ball and swing queue.
// ============================================================================

TT_ALIGN16 uint8_t g_ballHitData[2 * (0x190 + 4 * sizeof(void*))] = {0};  // @ 0x8261A3D0  hit record per player
TT_SAME_OBJECT(g_playerShots, g_ballHitData);

// ============================================================================
// Match, network and front end.
// ============================================================================

uint8_t g_bServeMeterLeft = 0;  // @ 0x8261A4D7

// ============================================================================
// Drills.
// ============================================================================


// ============================================================================
// Animation and characters.
// ============================================================================



// ============================================================================
// Physics.
// ============================================================================


// ============================================================================
// Graphics.
// ============================================================================

// Sampler, state and value.

// ============================================================================
// C++ type descriptors (guest vtable, zero, mangled name). Only their addresses are used.
// ============================================================================


// ============================================================================
// The clock of the game, a rage::sysTimeManager (rage/time_manager.hpp). The parts also have names of their own.
// ============================================================================

// ============================================================================
// Queue of messages to the user interface @ 0x825F3864.
// ============================================================================


// ============================================================================
// Match, serve meter and graphics.
// ============================================================================


// ============================================================================
// Heaps of a thread, while code replaces them for a short time.
// ============================================================================


// ============================================================================
// Position of the mouse, which the console does not have.
// ============================================================================

// phContactGroups* of the simulator that is current; null without one.


// Slot in thread-local storage of the resource being loaded; 0 = not allocated yet.

// Object that loads and owns the curves of the ribbon bounds. Nothing in this game sets it.

// ============================================================================
// Models.
// ============================================================================


// ============================================================================
// Events.
// ============================================================================

// Parameters that the event players of a rage::fragTypeChild copy: an array of rage::atAny (items, count, capacity),
// a word that is not known and an array of names. Filled when the game starts.

// Events of breakable objects that go on all the time (src/physics/frag_cache_setup.cpp)
