/**
 * rage_anim.cpp - degrees of freedom of an animation frame
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "anim_dof.hpp"

#include "anim_math.hpp"

#include <cmath>
#include <cstring>
#include <new>

namespace {

// Weights closer than this to 0 and 1 count as such.
constexpr float kMinWeight = 0.001f;    // @ 0x8202D168
constexpr float kMaxWeight = 0.999f;    // @ 0x82079C48
constexpr float kEpsilon = 1.0e-6f;     // @ 0x82079F30

void CopyLanes(float* out, const float* value) {
    std::memcpy(out, value, 4 * sizeof(float));
}

void LerpLanes(float* value, const float* target, float weight) {
    for (int lane = 0; lane < 4; lane++) {
        value[lane] += (target[lane] - value[lane]) * weight;
    }
}

float ClampWeight(float weight) {
    weight = weight >= 0.0f ? weight : 0.0f;  // also for a weight that is no number
    return weight >= 1.0f ? 1.0f : weight;
}

/** crAnimDofVector3_43D0_wrh @ 0x820C43D0 | size: 0xD0 */
void SampleVector(const AnimTrack* track, float time, float* out) {
    switch (track->GetFormat()) {
    case AnimTrack::kOneChannel:
        track->m_channels[0]->GetVector(time, out);
        break;
    case AnimTrack::kChannelPerLane:
        for (int lane = 0; lane < 3; lane++) {
            track->m_channels[lane]->GetFloat(time, &out[lane]);
        }
        break;
    }
}

/** phBoundCapsule_44A0_h @ 0x820C44A0 | size: 0x1E8. The project's name for it is wrong. */
void SampleQuaternion(const AnimTrack* track, float time, float* out) {
    switch (track->GetFormat()) {
    case AnimTrack::kOneChannel:
        track->m_channels[0]->GetQuaternion(time, out);
        break;
    case AnimTrack::kChannelPerLane:
        for (int lane = 0; lane < 4; lane++) {
            track->m_channels[lane]->GetFloat(time, &out[lane]);
        }
        Quat_Normalize(out);
        break;
    case AnimTrack::kChannelsWithoutW: {
        for (int lane = 0; lane < 3; lane++) {
            track->m_channels[lane]->GetFloat(time, &out[lane]);
        }
        const float lengthSquared = out[0] * out[0] + out[1] * out[1] + out[2] * out[2];
        if (lengthSquared > 1.0f) {
            const float scale = 1.0f / sqrtf(lengthSquared);
            out[3] = 0.0f;
            for (int lane = 0; lane < 3; lane++) {
                out[lane] *= scale;
            }
        } else {
            out[3] = sqrtf(1.0f - lengthSquared);
        }
        break;
    }
    }
}

/** Moves a rotation straight towards another one. The original has this inline, twice. */
void BlendQuaternion(float* value, const float* target, float weight) {
    const float dot =
        value[0] * target[0] + value[1] * target[1] + value[2] * target[2] + value[3] * target[3];
    if (dot < 0.0f) {
        for (int lane = 0; lane < 4; lane++) {
            value[lane] = -value[lane];
        }
    }
    LerpLanes(value, target, weight);
    Quat_Normalize(value);
}

}  // namespace

// ---------------------------------------------------------------------------
// AnimDof
// ---------------------------------------------------------------------------

/** AnimDof::GetVector @ 0x820C4688 | size: 0x3C */
const float* AnimDof::GetVector() const {
    static const float kZero[4] = {};  // @ 0x8271B100
    return kZero;
}

/** AnimDof::GetQuaternion @ 0x820C46C8 | size: 0x28. The original never fills it in, so w is 0 too. */
const float* AnimDof::GetQuaternion() const {
    static const float kZero[4] = {};  // @ 0x8271B0E0
    return kZero;
}

// ---------------------------------------------------------------------------
// AnimDofVector3
// ---------------------------------------------------------------------------

/** AnimDofVector3::RestoreInPlace @ 0x8224C7E0 | size: 0x18 [vtable slot 1] */
void AnimDofVector3::RestoreInPlace(const rage::ResourceMap& map) {
    new (this) AnimDofVector3(map);
}

/** AnimDofVector3::Clone @ 0x820C46F0 | size: 0xB0 */
AnimDof* AnimDofVector3::Clone() const {
    return new AnimDofVector3(*this);
}

/** AnimDofVector3::SampleTrack @ 0x820C47A0 | size: 0x10 */
void AnimDofVector3::SampleTrack(float time, const AnimTrack* track) {
    SampleVector(track, time, m_value);
}

/** AnimDofVector3::BlendToTrack @ 0x820C47B0 | size: 0xA0 */
void AnimDofVector3::BlendToTrack(float time, const AnimTrack* track, float weight) {
    if (!(weight > kMinWeight)) {
        return;
    }
    // Not set by the original when the format is unknown.
    float target[4] = {};
    SampleVector(track, time, target);
    if (weight < kMaxWeight) {
        LerpLanes(m_value, target, weight);
    } else {
        CopyLanes(m_value, target);
    }
}

