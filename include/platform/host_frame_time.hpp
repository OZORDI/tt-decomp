/**
 * host_frame_time.hpp — how much time passes in the game from one picture to the next
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. On the console each picture lasts 1/60 s, and the game counts on it: its clock goes on by
 * 1/60 s with every picture, and much of it counts pictures instead of seconds. A host has as many pictures per second as it
 * can draw. There the clock goes on by the time that has really passed, and the functions below turn an amount per picture of
 * the console into one per picture of the host. For the console they return what they get, so nothing of them is left there.
 *
 * The game was made for steps of at most 1/30 s. A picture that takes longer gets several updates, each of them short enough;
 * "picture" below then means one of these updates.
 */
#pragma once

#include <cstdint>

#include "platform/platform.h"

#if TT_PLATFORM_XBOX360

// always_inline: the checks against the original compile without inlining.
#define TT_VANISHES __attribute__((always_inline)) inline
TT_VANISHES bool     hostFrameTime_IsConsoleStep() { return true; }
TT_VANISHES void     hostFrameTime_BeginUpdate() {}
TT_VANISHES float    hostFrameTime_PerPicture(float amount) { return amount; }
TT_VANISHES float    hostFrameTime_PerConsolePicture(float amount) { return amount; }
TT_VANISHES float    hostFrameTime_Keep(float share) { return share; }
TT_VANISHES float    hostFrameTime_Take(float share) { return share; }
TT_VANISHES uint32_t hostFrameTime_GetPictures(uint32_t count) { return count; }
TT_VANISHES int      hostFrameTime_GetStepCount() { return 1; }
TT_VANISHES float    hostFrameTime_GetDrawnTime(float updateTime) { return updateTime; }
TT_VANISHES void     hostFrameTime_BeginLoadingPicture() {}
TT_VANISHES bool     hostFrameTime_IsMovieDue(float) { return true; }
TT_VANISHES bool     hostFrameTime_NeedsUpdate() { return false; }
#undef TT_VANISHES

#else

/**
 * Whether every picture is 1/60 s, as on the console. TT_FIXED_STEP=1 asks for it; then the same buttons at the same pictures
 * give the same game. It is also so in the checks that count pictures: TT_BUTTONS, TT_TAPS, TT_PICTURES and TT_BALL_TEST.
 * TT_FIXED_STEP=0 follows the real time, a larger number is that many pictures per second, each of the same length.
 */
bool     hostFrameTime_IsConsoleStep();
/** The pictures per second of TT_FIXED_STEP; 0 = real time. */
double   hostFrameTime_GetFixedRate();
/** Once per update, before the clock of the game goes on. Also during a pause. */
void     hostFrameTime_BeginUpdate();
/** Something that is added once per picture. */
float    hostFrameTime_PerPicture(float amount);
/** The opposite: a movement or a time of this picture as it would be in 1/60 s. */
float    hostFrameTime_PerConsolePicture(float amount);
/** The share of a value that stays with each picture. */
float    hostFrameTime_Keep(float share);
/** The share of a way that is gone with each picture. */
float    hostFrameTime_Take(float share);
/** A number of pictures to wait, at least 1. */
uint32_t hostFrameTime_GetPictures(uint32_t count);
/** How many times 1/60 s has ended with this picture, for what can only be done as a whole: 0, 1 or 2. */
int      hostFrameTime_GetStepCount();
/** For what is drawn: the time from one picture to the next in seconds, which can have several updates of `updateTime`. */
float    hostFrameTime_GetDrawnTime(float updateTime);
/** Once per picture of a screen that draws itself while the game starts or loads. Nothing else goes on then. */
void     hostFrameTime_BeginLoadingPicture();
/** Once per picture while a movie runs: whether it needs its next picture. */
bool     hostFrameTime_IsMovieDue(float picturesPerSecond);
/** How many pictures the movie has to leave out before the one that is due, because the host draws fewer than it has. */
int      hostFrameTime_TakeMissedMoviePictures();
/** After an update: whether this picture lasts so long that the game needs another one before it is drawn. */
bool     hostFrameTime_NeedsUpdate();

#endif
