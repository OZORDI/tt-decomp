/**
 * pong_blender.hpp - pongBlender, the animations of a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * RTTI calls the class pongBlender (vtables @ 0x82028254 and 0x82028260). It
 * owns the blenders for swings, serves, the face, emotes and movement. It is
 * still declared as a pongPlayer, because the first queries were written that
 * way.
 */
#pragma once

#include "pong_player.hpp"

struct AnimFrame;
struct SwingPlan;
struct phMat44;

pongBlender* pongBlender_Destroy(pongBlender* blender, int flags);           // [0] @ 0x820CB910
/** Second base, slot 1; `sink` is the blender + 4. @ 0x820CD3B8 */
void  pongBlender_OnMessage(void* sink, const uint16_t* message);
void  pongBlender_SetPlayerIndex(pongBlender* blender, int32_t playerIndex);      // @ 0x820CBA40
void  pongBlender_Reset(pongBlender* blender);                                // @ 0x820CBBC8
void  pongBlender_PrepareServe(pongBlender* blender);                         // @ 0x820CE2B8

/** Whether a selected swing has to wait for the ball. @ 0x820CC2C0 */
bool  pongBlender_MustQueueSwing(const pongBlender* blender, const SwingPlan* plan);
void  pongBlender_StartSwing(pongBlender* blender);                           // @ 0x820CE170
/** Velocity of the paddle after the hit, for the running swing or serve. `out` is the hidden result pointer. @ 0x820CE458 */
vec3* pongBlender_GetPaddleVelocity(vec3* out, pongBlender* blender);

/** Fades from the frame kept at +0x40 to `frame`; returns the result. @ 0x820CC5A8 */
AnimFrame* pongBlender_BlendFrame(pongBlender* blender, const AnimFrame* frame);
/** @ 0x820CD738 */
int   pongBlender_IsPlayingAlternative(pongBlender* blender);
/** Place of a ball held in the hand. @ 0x820CE090 */
void  pongBlender_GetHeldBallMatrix(pongBlender* blender, phMat44* outMatrix);
