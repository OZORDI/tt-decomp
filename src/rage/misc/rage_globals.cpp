/**
 * rage_globals.cpp — RAGE Engine Global Variables
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * This file defines global variables used throughout the RAGE engine.
 * These are referenced from multiple subsystems and must have external linkage.
 */

#include "rage_cm_types.hpp"

#include <cstdint>

namespace rage {

// ============================================================================
// rage::cm* operator globals (see rage_cm_types.hpp)
// ============================================================================

float g_cm_timeScale = 1.0f;                  // @ 0x825C4958  multiplies g_cm_frameTime in the stateful operators

bool g_cm_localRestart = false;  // @ 0x82606563  value of the cmLocalRestart operator

// ============================================================================
// Graphics/Texture System Globals
// ============================================================================

/**
 * g_pNoneTexture @ 0x825EBA20
 *
 * The texture "none", used where a texture is missing.
 */
extern "C" { void* g_pNoneTexture = nullptr; }

/**
 * g_bTextureEndianDirty @ 0x82606562
 *
 * Resource files are written for the other byte order.
 */
bool g_bTextureEndianDirty = false;

} // namespace rage

const rage::cmMatrix34 g_identityMatrix = {
    {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}}};
