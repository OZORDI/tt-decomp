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

void BeginScene(const Camera& camera);
void EndScene(D3DResource* pCourt);
void SetSteady(bool isSteady);
void KeepPicture();
bool BeginVelocities(hostMovingThings things, float blurScale);
void EndVelocities();
/** pDepthOfField: null without the modern one. */
void DrawLens(D3DResource* pCourt, D3DResource* pDepth, const Camera& camera, const DepthOfField* pDepthOfField, bool hasBloom);

#if defined(__OBJC__)
/** After each picture. */
void BeginPicture();
/** False if there is no picture to put before this one. scene: this one without texts and menus. */
bool Interpolate(id<MTLTexture> __strong& scene, id<MTLTexture> __strong& generated);
#endif

}  // namespace metal::effects
