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
    float       m_headroom;       // for Auto HDR: the largest value of the screen, white is 1. 0 = without it
    float       m_brightest;      // for native HDR: the largest value of this picture. 0 = without it
    simd_float4 m_fade;           // what lies evenly over the scene of this picture: the factor of its colour, and its alpha
    simd_float4 m_fadeMade;       // the same for the generated picture
};

/** The velocity pass: how what moves gets from its place on the screen to the place in the last picture. */
struct HostVelocity {
    simd_float2 m_factor;         // for the vector from the shader of the game
    simd_float2 m_constant;       // in parts of the picture
};

/** Cloth in the velocity pass, with the vertices of this picture and of the last one. */
struct SceneCloth {
    simd_float4x4 m_now, m_last;        // to the screen
    simd_float2   m_scale, m_offset;    // of the position, as for the shaders of the game
    unsigned int  m_stride;             // bytes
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

/** The movements in tiles, for the motion blur and the generated picture. */
struct SceneTiles {
    simd_float2 m_motionExtent;      // pixels of the motion
    float       m_halfShutter;       // see SceneBlur
    int         m_tileSize;
};

/** What moves in a part of the picture; sceneTiles puts the parts of a tile together. */
struct SceneMovements {
    simd_float2 m_longest, m_shortest;
    simd_float2 m_lowest, m_highest;    // of each coordinate
    float       m_most, m_least;        // the squares of the lengths
    float       m_break;                // the largest jump from one place to the next
};

/** What moves in a tile and around it. */
enum SceneTileKind {
    kSceneTileStill,
    kSceneTileAlike,    // everything in the same way
    kSceneTileMixed,
    kSceneTileKindCount
};

/** A beam of light with four sides. */
struct SceneShaft {
    simd_float4 m_position;          // of the lamp; w: the length
    simd_float4 m_axis;              // w: how fast the light gets weaker
    simd_float4 m_right, m_up;
    simd_float4 m_sizes;             // half the width and height at the lamp and at the end
    simd_float4 m_color;             // w: 1 = with corners, 0 = round
    simd_float4 m_dust;              // x: how much of it is seen
};

/** The light around a lamp, or around a tube from a to b. */
struct SceneGlow {
    simd_float4 m_a, m_b;            // w of a: how far it reaches; w of b: square of the radius of the ball around all of it
    simd_float4 m_color;
};

/** 4096 bytes are the limit for constants without a buffer. */
#define kMaxShafts 12
#define kMaxGlows 48

struct SceneAir {
    simd_float4x4 m_toWorld;         // from the place on the screen and the depth
    simd_float4   m_camera;
    simd_float4   m_fog;             // colour; w: density at the floor
    simd_float2   m_extent;          // pixels of the scene
    simd_float2   m_halfPixel;       // see SceneMotion
    float         m_depthScale, m_depthOffset;
    float         m_fogStart, m_fogHeight;
    float         m_time;
    int           m_shaftCount, m_glowCount;
    float         m_lampGain;        // for native HDR: how much brighter the middle of a lamp is. 0 = without it
    SceneShaft    m_shafts[kMaxShafts];
    SceneGlow     m_glows[kMaxGlows];
};

struct SceneCompose {
    float m_depthScale, m_depthOffset;
    int   m_hasOcclusion, m_hasAir;
    float m_ballLimit;               // for native HDR: the ball gets no brighter, white is 1. 0 = without it
};

struct SceneFinish {
    simd_float4 m_colorCorrect;      // of the level; w: contrast
    simd_float4 m_constAdd;          // w: saturation
    int         m_channels[4];       // see HostCopy
    float       m_bloom;             // part of the light that is scattered
    float       m_sepia, m_radialBlur;
    float       m_noise;             // another value in each picture
    float       m_headroom;          // for native HDR: the brightest light, white is 1. 0 = without it
    float       m_fringe;            // from red to blue in the corners, as part of the way there from the middle
};

struct SceneExposure {
    float m_speed;                   // part of the way to the new value
    int   m_isReset;
};

struct SceneTrail {
    simd_float2 m_extent;            // pixels of the target
    float       m_strength;
    float       m_headroom;          // see SceneFinish
};

struct SceneReflectionBlur {
    simd_float2 m_extent;
    float       m_phase;
};

/** One side of the surroundings that are drawn for the reflections. */
struct SceneFace {
    simd_float4 m_right, m_up, m_forward;    // world space
};
#define kFaceCount 5

struct SceneKeepFace {
    simd_float2 m_extent;
    float       m_depthScale, m_depthOffset;
    int         m_face;
};

#define kReflectionMirrored 0        // the mirrored scene of the game
#define kReflectionImage 1           // the last picture
#define kReflectionFaces 2           // the surroundings

struct LibertyReflection {
    simd_float4x4 m_viewProjection, m_lastViewProjection;
    simd_float4x4 m_toWorld;         // as in SceneAir
    simd_float4   m_camera, m_direction;
    simd_float4   m_probe;           // where the surroundings are seen from, in the mirrored world
    simd_float4   m_table;           // height, half the width, half the length
    simd_float2   m_extent;
    simd_float2   m_halfPixel;
    simd_float2   m_jitter;          // pixels of the scene, and of a smaller picture of it as well
    simd_float2   m_brightness;      // of the floor, of the table
    float         m_depthScale, m_depthOffset;
    float         m_imageDepthScale, m_imageDepthOffset;    // of the last picture
    float         m_phase;
    int           m_source;
    int           m_isFloor;         // only for libertyKeepMirrored
    SceneFace     m_faces[kFaceCount];
};

struct LibertyOcclusion {
    simd_float2 m_extent;            // pixels of the scene
    simd_float2 m_tangents;          // of half the angle of view
    float       m_depthScale, m_depthOffset;
    float       m_radius;            // metres
    float       m_strength;
    float       m_farthest;
    float       m_phase;
};

struct LibertyTemporal {
    simd_uint2  m_extent;
    simd_float2 m_jitter;
    float       m_historyWeight;
    float       m_near, m_far;
    unsigned int m_isReset;
};

/** For FXAA and SMAA. */
struct SceneEdges {
    simd_float2 m_pixel;             // 1 / size of the picture
    simd_float2 m_extent;
    float       m_depthScale, m_depthOffset;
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
