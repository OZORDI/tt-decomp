/**
 * registered_root.cpp - keeps the roots of several clips together while they are blended
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "registered_root.hpp"

#include "anim_frame.hpp"
#include "anim_math.hpp"
#include "motion_clip.hpp"
#include "rage/debug_log.h"

#include <cmath>
#include <cstring>

extern void ph_BuildRotationMatrixY(void* matrix, float angle);  // @ 0x820C3F98

namespace rage {

namespace {

constexpr float kDegreesPerRadian = 57.2957764f;
constexpr float kRadiansPerDegree = 0.0174532924f;

const mfMatrix kIdentity = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0}};

/** The average of two directions in degrees, the short way round. @ 0x82233210 | size: 0x100 */
float AverageDegrees(float a, float weightA, float b, float weightB) {
    float distance = std::fabs(b - a);
    while (std::fabs(b + 360.0f - a) < distance) {
        b += 360.0f;
        distance = std::fabs(b - a);
    }
    while (std::fabs(b - 360.0f - a) < distance) {
        b -= 360.0f;
        distance = std::fabs(b - a);
    }
    const float weight = weightA + weightB;
    if (weight == 0.0f) {
        return a;
    }
    if (distance > 180.0f) {
        rage_DebugLog("d: %f\n", distance);
    }
    return (a * weightA + b * weightB) / weight;
}

/** The weighted average. The weights should be 1 together. @ 0x82233310 | size: 0x100 */
mfRootSample AverageSamples(const std::vector<mfRootSample>& samples, const std::vector<float>& weights) {
    float heading = 0.0f;
    float weightSum = 0.0f;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    for (size_t i = 0; i < weights.size(); ++i) {
        const mfRootSample& sample = samples[i];
        heading = AverageDegrees(heading, weightSum, sample.m_heading * kDegreesPerRadian, weights[i]);
        weightSum += weights[i];
        x += sample.m_position[0] * weights[i];
        y += sample.m_position[1] * weights[i];
        z += sample.m_position[2] * weights[i];
    }
    mfRootSample average;
    average.m_position[0] = x;
    average.m_position[1] = y;
    average.m_position[2] = z;
    average.m_heading = heading * kRadiansPerDegree;
    return average;
}

mfMatrix MakeRootMatrix(const mfRootSample& sample) {
    mfMatrix matrix;
    ph_BuildRotationMatrixY(matrix, sample.m_heading);
    std::memcpy(&matrix[12], sample.m_position, sizeof(sample.m_position));
    return matrix;
}

/** Written into the matrix itself, from a copy of it. */
mfMatrix Inverted(mfMatrix matrix) {
    const mfMatrix copy = matrix;
    Matrix_Invert(matrix, copy);
    return matrix;
}

/** The offset of one clip. */
mfMatrix GetOffsetMatrix(const mfRootOffsets& offsets, int clip) {
    mfRootSample sample;
    sample.m_heading = offsets[3 * clip];
    sample.m_position[0] = offsets[3 * clip + 1];
    sample.m_position[1] = 0.0f;
    sample.m_position[2] = offsets[3 * clip + 2];
    sample.m_position[3] = 0.0f;
    return MakeRootMatrix(sample);
}

/**
 * The alignment for new offsets under which the clips stay on average where
 * they are. @ 0x82233410 | size: 0x1E0
 */
mfMatrix CarryAlignment(const std::vector<float>& weights, const mfRootOffsets& oldOffsets,
                        const mfRootOffsets& newOffsets, const float* alignment) {
    std::vector<mfRootSample> samples;
    for (size_t i = 0; i < weights.size(); ++i) {
        const mfMatrix oldOffset = GetOffsetMatrix(oldOffsets, (int)i);
        mfMatrix matrix = Inverted(GetOffsetMatrix(newOffsets, (int)i));
        Matrix_PostMultiply(matrix, const_cast<float*>(&oldOffset.m_values[0]));
        Matrix_PostMultiply(matrix, const_cast<float*>(alignment));
        mfRootSample sample;
        sample.Set(matrix);
        samples.push_back(sample);  // @ 0x82234190
    }
    return MakeRootMatrix(AverageSamples(samples, weights));
}

}  // namespace

/** mfRegisteredRoot::mfRegisteredRoot @ 0x82233A40 | size: 0xF8 */
mfRegisteredRoot::mfRegisteredRoot(mfRegistrationCurveData* curve, std::vector<mfMotionClipRAGE*>* clips)
    : m_realignment(0.025f),  // from a writable global @ 0x825C8144
      m_curve(curve), m_clips(clips) {
    m_alignment.SetIdentity();
    m_frames.resize(clips->size(), 0.0f);
}

/** mfRegisteredRoot::Align @ 0x82233970 | size: 0xD0 */
void mfRegisteredRoot::Align(const float* from, const float* to) {
    mfMatrix inverse;
    std::memcpy(inverse, from, sizeof(inverse));
    Matrix_InvertInPlace(inverse);
    mfMatrix movement;
    Matrix_Multiply(movement, inverse, const_cast<float*>(to));
    m_alignment = Matrix_FlattenY(movement);
}

/** mfRegisteredRoot::GetTime @ 0x82233B38 | size: 0x128 */
float mfRegisteredRoot::GetTime(float u, float step, const std::vector<float>& weights) const {
    std::vector<float> clipWeights = weights;
    NormalizeWeights(clipWeights);
    const mfClipFrames first = m_curve->GetFrames(u);
    const mfClipFrames last = m_curve->GetFrames(u + step);

    float time = 0.0f;
    for (size_t i = 0; i < clipWeights.size(); ++i) {
        if (clipWeights[i] < kMinClipWeight) {
            continue;
        }
        const float secondsPerFrame = 1.0f / (float)(*m_clips)[i]->m_frameRate;
        time += (last[(int)i] * secondsPerFrame - first[(int)i] * secondsPerFrame) * clipWeights[i];
    }
    return time;
}

