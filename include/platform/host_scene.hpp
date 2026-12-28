/**
 * host_scene.hpp — effects of the host on the finished court
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game: anti-aliasing over several pictures, generated pictures, ambient occlusion, and other
 * versions of the motion blur, the depth of field, the bloom, the reflections, the fog, the light in the air and the colours. The game says where the drawing of the court begins and ends and which of its own
 * effects it would draw now. For the console nothing of this exists, and the game does what it always did.
 * Implementation: src/platform/apple/host_scene.cpp.
 */
#pragma once

#include "platform/platform.h"

#include <cstdint>

struct cameraViewport;
struct pongReflections;
namespace rage {
class grcRenderTarget;
}
using rage::grcRenderTarget;

/** What the drawing calls between hostScene_BeginVelocities and hostScene_EndVelocities show. */
enum hostMovingThings {
    kHostMovingCloth,      // see hostScene_SetCloth; before the objects, which then are drawn without it
    kHostMovingObjects,    // with the shaders of pong_motionblur
    kHostMovingBall,       // with its own shaders
    kHostUnsteadyEffects   // transparent, without a movement that is known
};

#if TT_PLATFORM_APPLE
/** Before the mirrored scenes, which are as large as the court and then have no blur of the game. */
void hostScene_Begin(const cameraViewport& camera);
bool hostScene_ReplacesReflections();
/** The mirrored scene of the floor or the table is finished, but not copied to its texture yet. */
void hostScene_KeepMirrored(bool isFloor);
/** After the mirrored scenes and before the court: draws what they do not need any more. */
void hostScene_DrawSurroundings(const pongReflections& reflections);
bool hostScene_ReplacesSurroundings();
/** Puts better pictures in the place of the mirrored scenes. */
void hostScene_DrawReflections(const pongReflections& reflections, bool isUsed);
/** The court is finished and copied to its texture. hasLights: the level shows its lamps. */
void hostScene_End(grcRenderTarget* pCourt, bool hasLights);
/** The beams and the glow of the lamps. */
bool hostScene_ReplacesLights();
/** While it is steady, pictures are copied into the court and not drawn. */
void hostScene_SetSteady(bool isSteady);
/** After the effects of the game and before texts and menus. */
void hostScene_KeepPicture();
/** After hostScene_KeepPicture: something else than the scene is all over the picture, or moves over it. */
void hostScene_CoverPicture();
/** The same for a picture or, without one, a colour that lies evenly over all of it. color: ARGB, with the alpha of the blend. */
void hostScene_FadePicture(grcRenderTarget* pCover, uint32_t color);

bool hostScene_ReplacesMotionBlur();
/** blurScale: of the game's shader. False: nobody needs the velocities. */
bool hostScene_BeginVelocities(hostMovingThings things, float blurScale);
/**
 * Before each drawing call of kHostMovingCloth, whose vertices the game computes for each picture. The host keeps them for the
 * next one, where the same cloth has the same address. now, last: from the vertices to the screen.
 */
void hostScene_SetCloth(const void* pCloth, int vertexCount, const float (&now)[4][4], const float (&last)[4][4]);
void hostScene_EndVelocities();

/**
 * Before the depth of long hair, which hides the hair behind it. The game then blends the first layer with what is there, and
 * that would be the court. So all layers are drawn until hostScene_EndHairBehind, without depth. False: not needed.
 */
bool hostScene_BeginHairBehind();
void hostScene_EndHairBehind();

/** Takes over the largest blur of the game's depth of field and returns what is left for the game. */
float hostScene_TakeDepthOfField(float focus, float inverseRange, float largest);
bool  hostScene_ReplacesBloom();
/** The fog and the colours of the level, if the game calls hostScene_DrawLens. */
bool  hostScene_ReplacesGrading(bool callsDrawLens);
/** All that the host has taken over. */
void  hostScene_DrawLens(grcRenderTarget* pCourt, grcRenderTarget* pDepth, bool hasBloom);

/** After hostScene_DrawLens, if the game has no bloom of its own to add: whether its depth of field would not change a pixel. */
bool  hostScene_ReplacesFinish();
/** Then one drawing call between these two copies the finished court to all of the screen. */
void  hostScene_BeginFinished(grcRenderTarget* pCourt);
/** Nobody reads the depth of the court in this picture any more. */
void  hostScene_EndFinished(grcRenderTarget* pCourt, grcRenderTarget* pDepth);

/** Whether to leave out what a picture over the whole screen hides. */
inline bool hostScene_SkipsHidden() { return true; }

/** Between these two calls everything bends the picture that is behind it. */
void hostScene_BeginTrail(grcRenderTarget* pPicture);
void hostScene_EndTrail();
/** Between these two calls the second picture is a smoothly blurred copy of the first one. */
void hostScene_BeginMenuBlur(grcRenderTarget* pPicture, grcRenderTarget* pBlurred);
void hostScene_EndMenuBlur(grcRenderTarget* pBlurred);
#else
inline void hostScene_Begin(const cameraViewport&) {}
inline bool hostScene_ReplacesReflections() { return false; }
inline void hostScene_KeepMirrored(bool) {}
inline void hostScene_DrawSurroundings(const pongReflections&) {}
inline bool hostScene_ReplacesSurroundings() { return false; }
inline void hostScene_DrawReflections(const pongReflections&, bool) {}
inline void hostScene_End(grcRenderTarget*, bool) {}
inline bool hostScene_ReplacesLights() { return false; }
inline void hostScene_SetSteady(bool) {}
inline void hostScene_KeepPicture() {}
inline void hostScene_CoverPicture() {}
inline void hostScene_FadePicture(grcRenderTarget*, uint32_t) {}
#if TT_PLATFORM_XBOX360
inline bool hostScene_ReplacesMotionBlur() { return false; }
#else
/** Without versions of its own such a host can only leave the motion blur out: TT_MOTION_BLUR=0. */
bool hostScene_ReplacesMotionBlur();
#endif
inline bool hostScene_BeginVelocities(hostMovingThings, float) { return false; }
inline void hostScene_SetCloth(const void*, int, const float (&)[4][4], const float (&)[4][4]) {}
inline void hostScene_EndVelocities() {}
inline bool hostScene_BeginHairBehind() { return false; }
inline void hostScene_EndHairBehind() {}
inline float hostScene_TakeDepthOfField(float, float, float largest) { return largest; }
inline bool hostScene_ReplacesBloom() { return false; }
inline bool hostScene_ReplacesGrading(bool) { return false; }
inline void hostScene_DrawLens(grcRenderTarget*, grcRenderTarget*, bool) {}
inline bool hostScene_ReplacesFinish() { return false; }
inline void hostScene_BeginFinished(grcRenderTarget*) {}
inline void hostScene_EndFinished(grcRenderTarget*, grcRenderTarget*) {}
inline bool hostScene_SkipsHidden() { return false; }
inline void hostScene_BeginTrail(grcRenderTarget*) {}
inline void hostScene_EndTrail() {}
inline void hostScene_BeginMenuBlur(grcRenderTarget*, grcRenderTarget*) {}
inline void hostScene_EndMenuBlur(grcRenderTarget*) {}
#endif
