/**
 * clip_player.cpp - playback of single clips, and the global playback speed
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "clip_player.hpp"

#include <cstddef>
#include <cstring>

extern uint32_t g_cameraDataPtr;         // @ 0x8271A2EC  guest address of the game data block
extern void*    g_locomotionAnimInstance;  // @ 0x8271A378
extern float    lbl_825CAEB8[];          // @ 0x825CAEB8  frame timer; [2] is the step in seconds

namespace {

/** Attack, decay, hold, release curve. */
struct SpeedEnvelope {
    float m_level;        // +0x00  value while holding; negative turns the curve off
    float m_time;         // +0x04
    float m_attackRate;   // +0x08
    float m_decayRate;    // +0x0C
    float m_holdTime;     // +0x10
    float m_releaseRate;  // +0x14
    float m_overshoot;    // +0x18  peak as a multiple of m_level

    float Evaluate() const;
};

/** Playback speed settings at +0x68CEC of the game data block, in guest layout. */
struct PlaybackSpeed {
    float         m_speed;        // +0x00 (0x68CEC)
    int32_t       m_isScaled;     // +0x04 (0x68CF0)  the settings apply only when this is 1
    uint8_t       m_pad08[0x0A];  // +0x08
    uint8_t       m_skipCurve;    // +0x12 (0x68CFE)
    uint8_t       m_pad13[5];     // +0x13
    float         m_unk18;        // +0x18 (0x68D04)  extra factor, ignored when negative
    uint32_t      m_unk1C;        // +0x1C
    float         m_unk20;        // +0x20 (0x68D0C)  extra factor
    uint32_t      m_curves;       // +0x24 (0x68D10)  guest address; the count is at +4 there
    int32_t       m_curveIndex;   // +0x28 (0x68D14)
    uint8_t       m_pad2C[0x0C];  // +0x2C
    SpeedEnvelope m_envelope;     // +0x38 (0x68D24)
};
static_assert(offsetof(PlaybackSpeed, m_skipCurve) == 0x12, "PlaybackSpeed::m_skipCurve");
static_assert(offsetof(PlaybackSpeed, m_unk18) == 0x18, "PlaybackSpeed::m_unk18");
static_assert(offsetof(PlaybackSpeed, m_envelope) == 0x38, "PlaybackSpeed::m_envelope");

constexpr uint32_t kPlaybackSpeedOffset = 0x68CEC;

template <typename T>
const T* GuestPtr(uint32_t address) {
    return (const T*)(uintptr_t)address;
}

/** Value of the curve now, or 0 when it is off or over. */
float SpeedEnvelope::Evaluate() const {
    if (m_level < 0.0f) {
        return 0.0f;
    }
    const float peak = m_level * m_overshoot;
    const float attack = peak / m_attackRate;
    const float decay = (peak - m_level) / m_decayRate;
    if (m_time < attack) {
        return m_time * m_attackRate;
    }
    if (m_time < decay + attack) {
        return peak - (m_time - attack) * m_decayRate;
    }
    if (m_time < m_holdTime + decay + attack) {
        return m_level;
    }
    if (m_time < m_level / m_releaseRate + m_holdTime + decay + attack) {
        return m_level - (m_time - attack - decay - m_holdTime) * m_releaseRate;
    }
    return 0.0f;
}

}  // namespace

// ---------------------------------------------------------------------------
// ClipPlayer
// ---------------------------------------------------------------------------

/** ClipPlayer::GetWeight @ 0x820C1910 | size: 0x68. The player is the second argument; the first is unused. */
float ClipPlayer::GetWeight() const {
    float distance = m_phase;
    if (distance == 0.0f) {
        distance = 1.0f;
    }
    float ramp = m_fadeIn;
    if (distance >= 1.0f - m_fadeOut) {
        ramp = m_fadeOut;
        distance = 1.0f - distance;
    }
    if (distance >= ramp) {
        return 1.0f;
    }
    return distance <= 0.0f ? 0.0f : distance / ramp;
}

