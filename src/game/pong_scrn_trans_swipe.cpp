/**
 * pong_scrn_trans_swipe.cpp — Recovered swipe-transition operations.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Begin/OnComplete remain in pong_render.cpp pending native callback and shared
 * state bindings. Render has its complete recovered calculations and draw-call
 * contract here; the native draw backend is an explicit unresolved dependency.
 */

#include "game/pong_scrn_trans_swipe.hpp"
#include "game/pong_scrn_trans_swipe_data.hpp"
#include "graphics/color.hpp"
#include "graphics/screen_overlay.hpp"

#include <cmath>

/**
 * pongScrnTransSwipe::Update (pongScrnTransSwipe_vfn_3)
 * @ 0x82378BD0 | size: 0x50
 *
 * Advance time and latch completion. The original only clamps the upper time
 * bound: negative time deltas may produce negative progress, and a previously
 * set completion flag is not cleared here. The ordered comparison also leaves
 * completion unchanged for NaN; nonpositive/NaN duration produces zero progress.
 */
void pongScrnTransSwipe::Update(float deltaTime) {
    m_elapsedTime = deltaTime + m_elapsedTime;
    if (m_elapsedTime >= m_duration) {
        m_elapsedTime = m_duration;
        m_finished = true;
    }

    // 0x8202D110 is exactly 0.0f, not an epsilon threshold.
    m_progress = m_duration > 0.0f ? m_elapsedTime / m_duration : 0.0f;
}

/**
 * pongScrnTransSwipe::Render (pongScrnTransSwipe_vfn_4)
 * @ 0x82378C20 | size: 0x174
 *
 * Translate and scale the captured/live image, interpolate its RGBA color,
 * and submit the original six-argument draw call. The two float pairs describe
 * offset and size, not two four-component corners. Pattern index must be valid;
 * the original routine neither bounds-checks it nor clamps progress.
 */
void pongScrnTransSwipe::Render() {
    const SwipePattern& pattern = g_swipePatterns[m_patternIndex];
    const float progress = pattern.m_reverse != 0 ? 1.0f - m_progress : m_progress;

    float offset[2];
    float size[2];
    for (std::size_t axis = 0; axis < 2; ++axis) {
        offset[axis] = pattern.m_offsetDelta[axis] * progress;

        // Preserve the original fadds/fsubs/fmuls/fadds rounding boundaries.
        // Even (delta + 1) - 1 cannot be simplified for arbitrary float values.
        const float endSize = pattern.m_sizeDelta[axis] + 1.0f;
        const float sizeChange = endSize - 1.0f;
        const float scaledChange = sizeChange * progress;
        size[axis] = scaledChange + 1.0f;
    }

    float color[4];
    for (std::size_t channel = 0; channel < 4; ++channel) {
        const float change = pattern.m_endColor[channel] - pattern.m_startColor[channel];
        // Each fmadds fuses the multiply/add after the separately rounded fsubs.
        color[channel] = std::fma(change, progress, pattern.m_startColor[channel]);
    }

    std::uint32_t packedColor;
    const std::uint32_t* colorPointer = util_PackColorRGBA(&packedColor, color);

    // 0x8202C02C is binary32 two-pi, not an opacity scale or 1/256.
    constexpr float TWO_PI = 0x1.921fb6p+2f;
    const float fullRotation = pattern.m_rotationScale * TWO_PI;
    const float rotationRadians = fullRotation * progress;
    hudFlashBase_0420_g(g_renderContext, offset, size, rotationRadians, pattern.m_reverse, colorPointer);
}

/**
 * pongScrnTransSwipe::Reset (pongScrnTransSwipe_vfn_6)
 * @ 0x82378DE0 | size: 0x34
 *
 * Reset only the six fields written by the original routine. The initial
 * duration comes from 0x8202D10C (0.5f), not 0x8202D108 (1.0f). A nonzero
 * selection flag enables sequential cycling, not random pattern selection.
 * Callback records and the remaining object state are deliberately untouched.
 */
void pongScrnTransSwipe::Reset() {
    m_finished = false;
    m_patternIndex = 0;
    m_duration = 0.5f;
    m_elapsedTime = 0.0f;
    m_progress = 0.0f;
    m_cyclePatterns = 1;
}
