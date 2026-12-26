/**
 * clip_player.cpp - playback of single clips, and the global playback speed
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "clip_player.hpp"

#include <cmath>

#include "rage/animation/anim_player.hpp"
#include "rage/math/rounded_product.hpp"
#include "game/camera/replay_data.hpp"
#include "rage/time_manager.hpp"

// ---------------------------------------------------------------------------
// ClipPlayer
// ---------------------------------------------------------------------------

/** ClipPlayer::SampleAndAdvance @ 0x820C2858 | size: 0x54 */
float ClipPlayer::SampleAndAdvance(crAnimFrame* frame) {
    AnimClip_Sample(m_clip, m_clip->m_duration * m_phase, frame, false, true);
    Advance();
    return m_phase;
}

/** ClipPlayer::Advance @ 0x820C28B0 | size: 0xD0 */
void ClipPlayer::Advance() {
    const float scale = g_pReplayMgr->m_state == gdReplayMgr::kPlaying ? gdReplayMgr_GetPlaybackSpeed(g_pReplayMgr) : 1.0f;
    const float duration = m_clip->m_duration;
    const float step = duration > 0.0f ? g_timeManager.m_frameTime / duration : 0.0f;

    m_phase += m_rate * step * scale;
    if (m_phase >= 1.0f) {
        m_phase = 0.0f;
    }
}

float replaySpeedEnvelope::Evaluate() const {
    if (m_level < 0.0f) {
        return 0.0f;
    }
    const float peak = rage::RoundedProduct(m_level, m_overshoot);
    const float attack = peak / m_attackRate;
    const float decay = (peak - m_level) / m_decayRate;
    if (m_time < attack) {
        return m_time * m_attackRate;
    }
    if (m_time < decay + attack) {
        // Here the original joins the product of the peak with the difference. The compiler does not, it has the peak already.
        return std::fma(m_level, m_overshoot, -rage::RoundedProduct(m_time - attack, m_decayRate));
    }
    if (m_time < m_holdTime + decay + attack) {
        return m_level;
    }
    if (m_time < m_level / m_releaseRate + m_holdTime + decay + attack) {
        return m_level - (m_time - attack - decay - m_holdTime) * m_releaseRate;
    }
    return 0.0f;
}

/**
 * gdReplayMgr_GetPlaybackSpeed @ 0x821CCBD0 | size: 0x1A4
 *
 * While the curve runs, values up to one half blend from normal speed to
 * m_speed, and larger ones from m_speed down to zero.
 */
float gdReplayMgr_GetPlaybackSpeed(const gdReplayMgr* replay) {
    float speed = replay->m_speed;
    if (replay->HasSegments() && replay->m_segment >= 0) {
        const float value = replay->m_envelope.Evaluate();
        if (value == 0.0f) {
            speed = 1.0f;
        } else if (value <= 0.5f) {
            speed = (speed - 1.0f) * value * 2.0f + 1.0f;
        } else {
            speed = (value - 0.5f) * -speed * 2.0f + speed;
        }
    }

    if (replay->m_speedFactor >= 0.0f) {
        speed *= replay->m_speedFactor;
    }
    return replay->m_currentSpeed * speed;
}

// ---------------------------------------------------------------------------
// Blending
// ---------------------------------------------------------------------------

namespace {

/** 0 to 1; NaN becomes 0. */
float Saturate(float value) {
    const float raised = value >= 0.0f ? value : 0.0f;
    return raised - 1.0f >= 0.0f ? 1.0f : raised;
}

}  // namespace

/** AnimFrame_SetToBlend @ 0x820DB860 | size: 0x12C */
crAnimFrame* AnimFrame_SetToBlend(crAnimFrame* target, float weight, const crAnimFrame* a, const crAnimFrame* b) {
    if (a == target) {
        AnimFrame_Blend(target, b, nullptr, nullptr, nullptr, Saturate(weight), AnimDof_BlendCallback, 0);
    } else if (b == target) {
        AnimFrame_Blend(target, a, nullptr, nullptr, nullptr, Saturate(1.0f - weight), AnimDof_BlendCallback, 0);
    } else {
        AnimFrame_Blend(target, a, nullptr, nullptr, nullptr, 0.0f, AnimDof_CopyCallback, 0);
        AnimFrame_Blend(target, b, nullptr, nullptr, nullptr, Saturate(weight), AnimDof_BlendCallback, 0);
    }
    return target;
}