/** AnimDofVector3::CopyFrom @ 0x820C4850 | size: 0x48 */
void AnimDofVector3::CopyFrom(const AnimDof* other) {
    CopyLanes(m_value, other->GetVector());
}

/** AnimDofVector3::BlendTo @ 0x820C4898 | size: 0xB0 */
void AnimDofVector3::BlendTo(const AnimDof* other, float weight) {
    if (!(weight > kMinWeight)) {
        return;
    }
    if (weight < kMaxWeight) {
        LerpLanes(m_value, other->GetVector(), weight);
    } else {
        CopyLanes(m_value, other->GetVector());
    }
}

/** AnimDofVector3::AddScaled @ 0x820C4948 | size: 0x84 */
void AnimDofVector3::AddScaled(const AnimDof* other, float scale) {
    if (scale * scale > kEpsilon) {
        const float* const value = other->GetVector();
        for (int lane = 0; lane < 4; lane++) {
            m_value[lane] += value[lane] * scale;
        }
    }
}

/** AnimDofVector3::ReplaceIfLarger @ 0x820C49D0 | size: 0x64 */
void AnimDofVector3::ReplaceIfLarger(const AnimDof* other, float limit) {
    const float lengthSquared =
        m_value[0] * m_value[0] + m_value[1] * m_value[1] + m_value[2] * m_value[2];
    if (lengthSquared > limit * limit) {
        CopyLanes(m_value, other->GetVector());
    }
}

/** AnimDofVector3::Scale @ 0x820C4A38 | size: 0x24 */
void AnimDofVector3::Scale(float scale) {
    for (float& lane : m_value) {
        lane *= scale;
    }
}

/** AnimDofVector3::MirrorX @ 0x820C4A60 | size: 0x18 */
void AnimDofVector3::MirrorX() {
    m_value[0] = -m_value[0];
}

/** AnimDofVector3::Swap @ 0x820C4A78 | size: 0x80 */
void AnimDofVector3::Swap(AnimDof* other) {
    float value[4];
    CopyLanes(value, other->GetVector());
    other->SetVector(m_value);
    CopyLanes(m_value, value);
}

/** AnimDofVector3::SetToIdentity @ 0x820C4AF8 | size: 0x18. The fourth lane is left alone. */
void AnimDofVector3::SetToIdentity() {
    m_value[0] = 0.0f;
    m_value[1] = 0.0f;
    m_value[2] = 0.0f;
}

/** AnimDofVector3::SetVector @ 0x820C4B10 | size: 0x10 */
void AnimDofVector3::SetVector(const float* value) {
    CopyLanes(m_value, value);
}

// ---------------------------------------------------------------------------
// AnimDofQuaternion
// ---------------------------------------------------------------------------

/** AnimDofQuaternion::RestoreInPlace @ 0x8224C7C8 | size: 0x18 [vtable slot 1] */
void AnimDofQuaternion::RestoreInPlace(const rage::ResourceMap& map) {
    new (this) AnimDofQuaternion(map);
}

/** AnimDofQuaternion::Clone @ 0x820C4B20 | size: 0xC8 */
AnimDof* AnimDofQuaternion::Clone() const {
    return new AnimDofQuaternion(*this);
}

/** AnimDofQuaternion::SampleTrack @ 0x820C4BF0 | size: 0x10 */
void AnimDofQuaternion::SampleTrack(float time, const AnimTrack* track) {
    SampleQuaternion(track, time, m_value);
}

/** AnimDofQuaternion::BlendToTrack @ 0x820C4C00 | size: 0x12C */
void AnimDofQuaternion::BlendToTrack(float time, const AnimTrack* track, float weight) {
    if (!(weight > kMinWeight)) {
        return;
    }
    // Not set by the original when the format is unknown.
    float target[4] = {};
    SampleQuaternion(track, time, target);
    if (weight < kMaxWeight) {
        BlendQuaternion(m_value, target, weight);
    } else {
        CopyLanes(m_value, target);
    }
}

/** AnimDofQuaternion::CopyFrom @ 0x820C4D30 | size: 0x50 */
void AnimDofQuaternion::CopyFrom(const AnimDof* other) {
    CopyLanes(m_value, other->GetQuaternion());
}

/** AnimDofQuaternion::BlendTo @ 0x820C4D80 | size: 0x144 */
void AnimDofQuaternion::BlendTo(const AnimDof* other, float weight) {
    if (!(weight > kMinWeight)) {
        return;
    }
    if (weight < kMaxWeight) {
        BlendQuaternion(m_value, other->GetQuaternion(), weight);
    } else {
        CopyLanes(m_value, other->GetQuaternion());
    }
}

/**
 * AnimDofQuaternion::AddScaled @ 0x820C4EC8 | size: 0x258
 *
 * Factors of about 1 and -1 take the other rotation or its inverse as it is.
 */
