/**
 * rage_globals.cpp — RAGE Engine Global Variables
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * This file defines global variables used throughout the RAGE engine.
 * These are referenced from multiple subsystems and must have external linkage.
 */

#include <cstdint>

namespace rage {

// ============================================================================
// rage::cm* operator globals (see rage_cm_types.hpp)
// ============================================================================

float g_cm_timeScale = 1.0f;                  // @ 0x825C4958  multiplies g_cm_frameTime in the stateful operators
float g_cm_unwarpedFrameTime = 1.0f / 60.0f;  // @ 0x825CAF0C  frame time of the timers that ignore the scale

bool g_cm_localRestart = false;  // @ 0x82606563  value of the cmLocalRestart operator

// ============================================================================
// Graphics/Texture System Globals
// ============================================================================

/**
 * g_pTextureFactory
 * 
 * Pointer to the global texture factory instance.
 * Used by grcTextureReferenceBase for texture management.
 */
extern "C" { void* g_pTextureFactory = nullptr; }

/**
 * g_bTextureEndianDirty
 * 
 * Flag indicating whether texture endianness needs to be corrected.
 * Xbox 360 is big-endian, modern platforms are little-endian.
 * Used by grcTextureReferenceBase::Serialize.
 */
bool g_bTextureEndianDirty = true;  // Always true on little-endian platforms

} // namespace rage
