/**
 * host_scene.hpp — effects of the host on the finished court
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game: anti-aliasing over several pictures, generated pictures, and other versions of the motion
 * blur, the depth of field and the bloom. The game says where the drawing of the court begins and ends and which of its own
 * effects it would draw now. For the console nothing of this exists, and the game does what it always did.
 * Implementation: src/platform/apple/host_scene.cpp.
 */
#pragma once

#include "platform/platform.h"

struct cameraViewport;
namespace rage {
class grcRenderTarget;
}
using rage::grcRenderTarget;

/** What the drawing calls between hostScene_BeginVelocities and hostScene_EndVelocities show. */
enum hostMovingThings {
    kHostMovingObjects,    // with the shaders of pong_motionblur
    kHostMovingBall,       // with its own shaders
    kHostUnsteadyEffects   // transparent, without a movement that is known
};

#if TT_PLATFORM_APPLE
void hostScene_Begin(const cameraViewport& camera);
/** The court is finished and copied to its texture. */
void hostScene_End(grcRenderTarget* pCourt);
/** While it is steady, pictures are copied into the court and not drawn. */
void hostScene_SetSteady(bool isSteady);
/** After the effects of the game and before texts and menus. */
void hostScene_KeepPicture();

bool hostScene_ReplacesMotionBlur();
/** blurScale: of the game's shader. False: nobody needs the velocities. */
bool hostScene_BeginVelocities(hostMovingThings things, float blurScale);
void hostScene_EndVelocities();

/** Takes over the largest blur of the game's depth of field and returns what is left for the game. */
float hostScene_TakeDepthOfField(float focus, float inverseRange, float largest);
bool  hostScene_ReplacesBloom();
/** Depth of field and bloom that the host has taken over. */
void  hostScene_DrawLens(grcRenderTarget* pCourt, grcRenderTarget* pDepth, bool hasBloom);
#else
inline void hostScene_Begin(const cameraViewport&) {}
inline void hostScene_End(grcRenderTarget*) {}
inline void hostScene_SetSteady(bool) {}
inline void hostScene_KeepPicture() {}
inline bool hostScene_ReplacesMotionBlur() { return false; }
inline bool hostScene_BeginVelocities(hostMovingThings, float) { return false; }
inline void hostScene_EndVelocities() {}
inline float hostScene_TakeDepthOfField(float, float, float largest) { return largest; }
inline bool hostScene_ReplacesBloom() { return false; }
inline void hostScene_DrawLens(grcRenderTarget*, grcRenderTarget*, bool) {}
#endif
