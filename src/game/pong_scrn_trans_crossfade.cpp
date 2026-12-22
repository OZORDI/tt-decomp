/**
 * pong_scrn_trans_crossfade.cpp — Recovered cross-fade state and draw submission.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Begin/End remain in pong_render.cpp pending their callback reconstruction.
 * This module preserves native numeric results, not guest FPSCR exception state.
 */

#include "game/pong_scrn_trans_crossfade.hpp"
#include "graphics/screen_overlay.hpp"

#include <limits>

/**
 * pongScrnTransFreezeAndCrossFade::Update @ 0x823789A8 | size: 0x70
 *
 * Pausing suppresses accumulation, not completion or alpha evaluation. Negative
 * deltas are permitted, and completion stays latched. The duration comparison
 * uses exactly zero, not an epsilon. An unordered duration selects zero alpha.
 */
void pongScrnTransFreezeAndCrossFade::Update(float deltaTime) {
    if (g_pauseFlag == 0) {
        m_elapsedTime += deltaTime;
    }
    if (m_elapsedTime >= m_duration) {
        m_elapsedTime = m_duration;
        m_finished = true;
    }

    if (m_duration > 0.0f) {
        const float progress = m_elapsedTime / m_duration;
        m_alpha = 1.0f - progress;
    } else {
        m_alpha = 0.0f;
    }
}

/**
 * pongScrnTransFreezeAndCrossFade::Render @ 0x82378A18 | size: 0x5C
 *
 * Unlike the general RGBA packer, this caller does not saturate alpha to [0,1].
 * fmuls/fctiwz produces a signed word; rlwinm retains its low byte in the alpha
 * channel. Preserve that byte behavior without an undefined native conversion.
 * The existing util_03C0 backend is not completed by this caller reconstruction.
 */
void pongScrnTransFreezeAndCrossFade::Render() {
    const float scaledAlpha = m_alpha * 255.0f; // binary constant @ 0x82079BE0
    const double value = static_cast<double>(scaledAlpha);
    constexpr auto MIN_WORD = std::numeric_limits<std::int32_t>::min();
    constexpr auto MAX_WORD = std::numeric_limits<std::int32_t>::max();

    std::int32_t alphaWord;
    if (!(value >= static_cast<double>(MIN_WORD))) {
        // Includes NaN and negative overflow, matching the recovered fctiwz word.
        alphaWord = MIN_WORD;
    } else if (value > static_cast<double>(MAX_WORD)) {
        alphaWord = MAX_WORD;
    } else {
        alphaWord = static_cast<std::int32_t>(value);
    }

    const auto unsignedWord = static_cast<std::uint32_t>(alphaWord);
    std::uint32_t color = (unsignedWord << 24) | 0x00FFFFFFu;
    util_03C0(g_renderContext, &color);
}

/**
 * pongScrnTransFreezeAndCrossFade::Reset @ 0x82378A80 | size: 0x30
 *
 * Restore only the fields written by the original. +0x30 is a distinct float,
 * not host byte offset 48 into this polymorphic object. Callback storage remains
 * untouched. Constants at 0x8202D108/10C/110 are 1.0f, 0.5f and 0.0f respectively.
 */
void pongScrnTransFreezeAndCrossFade::Reset() {
    m_finished = false;
    m_duration = 0.5f;
    m_elapsedTime = 0.0f;
    m_field30 = 1.0f;
    m_alpha = 0.0f;
}
