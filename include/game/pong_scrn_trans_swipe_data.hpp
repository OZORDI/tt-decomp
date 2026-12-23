/**
 * pong_scrn_trans_swipe_data.hpp — the kinds of swipes between two screens
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>

inline constexpr std::size_t SWIPE_PATTERN_COUNT = 17;

/** How pongScrnTransSwipe moves, scales and fades the picture. All changes are as fractions of the screen. */
struct SwipePattern {
    float             m_duration;           // +0x00  seconds
    float             m_rotationScale;      // +0x04  turns
    float             m_offsetDelta[2];     // +0x08  how far the picture moves
    float             m_sizeDelta[2];       // +0x10  what is added to its width and height
    alignas(16) float m_startColor[4];      // +0x20  RGBA
    float             m_endColor[4];        // +0x30
    bool              m_reverse;            // +0x40  runs backwards, with the picture that is being drawn
    bool              m_pause;              // +0x41  see pongScrnTransSwipe::Begin and End
    const char*       m_pName;              // +0x44  not read
};
static_assert(alignof(SwipePattern) == 16 && sizeof(SwipePattern) == 0x50, "SwipePattern size");

extern "C" SwipePattern g_swipePatterns[SWIPE_PATTERN_COUNT];  // @ 0x825D09A0