void AnimDofQuaternion::AddScaled(const AnimDof* other, float scale) {
    float turn[4];
    if ((scale - 1.0f) * (scale - 1.0f) < kEpsilon) {
        CopyLanes(turn, other->GetQuaternion());
    } else if ((scale + 1.0f) * (scale + 1.0f) < kEpsilon) {
        CopyLanes(turn, other->GetQuaternion());
        for (int lane = 0; lane < 3; lane++) {
            turn[lane] = -turn[lane];
        }
    } else if (scale * scale > kEpsilon) {
        CopyLanes(turn, other->GetQuaternion());
        if (scale < 0.0f) {
            for (int lane = 0; lane < 3; lane++) {
                turn[lane] = -turn[lane];
            }
            scale = -scale;
        }
        Quat_ScaleAngle(turn, scale);
    } else {
        return;
    }

    float value[4];
    Quat_Multiply(value, m_value, turn);
    CopyLanes(m_value, value);
}

/** AnimDofQuaternion::ReplaceIfLarger @ 0x820C5120 | size: 0x7C */
void AnimDofQuaternion::ReplaceIfLarger(const AnimDof* other, float limit) {
    const float angle = Quat_GetAngle(m_value);
    if (angle * angle > limit * limit) {
        CopyLanes(m_value, other->GetQuaternion());
    }
}

/** AnimDofQuaternion::Scale @ 0x820C51A0 | size: 0x8 */
void AnimDofQuaternion::Scale(float scale) {
    Quat_ScaleAngle(m_value, scale);
}

/** AnimDofQuaternion::MirrorX @ 0x820C51A8 | size: 0x78 */
void AnimDofQuaternion::MirrorX() {
    float matrix[16];
    float eulers[4];
    Quat_ToMatrix(matrix, m_value);
    Matrix_GetEulersXYZ(matrix, eulers);
    eulers[1] = -eulers[1];
    eulers[2] = -eulers[2];
    Matrix_FromEulersXYZ(matrix, eulers);
    Quat_FromMatrix(m_value, matrix);
}

/** AnimDofQuaternion::Swap @ 0x820C5220 | size: 0x90 */
void AnimDofQuaternion::Swap(AnimDof* other) {
    float value[4];
    CopyLanes(value, other->GetQuaternion());
    other->SetQuaternion(m_value);
    CopyLanes(m_value, value);
}

/** AnimDofQuaternion::SetToIdentity @ 0x820C52B0 | size: 0x24 */
void AnimDofQuaternion::SetToIdentity() {
    m_value[0] = 0.0f;
    m_value[1] = 0.0f;
    m_value[2] = 0.0f;
    m_value[3] = 1.0f;
}

/** AnimDofQuaternion::SetQuaternion @ 0x820C52D8 | size: 0x18 */
void AnimDofQuaternion::SetQuaternion(const float* value) {
    CopyLanes(m_value, value);
}

// ---------------------------------------------------------------------------
// AnimDofFloat
// ---------------------------------------------------------------------------

/** AnimDofFloat::RestoreInPlace @ 0x8224C7F8 | size: 0x18 [vtable slot 1] */
void AnimDofFloat::RestoreInPlace(const rage::ResourceMap& map) {
    new (this) AnimDofFloat(map);
}

/** AnimDofFloat::Clone @ 0x8216EA78 | size: 0xA8 */
AnimDof* AnimDofFloat::Clone() const {
    return new AnimDofFloat(*this);
}

/** AnimDofFloat::SampleTrack @ 0x8216EB28 | size: 0x30 */
void AnimDofFloat::SampleTrack(float time, const AnimTrack* track) {
    if (track->GetFormat() == AnimTrack::kOneChannel) {
        track->m_channels[0]->GetFloat(time, &m_value);
    }
}

/** AnimDofFloat::BlendToTrack @ 0x8216EB58 | size: 0x94 */
void AnimDofFloat::BlendToTrack(float time, const AnimTrack* track, float weight) {
    // Not set by the original when the format is unknown.
    float target = 0.0f;
    if (track->GetFormat() == AnimTrack::kOneChannel) {
        track->m_channels[0]->GetFloat(time, &target);
    }
    m_value += (target - m_value) * ClampWeight(weight);
}

/** AnimDofFloat::CopyFrom @ 0x8216EBF0 | size: 0x40 */
void AnimDofFloat::CopyFrom(const AnimDof* other) {
    m_value = other->GetFloat();
}

/** AnimDofFloat::BlendTo @ 0x8216EC30 | size: 0x74 */
void AnimDofFloat::BlendTo(const AnimDof* other, float weight) {
    m_value += (other->GetFloat() - m_value) * ClampWeight(weight);
}

/** AnimDofFloat::AddScaled @ 0x8216ECA8 | size: 0x54 */
void AnimDofFloat::AddScaled(const AnimDof* other, float scale) {
    m_value += other->GetFloat() * scale;
}

/** AnimDofFloat::ReplaceIfLarger @ 0x8216ED00 | size: 0x7C */
void AnimDofFloat::ReplaceIfLarger(const AnimDof* other, float limit) {
    const float value = other->GetFloat();
    if (value * value > limit * limit) {
        m_value = other->GetFloat();
    }
}

/** AnimDofFloat::Swap @ 0x8216ED90 | size: 0x70 */
void AnimDofFloat::Swap(AnimDof* other) {
    const float value = other->GetFloat();
    other->SetFloat(m_value);
    m_value = value;
}
