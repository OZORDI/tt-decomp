/**
 * metal_effects.hpp — effects of the host on the finished court, and what the graphics settings mean for the renderer
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Without the types of Metal, so that host_scene.cpp can use it next to the game's headers;
 * the last part is only for metal_renderer.mm. The effects from LibertyRecomp are in liberty_effects.metal.
 */
#pragma once

#include "platform/host_display.hpp"
#include "platform/host_scene.hpp"

#if defined(__OBJC__)
#import <Metal/Metal.h>
#endif

struct D3DResource;

namespace metal::effects {

bool SupportsScaler();
/** Asks only for the system and the device, not for the screen. */
bool SupportsInterpolator();
/** Whether the screen can show more than white. */
bool SupportsHdr();
/** The largest value that the screen can ever show; white is 1. Main thread. */
void SetLargestHeadroom(float headroom);
/** Pictures per second of the screen that shows the window. Main thread. */
void SetRefreshRate(int refreshRate);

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

/** A horizontal mirror. The size is half of it, 0 = without an end. */
struct Mirror {
    float m_height, m_width, m_length;
    float m_brightness;
};

/** One side of the surroundings, seen with a right angle. */
struct Face {
    float m_right[3], m_up[3], m_forward[3];
};
constexpr int kFaces = 5;    // nothing looks up in the mirrored world

/** What was drawn last is one side of the surroundings. */
void KeepFace(int number, const Face& face, const float (&position)[3], float depthScale, float depthOffset);
bool HasFaces();
/** number: 0 the floor, 1 the table. isUsed: false gives the texture of the game its own picture back. */
void DrawReflection(int number, D3DResource* pTexture, const Mirror& mirror, bool isUsed);

void BeginScene(const Camera& camera);
/** pAir: null without lamps and fog. */
void EndScene(D3DResource* pCourt, const Air* pAir);
void BeginTrail(D3DResource* pPicture);
void EndTrail();
void BeginMenuBlur(D3DResource* pPicture, D3DResource* pBlurred);
void EndMenuBlur(D3DResource* pBlurred);
void SetSteady(bool isSteady);
void KeepPicture();
bool BeginVelocities(hostMovingThings things, float blurScale);
void EndVelocities();
/** pDepthOfField: null without the modern one. */
void DrawLens(D3DResource* pCourt, D3DResource* pDepth, const Camera& camera, const DepthOfField* pDepthOfField, bool hasBloom,
              const Grading& grading);

#if defined(__OBJC__)
/** After each picture. */
void BeginPicture();
/** The thread of metal_presenter.mm shows the pictures, with or without generated ones between them. */
bool ShowsPairs();
/** False if there is no picture to put before this one. scene: this one without texts and menus. */
bool Interpolate(id<MTLTexture> __strong& scene, id<MTLTexture> __strong& generated);
#endif

}  // namespace metal::effects