/** ClipPlayer::SampleAndAdvance @ 0x820C2858 | size: 0x54 */
float ClipPlayer::SampleAndAdvance(AnimFrame* frame) {
    AnimClip_Sample(m_clip, m_clip->m_duration * m_phase, frame, false, true);
    Advance();
    return m_phase;
}

/** ClipPlayer::Advance @ 0x820C28B0 | size: 0xD0 */
void ClipPlayer::Advance() {
    const PlaybackSpeed* settings = GuestPtr<PlaybackSpeed>(g_cameraDataPtr + kPlaybackSpeedOffset);
    const float scale = settings->m_isScaled == 1 ? util_CBD0(GuestPtr<void>(g_cameraDataPtr)) : 1.0f;
    const float duration = m_clip->m_duration;
    const float step = duration > 0.0f ? lbl_825CAEB8[2] / duration : 0.0f;

    m_phase += m_rate * step * scale;
    if (m_phase >= 1.0f) {
        m_phase = 0.0f;
    }
}

/**
 * util_CBD0 @ 0x821CCBD0 | size: 0x1A4
 *
 * While the curve runs, values up to one half blend from normal speed to
 * m_speed, and larger ones from m_speed down to zero.
 */
float util_CBD0(const void* gameData) {
    const PlaybackSpeed* settings = (const PlaybackSpeed*)((const uint8_t*)gameData + kPlaybackSpeedOffset);

    float speed = settings->m_speed;
    const bool hasCurve = !settings->m_skipCurve && settings->m_curves
        && *GuestPtr<uint16_t>(settings->m_curves + 4) > 0 && settings->m_curveIndex >= 0;
    if (hasCurve) {
        const float value = settings->m_envelope.Evaluate();
        if (value == 0.0f) {
            speed = 1.0f;
        } else if (value <= 0.5f) {
            speed = (speed - 1.0f) * value * 2.0f + 1.0f;
        } else {
            speed = (value - 0.5f) * -speed * 2.0f + speed;
        }
    }

    if (settings->m_unk18 >= 0.0f) {
        speed *= settings->m_unk18;
    }
    return settings->m_unk20 * speed;
}

// ---------------------------------------------------------------------------
// ClipStack
// ---------------------------------------------------------------------------

/** ClipStack::Clear @ 0x820DB9F0 | size: 0x70 */
void ClipStack::Clear() {
    for (int i = 0; i < 3; i++) {
        m_clips[i] = nullptr;
        m_weights[i] = 0.0f;
    }
    std::memset(m_unk30, 0, sizeof(m_unk30));
}

/** ClipStack::CountClips @ 0x820DBA60 | size: 0x3C */
int ClipStack::CountClips() const {
    int count = 0;
    for (const AnimClip* clip : m_clips) {
        if (clip) {
            count++;
        }
    }
    return count;
}

/** ClipStack::GetRelativeWeight @ 0x820DBB48 | size: 0xAC */
float ClipStack::GetRelativeWeight(int index) const {
    float sum = 0.0f;
    for (int i = 0; i <= index; i++) {
        sum += m_weights[i];
    }
    return sum == 0.0f ? 0.0f : m_weights[index] / sum;
}

// ---------------------------------------------------------------------------
// Current animation instance
// ---------------------------------------------------------------------------

/** SetCurrentAnimInstance @ 0x820C34E8 | size: 0x58 */
AnimInstanceRef* SetCurrentAnimInstance(AnimInstanceRef* instance) {
    AnimInstanceRef* previous = (AnimInstanceRef*)g_locomotionAnimInstance;
    g_locomotionAnimInstance = instance;
    if (instance) {
        instance->m_refCount++;
    }
    if (previous) {
        ReleaseAnimInstance(previous);
    }
    return previous;
}

/** ReleaseAnimInstance @ 0x820C36A8 | size: 0x58 */
int ReleaseAnimInstance(AnimInstanceRef* instance) {
    if (--instance->m_refCount == 0) {
        ((void (*)(void*, int))instance->m_vtable[0])(instance, 1);
        return 0;
    }
    return instance->m_refCount;
}
