/**
 * host_shader_types.h — constants that the renderer's own shaders and the renderer share
 * Rockstar Presents Table Tennis
 */
#pragma once

#include <simd/simd.h>

/** For the copies from a render target. A pixel of the source is (pixel of the destination + 0.5) * scale + offset. */
struct HostCopy {
    simd_float2 m_scale;
    simd_float2 m_offset;
    int         m_channels[4];    // for each channel of the destination the part of the colour, or -1
};

/** For the picture in the window. */
struct HostShow {
    simd_float2 m_origin;         // of the picture in the window
    simd_float2 m_size;
    simd_float2 m_margin;         // columns on the left and rows at the top that the game leaves empty
};

/** The curve between the finished picture and the screen. */
struct HostGammaRamp {
    simd_float4 m_entries[256];
};

/** The velocity pass: how what moves gets from its place on the screen to the place in the last picture. */
struct HostVelocity {
    simd_float2 m_factor;         // for the vector from the shader of the game
    simd_float2 m_constant;       // in parts of the picture
};

struct SceneMotion {
    simd_float4x4 m_reprojection;    // from the camera of this picture to that of the last one
    simd_float2   m_extent;          // pixels
    simd_float2   m_jitter;          // pixels
    simd_float2   m_halfPixel;       // the game's shift of everything, after the projection
    float         m_depthScale;      // distance = m_depthOffset / (m_depthScale - depth)
    float         m_depthOffset;
};

struct SceneBlur {
    simd_float2 m_motionExtent;      // pixels of the motion
    simd_float2 m_extent;            // pixels of the picture
    float       m_halfShutter;       // part of the movement on each side of a pixel
    float       m_depthScale, m_depthOffset;
    int         m_tileSize;          // also the longest movement
};

struct LibertyTemporal {
    simd_uint2  m_extent;
    simd_float2 m_jitter;
    float       m_historyWeight;
    float       m_near, m_far;
    unsigned int m_isReset;
};

struct LibertyDepthOfField {
    simd_float2 m_extent;            // of the picture
    float       m_focus, m_inverseRange, m_largest;
    float       m_depthScale, m_depthOffset;
};

struct LibertyBloom {
    simd_float2 m_inverseTarget;
    float       m_mix;
};
