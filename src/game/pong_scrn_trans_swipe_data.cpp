/**
 * pong_scrn_trans_swipe_data.cpp — Original swipe-pattern data.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Source: mapped orig/434C4803/basefile_extracted at 0x825D09A0, 0x550 bytes.
 * Image SHA-256: ed1945ee17d26897e93798ca27ec8ff52130b60d624d6e5147e4ce1ce3d18fc8
 * All scalar bits, flags, reserved words and PPC32 name addresses are retained.
 * Numeric initializer values are host-endian; no raw guest pointers are formed.
 */

#include "game/pong_scrn_trans_swipe_data.hpp"

extern "C" {
SwipePattern g_swipePatterns[SWIPE_PATTERN_COUNT] = {
    // 0: fade out
    {
        0.6f, 0.0f,
        {0.0f, 0.0f}, {0.0f, 0.0f}, {0, 0},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.0f},
        0, 0, {0, 0}, 0x8206A168u, {0, 0}
    },
    // 1: slide right
    {
        0.6f, 0.0f,
        {1.0f, 0.0f}, {0.0f, 0.0f}, {0, 0},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.0f},
        0, 0, {0, 0}, 0x8206A15Cu, {0, 0}
    },
    // 2: slide down
    {
        0.6f, 0.0f,
        {0.0f, 1.0f}, {0.0f, 0.0f}, {0, 0},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.0f},
        0, 0, {0, 0}, 0x8206A150u, {0, 0}
    },
    // 3: slide left
    {
        0.6f, 0.0f,
        {-1.0f, 0.0f}, {0.0f, 0.0f}, {0, 0},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.0f},
        0, 0, {0, 0}, 0x8206A144u, {0, 0}
    },
    // 4: slide up
    {
        0.6f, 0.0f,
        {0.0f, -1.0f}, {0.0f, 0.0f}, {0, 0},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.0f},
        0, 0, {0, 0}, 0x8206A138u, {0, 0}
    },
    // 5: scale to BR
    {
        0.6f, 0.0f,
        {0.5f, 0.5f}, {-1.0f, -1.0f}, {0, 0},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        0, 0, {0, 0}, 0x8206A12Cu, {0, 0}
    },
    // 6: scale to UL
    {
        0.6f, 0.0f,
        {-0.5f, -0.5f}, {-1.0f, -1.0f}, {0, 0},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        1, 0, {0, 0}, 0x8206A120u, {0, 0}
    },
    // 7: scale to BL
    {
        0.6f, 0.0f,
        {-0.5f, 0.5f}, {-1.0f, -1.0f}, {0, 0},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        0, 0, {0, 0}, 0x8206A114u, {0, 0}
    },
    // 8: scale to UR
    {
        0.6f, 0.0f,
        {0.5f, -0.5f}, {-1.0f, -1.0f}, {0, 0},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        0, 0, {0, 0}, 0x8206A108u, {0, 0}
    },
    // 9: shrink to center
    {
        0.6f, 0.0f,
        {0.0f, 0.0f}, {-1.0f, -1.0f}, {0, 0},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.0f},
        0, 0, {0, 0}, 0x8206A0F4u, {0, 0}
    },
    // 10: zoom in
    {
        0.6f, 0.0f,
        {0.0f, 0.0f}, {2.0f, 2.0f}, {0, 0},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.0f},
        0, 0, {0, 0}, 0x8206A0ECu, {0, 0}
    },
    // 11: shrink to Vline
    {
        0.6f, 0.0f,
        {0.0f, 0.0f}, {-1.0f, 0.0f}, {0, 0},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.0f},
        0, 0, {0, 0}, 0x8206A0DCu, {0, 0}
    },
    // 12: shrink to Hline
    {
        0.6f, 0.0f,
        {0.0f, 0.0f}, {0.0f, -1.0f}, {0, 0},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.0f},
        0, 0, {0, 0}, 0x8206A0CCu, {0, 0}
    },
    // 13: live from left
    {
        0.6f, 0.0f,
        {-1.0f, 0.0f}, {0.0f, 0.0f}, {0, 0},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.5f},
        1, 0, {0, 0}, 0x8206A0BCu, {0, 0}
    },
    // 14: live from top
    {
        0.6f, 0.0f,
        {0.0f, 1.0f}, {0.0f, 0.0f}, {0, 0},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.5f},
        1, 0, {0, 0}, 0x8206A0ACu, {0, 0}
    },
    // 15: live zoom UL
    {
        0.6f, 0.0f,
        {0.5f, 0.5f}, {-1.0f, -1.0f}, {0, 0},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.5f},
        1, 0, {0, 0}, 0x8206A09Cu, {0, 0}
    },
    // 16: live zoom center
    {
        0.6f, 0.0f,
        {0.0f, 0.0f}, {-1.0f, -1.0f}, {0, 0},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.5f},
        1, 0, {0, 0}, 0x8206A088u, {0, 0}
    },
};
} // extern "C"
