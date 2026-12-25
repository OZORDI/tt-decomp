/**
 * soft_shadows.hpp — what the shaders with soft shadows get from host_shadows.cpp
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The renderer puts it behind its own constants for each drawing call. The same structures are
 * in tools/assets/liberty_shadows.metal; a change needs a new version of the shader library.
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <simd/simd.h>

namespace metal {

struct SoftShadowLamp {
    float m_depthScale, m_depthOffset;    // distance = m_depthOffset / (m_depthScale - depth); 0: no such lamp
    float m_mapWidth, m_mapHeight;        // parts of the map for a metre at the distance of 1 metre
};

/** The table or the floor. Places on it are x and z. */
struct SoftShadowPlane {
    simd_float3x3 m_toScreen;       // from (x, z, 1) to x, y and w
    simd_float3x3 m_toPlane;
    simd_float4   m_lampHeights;    // of three lamps above the plane
};

enum SoftShadowPlaneMode : uint32_t { kPlaneUnchanged, kPlaneCasters, kPlaneBlur };

struct SoftShadows {
    SoftShadowLamp  m_lamps[2];
    float           m_lampRadius;       // metres; 0: the game's own shadows
    float           m_largestRadius;    // of the penumbra, metres
    uint32_t        m_planeMode;
    uint32_t        m_planeLamp;
    SoftShadowPlane m_plane;
    float           m_targetSize[2];    // pixels, from the renderer
    uint32_t        m_hasPlanes;        // only for the renderer: such shadows are being drawn
};
static_assert(offsetof(SoftShadows, m_plane) == 48 && sizeof(SoftShadowPlane) == 112, "the layout in the shaders");

const SoftShadows& GetSoftShadows();

}  // namespace metal
