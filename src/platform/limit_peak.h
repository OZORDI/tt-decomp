/**
 * limit_peak.h - keeps loud sound within what an output can play
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The same as LimitPeak in apple/host_audio.mm.
 */
#pragma once

#include <math.h>

/** Rounds off what is louder than the output can play: the hit of a ball reaches 1.2. Most samples stay as they are. */
static inline float LimitPeak(float sample)
{
    const float exact = 0.9f, rest = 1.0f - exact;
    const float size = fabsf(sample);
    return size <= exact ? sample : copysignf(exact + rest * tanhf((size - exact) / rest), sample);
}
