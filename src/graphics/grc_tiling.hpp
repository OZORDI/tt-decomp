/**
 * grc_tiling.hpp — Drawing with multisampling: the picture is drawn in horizontal strips
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "graphics/grc_texture.hpp"

// Surfaces for the strips, kept for the next time. grcDevice_shutdown releases them.
extern grcRenderTarget* g_pTiledColorSurfaces[2];    // @ 0x826063E8
extern grcRenderTarget* g_pTiledDepthSurfaces[2];    // @ 0x826063F0

/**
 * Everything until grcDevice_EndTiledRendering is drawn once per strip, because a multisampled picture
 * does not fit into the fast memory. Null targets stand for the back buffer. The strips share
 * `overlap` lines. multiSample: 1, 2 or 4. pClearFlags also say what the surface starts with; null = black.
 * @ 0x82150500
 */
void grcDevice_BeginTiledRendering(grcRenderTarget* pColor, grcRenderTarget* pDepth, const grcResolveFlags* pClearFlags,
                                   int multiSample, int unused, int overlap);
/** Copies the strips to the targets. Without a colour target the picture is then drawn on the back buffer. @ 0x82150A38 */
void grcDevice_EndTiledRendering();
/** Copies what is drawn so far; null = not wanted. Also works outside of tiled rendering. @ 0x82150E28 */
void grcDevice_CopySurfaces(grcRenderTarget* pColor, grcRenderTarget* pDepth);
