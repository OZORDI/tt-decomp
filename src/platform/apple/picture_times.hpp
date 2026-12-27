/**
 * picture_times.hpp — what the renderer tells host_latency.cpp about its pictures
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Times are in seconds, by the clock of CACurrentMediaTime. Pictures have the numbers of
 * hostRenderer_GetPictureNumber.
 */
#pragma once

#include <cstdint>

namespace metal::times {

/** The thread that draws has waited for the screen or the graphics chip, which is no work of its own. */
void AddWait(double seconds);
/** The commands of a picture are on their way. shortestTime: from one picture to the next, as the screen allows it. */
void OnCommitted(uint32_t picture, double shortestTime);
/** The thread that draws is free for the next picture. */
void OnPresented();
/** The graphics chip has finished it, after so much work. */
void OnDrawn(uint32_t picture, double workTime);
/** The screen gets it, or the generated picture before it. */
void OnShown(uint32_t picture);

}  // namespace metal::times