/** mfRegisteredRoot::UpdateFrames @ 0x82233C60 | size: 0x90 */
const std::vector<float>& mfRegisteredRoot::UpdateFrames(float u) {
    const mfClipFrames frames = m_curve->GetFrames(u);
    for (int i = 0; i < (int)m_frames.size(); ++i) {
        m_frames[i] = frames[i];
    }
    return m_frames;
}

/** mfRegisteredRoot::GetRoot @ 0x82233CF0 | size: 0x4A0 */
mfMatrix mfRegisteredRoot::GetRoot(float u, const std::vector<float>& weights) const {
    const mfClipFrames frameNumbers = m_curve->GetFrames(u);
    const mfRootOffsets offsets = m_curve->GetRootOffsets(u);

    // Frames that only have the two dofs of the mover.
    const uint8_t types[2] = {kAnimDofMoverRotation, kAnimDofMoverTranslation};
    const uint16_t ids[2] = {0, 0};
    const uint8_t kinds[2] = {kAnimDofQuaternion, kAnimDofVector};
    std::vector<crAnimFrame*> frames(m_clips->size());
    std::vector<crAnimFrame> storage(m_clips->size(), crAnimFrame());
    for (int i = 0; i < (int)m_clips->size(); ++i) {
        const mfMotionClipRAGE* clip = (*m_clips)[i];
        const bool hasMover = (clip->m_animation->m_flags & crAnimation::kHasMover) != 0;
        mfMatrix root = hasMover ? clip->GetMoverMatrix(frameNumbers[i]) : clip->GetRootMatrix(frameNumbers[i]);
        mfMatrix offset = GetOffsetMatrix(offsets, i);
        Matrix_PostMultiply(offset, const_cast<float*>(m_alignment.m_values));
        Matrix_PostMultiply(root, offset);

        crAnimFrame* frame = &storage[i];
        AnimFrame_InitPair(frame, 2, types, ids, kinds);
        frames[i] = frame;
        AnimFrame_SetMoverMatrix(frame, root, false);
    }

    mfMatrix mover;
    {
        crAnimFrame blended;
        AnimFrame_InitPair(&blended, 2, types, ids, kinds);
        BlendFrames(weights, frames, &blended);
        AnimFrame_GetMoverMatrix(mover, &blended);
    }
    for (crAnimFrame& frame : storage) {
        AnimFrame_Clear(&frame);
    }
    return mfMatrix(mover);
}

/** mfRegisteredRoot::Update @ 0x822335F0 | size: 0x380 */
void mfRegisteredRoot::Update(const mfRootOffsets& offsets, const std::vector<float>& weights,
                              const std::vector<crAnimFrame*>& frames) {
    m_alignment = CarryAlignment(weights, m_offsets, offsets, m_alignment);

    // Turn a little towards the average direction that the offsets take away.
    std::vector<mfRootSample> samples;
    for (size_t i = 0; i < weights.size(); ++i) {
        const mfMatrix inverse = Inverted(GetOffsetMatrix(offsets, (int)i));
        mfRootSample sample;
        sample.Set(inverse);
        samples.push_back(sample);
    }
    float rotation[4];
    Quat_FromMatrix(rotation, m_alignment);
    const mfMatrix target = MakeRootMatrix(AverageSamples(samples, weights));
    float targetRotation[4];
    Quat_FromMatrix(targetRotation, target);
    const float dot = rotation[1] * targetRotation[1] + rotation[2] * targetRotation[2] +
                      rotation[3] * targetRotation[3] + rotation[0] * targetRotation[0];
    if (dot < 0.0f) {
        for (float& lane : targetRotation) {
            lane = -lane;
        }
    }
    Quat_SlerpInPlace(rotation, m_realignment, targetRotation);
    Quat_ToMatrix(m_alignment, rotation);

    m_offsets = offsets;
    for (size_t i = 0; i < weights.size(); ++i) {
        if (!(weights[i] > kMinClipWeight)) {
            continue;
        }
        mfMatrix offset = GetOffsetMatrix(offsets, (int)i);
        Matrix_PostMultiply(offset, m_alignment);
        mfMatrix root;
        AnimFrame_GetMatrix(frames[i], kAnimDofTranslation, kAnimDofRotation, 0, root);
        Matrix_PostMultiply(root, offset);
        AnimFrame_SetMatrix(frames[i], root);
    }
}

/** BlendFrames @ 0x822E0898 | size: 0x108 */
void BlendFrames(const std::vector<float>& weights, const std::vector<crAnimFrame*>& frames, crAnimFrame* out) {
    float sum = 0.0f;
    for (size_t i = 0; i < weights.size(); ++i) {
        const float weight = weights[i];
        if (weight <= kMinClipWeight) {
            continue;
        }
        if (sum > kMinClipWeight) {
            double share = weight / (weight + sum);
            share = share >= 0.0 ? share : 0.0;
            share = share - 1.0 >= 0.0 ? 1.0 : share;
            AnimFrame_Blend(out, frames[i], nullptr, nullptr, nullptr, (float)share, AnimDof_BlendCallback, 0);
        } else {
            AnimFrame_Blend(out, frames[i], nullptr, nullptr, nullptr, 0.0f, AnimDof_CopyCallback, 0);
        }
        sum += weights[i];
    }
}

}  // namespace rage
