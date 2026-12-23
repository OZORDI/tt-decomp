/**
 * pong_scrn_trans_swipe_data.hpp — Recovered screen-swipe pattern records.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

inline constexpr std::size_t SWIPE_PATTERN_COUNT = 17;

/**
 * lbl_825D09A0 @ 0x825D09A0 | size: 0x550
 *
 * Numeric fields are decoded into host byte order. The asserted offsets and
 * stride describe the original record, but raw big-endian image bytes must NOT
 * be cast to this native type. The debug-name field remains an explicit PPC32
 * address word; it is never a native pointer. Unread words are retained without
 * assigning speculative meanings. The original color loads are 16-byte aligned.
 */
struct alignas(16) SwipePattern {
    float m_duration;                       // +0x00
    float m_rotationScale;                  // +0x04: multiplied by two-pi in Render
    float m_offsetDelta[2];                 // +0x08: translation from the origin
    float m_sizeDelta[2];                   // +0x10: change from unit width/height
    std::uint32_t m_reserved18[2];          // +0x18: not read by recovered methods
    float m_startColor[4];                  // +0x20: RGBA at effective progress 0
    float m_endColor[4];                    // +0x30: RGBA at effective progress 1
    std::uint8_t m_reverse;                 // +0x40: reverse progress and select live image
    std::uint8_t m_pause;                   // +0x41: controls Begin/OnComplete flags
    std::uint8_t m_reserved42[2];           // +0x42
    std::uint32_t m_debugNameAddress;       // +0x44: original .rdata string address
    std::uint32_t m_reserved48[2];          // +0x48: retained trailing words
};

static_assert(std::is_standard_layout<SwipePattern>::value);
static_assert(sizeof(float) == 4);
static_assert(alignof(SwipePattern) == 16);
static_assert(sizeof(SwipePattern) == 0x50);
static_assert(offsetof(SwipePattern, m_duration) == 0x00);
static_assert(offsetof(SwipePattern, m_rotationScale) == 0x04);
static_assert(offsetof(SwipePattern, m_offsetDelta) == 0x08);
static_assert(offsetof(SwipePattern, m_sizeDelta) == 0x10);
static_assert(offsetof(SwipePattern, m_reserved18) == 0x18);
static_assert(offsetof(SwipePattern, m_startColor) == 0x20);
static_assert(offsetof(SwipePattern, m_endColor) == 0x30);
static_assert(offsetof(SwipePattern, m_reverse) == 0x40);
static_assert(offsetof(SwipePattern, m_pause) == 0x41);
static_assert(offsetof(SwipePattern, m_reserved42) == 0x42);
static_assert(offsetof(SwipePattern, m_debugNameAddress) == 0x44);
static_assert(offsetof(SwipePattern, m_reserved48) == 0x48);
static_assert(sizeof(SwipePattern) * SWIPE_PATTERN_COUNT == 0x550);

extern "C" {
extern SwipePattern g_swipePatterns[SWIPE_PATTERN_COUNT];  // @ 0x825D09A0
}
