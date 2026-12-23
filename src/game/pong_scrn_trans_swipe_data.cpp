/**
 * pong_scrn_trans_swipe_data.cpp — the kinds of swipes between two screens
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/pong_scrn_trans_swipe_data.hpp"

extern "C" {
SwipePattern g_swipePatterns[SWIPE_PATTERN_COUNT] = {
    {
        0.6f, 0.0f,
        {0.0f, 0.0f}, {0.0f, 0.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.0f},
        false, false, "fade out"
    },
    {
        0.6f, 0.0f,
        {1.0f, 0.0f}, {0.0f, 0.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.0f},
        false, false, "slide right"
    },
    {
        0.6f, 0.0f,
        {0.0f, 1.0f}, {0.0f, 0.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.0f},
        false, false, "slide down"
    },
    {
        0.6f, 0.0f,
        {-1.0f, 0.0f}, {0.0f, 0.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.0f},
        false, false, "slide left"
    },
    {
        0.6f, 0.0f,
        {0.0f, -1.0f}, {0.0f, 0.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.0f},
        false, false, "slide up"
    },
    {
        0.6f, 0.0f,
        {0.5f, 0.5f}, {-1.0f, -1.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        false, false, "scale to BR"
    },
    {
        0.6f, 0.0f,
        {-0.5f, -0.5f}, {-1.0f, -1.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        true, false, "scale to UL"
    },
    {
        0.6f, 0.0f,
        {-0.5f, 0.5f}, {-1.0f, -1.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        false, false, "scale to BL"
    },
    {
        0.6f, 0.0f,
        {0.5f, -0.5f}, {-1.0f, -1.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        false, false, "scale to UR"
    },
    {
        0.6f, 0.0f,
        {0.0f, 0.0f}, {-1.0f, -1.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.0f},
        false, false, "shrink to center"
    },
    {
        0.6f, 0.0f,
        {0.0f, 0.0f}, {2.0f, 2.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.0f},
        false, false, "zoom in"
    },
    {
        0.6f, 0.0f,
        {0.0f, 0.0f}, {-1.0f, 0.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.0f},
        false, false, "shrink to Vline"
    },
    {
        0.6f, 0.0f,
        {0.0f, 0.0f}, {0.0f, -1.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.0f},
        false, false, "shrink to Hline"
    },
    {
        0.6f, 0.0f,
        {-1.0f, 0.0f}, {0.0f, 0.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.5f},
        true, false, "live from left"
    },
    {
        0.6f, 0.0f,
        {0.0f, 1.0f}, {0.0f, 0.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.5f},
        true, false, "live from top"
    },
    {
        0.6f, 0.0f,
        {0.5f, 0.5f}, {-1.0f, -1.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.5f},
        true, false, "live zoom UL"
    },
    {
        0.6f, 0.0f,
        {0.0f, 0.0f}, {-1.0f, -1.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 0.5f},
        true, false, "live zoom center"
    },
};
} // extern "C"
