/**
 * anim_sequence.cpp - a short queue of clips played one after another
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "anim_sequence.hpp"

#include "rage/animation/anim_math.hpp"

#include <cstring>

extern uint32_t g_prngState[2];  // @ 0x825CA2C8  value, carry

namespace {

constexpr float kRandomScale = 1.0f / 8388608.0f;  // @ 0x82079E68
constexpr float kWorldUp[4] = {0.0f, 1.0f, 0.0f, 0.0f};  // @ 0x825CB7A0

/** Multiply-with-carry step; returns 23 random bits as a float. */
float NextRandomBits() {
    const uint64_t sum = (uint64_t)g_prngState[0] * 0x5CDCFAA7u + g_prngState[1];
    g_prngState[0] = (uint32_t)sum;
    g_prngState[1] = (uint32_t)(sum >> 32);
    return (float)((uint32_t)sum & 0x7FFFFF);
}

}  // namespace

/**
 * AnimSequence::StartEntry @ 0x82380268 | size: 0x258
 *
 * With no current entry the next one is started, unless the sequence is held
 * or has already been restarted m_restartLimit times.
 */
void AnimSequence::StartEntry(float* matrix) {
    if (!m_current) {
        if (!m_holdA && !m_holdB) {
            if (m_restartLimit != 0 && ++m_restartCount >= m_restartLimit) {
                m_state = kStopped;
                m_speed = 0.0f;
                m_unk14 = 0;
                m_time = 0.0f;
                return;
            }
            m_current = m_next;
            StartEntry(matrix);
            return;
        }
        m_time = 0.0f;
        m_unk14 = 0;
        return;
    }

    AnimSequenceEntry& entry = *m_current;
    if (entry.m_randomise) {
        const float range = entry.m_randomMax - entry.m_randomMin;
        m_randomValue = range * NextRandomBits() * kRandomScale + entry.m_randomMin;
        m_speed = NextRandomBits() * entry.m_speed * kRandomScale;
    } else {
        m_speed = entry.m_speed;
    }

    if (m_speed < 0.0f) {
        m_state = kStopped;
    } else if (m_speed == 0.0f) {
        m_state = kPaused;
    } else {
        m_state = kForward;
    }

    float* position = matrix + 12;
    if (entry.m_lookAtFlagA && entry.m_lookAtFlagB) {
        std::memcpy(position, entry.m_position, sizeof(entry.m_position));
        alignas(16) float direction[4];
        for (int i = 0; i < 4; i++) {
            direction[i] = entry.m_lookAt[i] - position[i];
        }
        Matrix_LookAlong(matrix, direction, kWorldUp);
    } else {
        Matrix_FromEulersXYZ(matrix, entry.m_eulers);
    }
    std::memcpy(position, entry.m_position, sizeof(entry.m_position));

    m_time = 0.0f;
    m_unk14 = 0;
}

/** AnimSequence::Advance @ 0x823804C0 | size: 0x80 */
void AnimSequence::Advance(float* matrix) {
    m_queueIndex++;
    m_queueCount--;
    if (m_queueIndex == 4) {
        m_queueIndex = 0;
    }
    m_current = m_queue[m_queueIndex];
    StartEntry(matrix);
    if (m_state == kStopped) {
        m_state = kPaused;
    }
}

/** AnimSequence::ApplyToSkeleton @ 0x82380540 | size: 0xD0 */
void AnimSequence::ApplyToSkeleton(AnimSkeleton* skeleton) const {
    if (skeleton) {
        AnimClip_Sample(m_current->m_clip, m_time, m_current->m_frame, false, true);
        AnimSkeleton_ApplyFrame(skeleton, m_current->m_frame);
        AnimSkeleton_CalcBoneMatrices(skeleton);
    }
}

/** LocomotionStateAnim_6380_g @ 0x82386380 | size: 0xA8 */
void LocomotionStateAnim_6380_g(AnimSkeletonOwner* owner, const AnimFrame* frame) {
    AnimSkeleton_ApplyFrame(owner->m_skeleton, frame);
    AnimSkeleton_CalcBoneMatrices(owner->m_skeleton);
}
