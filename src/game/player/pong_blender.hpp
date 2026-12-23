/**
 * pong_blender.hpp - pongBlender, the animations of a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * RTTI calls the class pongBlender (vtables @ 0x82028254 and 0x82028260). It
 * owns the blenders for swings, serves, the face, emotes and movement. The
 * code before this file named it "player state"; the overlay is still
 * pongPlayerState.
 */
#pragma once

#include "pong_player.hpp"

struct AnimFrame;
struct SwingPlan;
struct phMat44;

pongPlayerState* pongBlender_Destroy(pongPlayerState* blender, int flags);   // [0] @ 0x820CB910
/** Second base, slot 1; `sink` is the blender + 4. @ 0x820CD3B8 */
void  pongBlender_OnMessage(void* sink, const uint16_t* message);
void  pongBlender_SetPlayerIndex(pongPlayerState* blender, int32_t playerIndex);  // @ 0x820CBA40
void  pongBlender_Reset(pongPlayerState* blender);                            // @ 0x820CBBC8
void  pongBlender_PrepareServe(pongPlayerState* blender);                     // @ 0x820CE2B8

/** Whether a selected swing has to wait for the ball. @ 0x820CC2C0 */
bool  pongBlender_MustQueueSwing(const pongPlayerState* blender, const SwingPlan* plan);
void  pongBlender_StartSwing(pongPlayerState* blender);                       // @ 0x820CE170
/** Velocity of the paddle after the hit, for the running swing or serve. `out` is the hidden result pointer. @ 0x820CE458 */
vec3* pongBlender_GetPaddleVelocity(vec3* out, pongPlayerState* blender);

/** Fades from the frame kept at +0x40 to `frame`; returns the result. @ 0x820CC5A8 */
AnimFrame* pongBlender_BlendFrame(pongPlayerState* blender, const AnimFrame* frame);
/** @ 0x820CD738 */
int   pongBlender_IsPlayingAlternative(pongPlayerState* blender);
/** Place of a ball held in the hand. @ 0x820CE090 */
void  pongBlender_GetHeldBallMatrix(pongPlayerState* blender, phMat44* outMatrix);
