/**
 * metal_effects.hpp — effects of the host on the finished court, and what the graphics settings mean for the renderer
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Without the types of Metal, so that host_scene.cpp can use it next to the game's headers;
 * the last part is only for metal_renderer.mm. The effects from LibertyRecomp are in liberty_effects.metal.
 */
#pragma once

#include "platform/apple/host_shader_types.h"
#include "platform/host_display.hpp"
#include "platform/host_scene.hpp"

#if defined(__OBJC__)
#import <Metal/Metal.h>
#include <simd/simd.h>
#endif

struct D3DResource;

namespace metal::effects {

bool SupportsScaler();
/** Whether the screen can show more than white. */
bool SupportsHdr();
/** The largest value that the screen can ever show; white is 1. Main thread. */
void SetLargestHeadroom(float headroom);
/** Pictures per second of the screen that shows the window. Main thread. */
void SetRefreshRate(int refreshRate);
/** 60 if it is not known. Any thread. */
int  GetRefreshRate();

/** Width / height of the picture in a window of this shape. */
double GetPictureRatio(double windowRatio);
/** Of the pictures that are drawn now. */
float GetCurrentRatio();
void  SetFit(hostPictureFit fit);

struct Camera {
    float m_viewProjection[4][4];    // for rows on the left side, as the game has them
    float m_position[3], m_direction[3];
    float m_near, m_far;
    float m_depthScale, m_depthOffset;    // distance = m_depthOffset / (m_depthScale - depth)
    float m_fieldOfView, m_aspectRatio;
};

/** Behind the focus the blur grows with the distance, up to the largest one. */
struct DepthOfField {
    float m_focus, m_inverseRange, m_largest;
};

/** A beam with four sides. */
struct Shaft {
    float m_position[3], m_axis[3], m_right[3], m_up[3];
    float m_length, m_falloff;
    float m_near[2], m_far[2];    // half of the width and the height
    float m_color[3];             // light, not as the screen takes it
    float m_dust;
    bool  m_hasCorners;
};

/** From a to b; for a round lamp both are the same. */
struct Glow {
    float m_a[3], m_b[3];
    float m_size;
    float m_color[3];
};

struct Air {
    float        m_fog[3], m_density, m_fogStart, m_fogHeight;
    float        m_time;
    const Shaft* m_pShafts;
    int          m_shaftCount;
    const Glow*  m_pGlows;
    int          m_glowCount;
};

/** The colours of the level. */
struct Grading {
    float m_colorCorrect[3], m_constAdd[3];
    float m_saturation, m_contrast;
};

/** The table as a mirror. The floor is one as well, at the height 0 and without an end. */
struct Mirror {
    float m_height, m_width, m_length;
};

/** One side of the surroundings, seen with a right angle. */
struct Face {
    float m_right[3], m_up[3], m_forward[3];
};
constexpr int kFaces = 5;    // nothing looks up in the mirrored world

/** What was drawn last is one side of the surroundings. */
void KeepFace(int number, const Face& face, const float (&position)[3], float depthScale, float depthOffset);
bool HasFaces();
/** What was drawn last is the mirrored scene of the floor, or that of the table, which is kept only where the table is. */
void KeepMirrored(bool isFloor, const Mirror& table);
/** One picture for both, because each pixel shows only one of them. A brightness of 0 has no reflection. */
void DrawReflections(D3DResource* pFloor, D3DResource* pTable, const Mirror& table, float floorBrightness,
                     float tableBrightness);

void BeginScene(const Camera& camera);
/** pAir: null without lamps and fog. */
void EndScene(D3DResource* pCourt, const Air* pAir);
/** See hostScene_BeginFinished. */
void BeginFinished(D3DResource* pCourt);
void EndFinished(D3DResource* pCourt, D3DResource* pDepth);
void BeginTrail(D3DResource* pPicture);
void EndTrail();
void BeginMenuBlur(D3DResource* pPicture, D3DResource* pBlurred);
void EndMenuBlur(D3DResource* pBlurred);
void SetSteady(bool isSteady);
void KeepPicture();
void CoverPicture();
/** pCover: null for a plain colour. */
void FadePicture(D3DResource* pCover, uint32_t color);
bool BeginVelocities(hostMovingThings things, float blurScale);
void SetCloth(const void* pCloth, int vertexCount, const float (&now)[4][4], const float (&last)[4][4]);
void EndVelocities();
/** The next drawing calls only blend colours. They leave the depth and the alpha of the picture as they are. */
void SetHairBehind(bool isBehind);
/** pDepthOfField: null without the modern one. */
void DrawLens(D3DResource* pCourt, D3DResource* pDepth, const Camera& camera, const DepthOfField* pDepthOfField, bool hasBloom,
              const Grading& grading);

#if defined(__OBJC__)
/** After each picture. */
void BeginPicture();
/** DrawLens has made the scene of this picture ready for the screen. */
bool IsFinished();
/** The thread of metal_presenter.mm shows the pictures, with or without generated ones between them. */
bool ShowsPairs();
/** The scene of this picture is on the screen, so that a generated one can come before the next. */
bool IsKept();
struct Fade {
    simd_float4    m_now, m_made;    // factor of the colour and alpha, in this picture and in the generated one before it
    id<MTLTexture> m_cover;          // nil: a plain colour
};
const Fade& GetFade();
/** A picture between the last one and this. The shaders make it while they show it, so it is never stored. */
struct Generated {
    id<MTLTexture> m_now, m_last;    // the scenes without texts and menus
    id<MTLTexture> m_motion;
    id<MTLTexture> m_found;          // the movement through each pixel where things move in different ways
    id<MTLTexture> m_tiles;
    SceneTiles     m_constants;
};
/** False if there is no picture to put before this one. */
bool Interpolate(Generated& generated);
#endif

}  // namespace metal::effects
