/**
 * clip_player.cpp - playback of single clips, and the global playback speed
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "clip_player.hpp"

#include "game/network/net_io_bit_buffer.hpp"
#include "game/player/pong_player.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/animation/anim_player.hpp"

#include <cstddef>
#include <cstring>

extern "C" void nop_8240E6D0(const char* format, ...);  // @ 0x8240E6D0  debug output, empty in this build
extern uint32_t g_pReplayMgr;            // @ 0x8271A2EC  guest address of the game data block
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
    const PlaybackSpeed* settings = GuestPtr<PlaybackSpeed>(g_pReplayMgr + kPlaybackSpeedOffset);
    const float scale = settings->m_isScaled == 1 ? util_CBD0(GuestPtr<void>(g_pReplayMgr)) : 1.0f;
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

/** ClipStack::GetHeaviestClip @ 0x820DBAA0 | size: 0xA4 */
AnimClip* ClipStack::GetHeaviestClip() const {
    int best = -1;
    for (int i = 0; i < 3; i++) {
        if (m_clips[i] && (best < 0 || m_weights[i] > m_weights[best])) {
            best = i;
        }
    }
    return best >= 0 ? m_clips[best] : nullptr;
}

namespace {

/** 0 to 1; NaN becomes 0. */
float Saturate(float value) {
    const float raised = value >= 0.0f ? value : 0.0f;
    return raised - 1.0f >= 0.0f ? 1.0f : raised;
}

void WarnNoMover(const AnimClip* clip) {
    nop_8240E6D0("anim %s has no mover channels!", clip->m_name);
}

/** First clip with a weight above zero; the number of clips if there is none. */
int FirstWeightedClip(const ClipStack* clips) {
    const int count = clips->CountClips();
    int index = 0;
    while (index < count && !(clips->GetRelativeWeight(index) > 0.0f)) {
        index++;
    }
    return index;
}

}  // namespace

/** AnimFrame_SetToBlend @ 0x820DB860 | size: 0x12C */
AnimFrame* AnimFrame_SetToBlend(AnimFrame* target, float weight, const AnimFrame* a, const AnimFrame* b) {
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

/** ClipStack_GetMotion @ 0x820DBBF8 | size: 0x1F8 */
vec3* ClipStack_GetMotion(vec3* outMotion, const ClipStack* clips, float fromPhase, float toPhase) {
    outMotion->x = 0.0f;
    outMotion->y = 0.0f;
    outMotion->z = 0.0f;

    if (fromPhase > toPhase) {
        alignas(16) vec3 forward;
        const vec3& motion = *ClipStack_GetMotion(&forward, clips, toPhase, fromPhase);
        *outMotion = { 0.0f - motion.x, 0.0f - motion.y, 0.0f - motion.z, 0.0f - motion._pad };
        return outMotion;
    }

    const float step = toPhase - fromPhase;
    int index = FirstWeightedClip(clips);
    const AnimClip* clip = clips->m_clips[index];
    alignas(16) QuatPose motion = {};
    if (!AnimClip_GetMoverMotion(clip, clip->m_duration * toPhase, step * clip->m_duration, &motion)) {
        WarnNoMover(clip);
        return outMotion;
    }
    std::memcpy(outMotion, motion.m_translation, sizeof(*outMotion));

    for (index++; index < clips->CountClips(); index++) {
        const float weight = clips->GetRelativeWeight(index);
        if (!(weight > 0.0f)) {
            continue;
        }
        clip = clips->m_clips[index];
        if (!AnimClip_GetMoverMotion(clip, clip->m_duration * toPhase, clip->m_duration * step, &motion)) {
            WarnNoMover(clip);
            return outMotion;
        }
        float* out = &outMotion->x;
        for (int i = 0; i < 4; i++) {
            out[i] = (motion.m_translation[i] - out[i]) * weight + out[i];
        }
    }
    return outMotion;
}

/** ClipStack::Sample @ 0x820DBDF0 | size: 0x27C */
bool ClipStack::Sample(float fromPhase, float toPhase, AnimFrame* frame, AnimFrame* scratch) const {
    int index = FirstWeightedClip(this);
    const AnimClip* clip = m_clips[index];

    // The clips are sampled forwards; the movement is turned round at the end.
    const float difference = fromPhase - toPhase;
    const float later = difference >= 0.0f ? fromPhase : toPhase;
    const float earlier = difference >= 0.0f ? toPhase : fromPhase;
    const float time = clip->m_duration * later;
    const float step = time - clip->m_duration * earlier;

    if (!(clip->m_flags & AnimClip::kHasMover)) {
        WarnNoMover(clip);
        return false;
    }
    AnimClip_SampleWithMotion(clip, time, step, frame);

    // All further clips use the time of the first one, whatever their length.
    for (index++; index < CountClips(); index++) {
        const float weight = GetRelativeWeight(index);
        if (!(weight > 0.0f)) {
            continue;
        }
        clip = m_clips[index];
        if (!(clip->m_flags & AnimClip::kHasMover)) {
            WarnNoMover(clip);
            return false;
        }
        AnimClip_SampleWithMotion(clip, time, step, scratch);
        AnimFrame_SetToBlend(frame, weight, frame, scratch);
    }

    if (toPhase < fromPhase) {
        alignas(16) QuatPose pose = { { 0.0f, 0.0f, 0.0f, 1.0f }, {} };
        if (!AnimFrame_GetPose(frame, kAnimDofMoverTranslation, kAnimDofMoverRotation, 0, &pose)) {
            return false;
        }
        for (float& value : pose.m_translation) {
            value = 0.0f - value;
        }
        return AnimFrame_SetPose(frame, kAnimDofMoverTranslation, kAnimDofMoverRotation, 0, &pose);
    }
    return true;
}

/** ClipStack::WriteTo @ 0x820DC198 | size: 0xD4 */
void ClipStack::WriteTo(rage::netBitBuffer* buffer) const {
    buffer->AppendBytes(m_weights, sizeof(m_weights));
    for (const float* vector : m_unk30) {
        for (int i = 0; i < 3; i++) {
            buffer->AppendFloat(vector[i]);
        }
    }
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
