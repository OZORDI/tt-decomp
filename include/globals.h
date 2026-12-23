/**
 * globals.h — variables that many parts of the game use
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "graphics/draw_frames.h"

#ifdef __cplusplus
extern "C" {
#endif

extern const float g_identityMatrix[16];    /* @ 0x825CB800  four rows of four */
extern void* g_phShadowAtlasSlot;           /* @ 0x82606350  another name of g_pGrmOverrideShader */

#ifdef __cplusplus
}
#endif
