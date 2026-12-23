/**
 * locomotion_state_mf.cpp - LocomotionStateMf, movement blended from clips for many directions
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * "mf" is Rockstar's short name for the framework in rage/animation/motion_clip.hpp
 * and registered_playback.hpp. The game has no code that creates one of these
 * states: they come out of a resource. Load, which reads the text form, is
 * still there.
 */

#include "locomotion_controller.hpp"
#include "locomotion_state_internal.hpp"

#include "rage/animation/anim_math.hpp"
#include "rage/animation/motion_clip.hpp"
#include "rage/animation/motion_clip_factory.hpp"
#include "rage/animation/registered_playback.hpp"
#include "rage/fiAsciiTokenizer.hpp"
#include "rage/fiStreamBuf.h"
#include "rage/io/fiSerialize.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

struct phMat44;
extern void Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right);  // @ 0x820C3BC8

struct fiAssetManager;
extern fiAssetManager g_assetManager;  // @ 0x825D0080
extern "C" void* fiStreamBuf_OpenAll(void* assetManager, const char* name, const char* extension, int unknown,
                                     int unknown2);  // @ 0x822E3040

namespace {

constexpr int   kMaxClips          = rage::kMaxRegisteredClips;
constexpr float kMinWeight         = rage::kMinClipWeight;
constexpr float kPi                = 3.14159274f;
constexpr float kHalfPi            = 1.57079637f;
constexpr float kQuarterPi         = 0.785398185f;
constexpr float kPerHalfPi         = 0.636619747f;
constexpr float kPerQuarterPi      = 1.27323949f;
constexpr float kFullCircle        = 6.28316784f;  // as in the original
constexpr float kRadiansPerDegree  = 0.0174532924f;
constexpr float kDegreesPerRadian  = 57.2957764f;
constexpr float kTuningFrameTime   = 1.0f / 60.0f;
constexpr int   kFullCircleClips   = 8;
constexpr int   kClipSetCount[5]   = {0, 1, 3, 2, 6};  // for each Pattern
constexpr int   kMaxClipSets       = 6;
constexpr float kMagnitudeDropRate = 2.0f;  // per second, while a limit applies

float ClampHeading(float heading, float limit) {
    heading = heading >= -limit ? heading : -limit;
    return heading >= limit ? limit : heading;
}

int ClampIndex(int index, int last) {
    return index < 0 ? 0 : index > last ? last : index;
}

bool ReadDirection(rage::fiAsciiTokenizer* tokenizer, int32_t* direction) {
    if (MatchToken(tokenizer, "left")) {
        *direction = LocomotionStateMf::kLeft;
    } else if (MatchToken(tokenizer, "right")) {
        *direction = LocomotionStateMf::kRight;
    } else {
        return false;
    }
    return true;
}

/** Distance from start to end over the time that takes. */
float GetClipSpeed(const AnimClip* animation) {
    const float* d = animation->m_displacement.m_lanes;
    const float lengthSquared = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
    const float length = lengthSquared > 0.0f ? std::sqrt(lengthSquared) : 0.0f;
    return length / animation->m_duration;
}

}  // namespace

void LocomotionClips::Add(int count) {
    const int newCount = (int)m_clips.size() + count;
    if (!m_isUnlimited && newCount > kMaxClips) {
        nop_8240E6D0("currently not more than %d motions can be registered", kMaxClips);
        return;
    }
    m_clips.resize((size_t)newCount, nullptr);
}

/** LocomotionStateMf::~LocomotionStateMf @ 0x820E1310 | size: 0x90 */
LocomotionStateMf::~LocomotionStateMf() {
    LocomotionStateMf::ClearClips();
}

/** LocomotionStateMf::Start @ 0x820E1570 | size: 0x68 [vtable slot 1] */
void LocomotionStateMf::Start(const float* world) {
    Stop();
    PlaceMover(world ? world : m_owner->m_matrix);
}

/** LocomotionStateMf::ClearClips @ 0x820E15D8 | size: 0xE8 [vtable slot 2]. The original keeps the clips and the pointers. */
void LocomotionStateMf::ClearClips() {
    m_blendFrom = nullptr;
    delete m_curve;
    m_curve = nullptr;
    delete m_clips;
    m_clips = nullptr;
    delete m_playback;
    m_playback = nullptr;
    delete m_weights;
    m_weights = nullptr;
    m_limits.Reset();
}

/** LocomotionStateMf::Load @ 0x820E16C0 | size: 0xA60 [vtable slot 3] */
bool LocomotionStateMf::Load(rage::fiAsciiTokenizer* tokenizer) {
    if (!LocomotionState::Load(tokenizer)) {
        return false;
    }

    int clipCount = 0;
    if (MatchToken(tokenizer, "numclips")) {
        clipCount = tokenizer->GetInt();
    }
    if (clipCount <= 0) {
        nop_8240E6D0("LocomotionStateMf::Load - invalid number of clips '%d'", clipCount);
        return false;
    }
    m_clips = new LocomotionClips;
    if (m_looping) {
        m_clipSpeeds.Resize(clipCount);
    }
    m_clips->Add(clipCount);

    char name[256];
    for (int i = 0; i < clipCount; i++) {
        char token[256];
        std::snprintf(token, sizeof(token), "clip%d", i);
        if (!MatchToken(tokenizer, token)) {
            nop_8240E6D0("LocomotionStateMf::Load - failed to find clip '%d'", i);
            return false;
        }
        ReadName(tokenizer, name);
        AnimClip* animation = m_owner->m_controller->FindClip(name);
        if (animation == nullptr) {
            nop_8240E6D0("LocomotionStateMf::Load - failed to load anim for clip '%d' file '%s", i, name);
            return false;
        }

        rage::mfMotionClipFactory* factory = rage::mfMotionClipFactory_Get();
        rage::mfMotionClipRAGE* clip = new rage::mfMotionClipRAGE(factory->m_nextClipId++);
        if (!clip->Init(animation, static_cast<rage::mfHierarchyRAGE*>(factory->m_hierarchy), factory->m_frameRate,
                        0)) {
            nop_8240E6D0("LocomotionStateMf::Load - failed to create clip '%d' file '%s", i, name);
            return false;
        }
        m_clips->m_clips[i] = clip;
        if (m_looping) {
            m_clipSpeeds[i] = GetClipSpeed(animation);
        }
    }

    if (!MatchToken(tokenizer, "registrationcurve")) {
        nop_8240E6D0("LocomotionStateMf::Load - missing registration curve");
        return false;
    }
    ReadName(tokenizer, name);
    m_curve = new rage::mfRegistrationCurveData;
    char path[256 + 8];
    std::snprintf(path, sizeof(path), "..\\mf\\%s", name);
    void* stream = fiStreamBuf_OpenAll(&g_assetManager, path, "", 0, 1);
    if (stream == nullptr) {
        return false;
    }
    rage::fiSerialize serialize(static_cast<fiStreamBuf*>(stream), 1, 0);
    m_curve->Serialize(serialize);
    const bool isLoaded = !serialize.HasFailed();
    fiStreamBuf_Close(static_cast<fiStreamBuf*>(stream));
    if (!isLoaded) {
        return false;
    }

    m_weights = new std::vector<float>;
    m_weights->resize((size_t)clipCount, 0.0f);     // @ 0x820E7298, with 0x820E7740, 0x820E7838 and 0x822331A8
    m_playback = new rage::mfRegisteredPlayback(m_curve, &m_clips->m_clips);
    m_playback->m_isLooping = m_looping;

    for (;;) {
        if (MatchToken(tokenizer, "pattern")) {
            if (MatchToken(tokenizer, "heading")) {
                m_pattern = kHeading;
            } else if (MatchToken(tokenizer, "headingapproach")) {
                m_pattern = kHeadingApproach;
            } else if (MatchToken(tokenizer, "headingmagnitude")) {
                m_pattern = kHeadingMagnitude;
            } else if (MatchToken(tokenizer, "headingapproachmagnitude")) {
                m_pattern = kHeadingApproachMagnitude;
            } else {
                nop_8240E6D0("LocomotionStateMf::Load - unknown pattern type");
                return false;
            }
        } else if (MatchToken(tokenizer, "direction")) {
            if (!ReadDirection(tokenizer, &m_direction)) {
                nop_8240E6D0("LocomotionStateMf::Load - unknown direction type");
                return false;
            }
        } else if (MatchToken(tokenizer, "approachdirection")) {
            if (!ReadDirection(tokenizer, &m_approachDirection)) {
                nop_8240E6D0("LocomotionStateMf::Load - unknown/unexpected approach direction type");
                return false;
            }
        } else if (MatchToken(tokenizer, "numlimits")) {
            const int limitCount = tokenizer->GetInt();
            if (limitCount < 2) {
                nop_8240E6D0("LocomotionStateMf::Load - bad number of limits %d", limitCount);
                return false;
            }
            m_limits.Resize(limitCount);
            for (int i = 0; i < limitCount; i++) {
                std::snprintf(name, sizeof(name), "limit%d", i);
                if (!MatchToken(tokenizer, name)) {
                    nop_8240E6D0("LocomotionStateMf::Load - missing limit [%d]", i);
                    return false;
                }
                Limit& limit = m_limits[i];
                limit.m_heading = tokenizer->GetFloat() * kRadiansPerDegree;
                limit.m_magnitude = tokenizer->GetFloat();
                if (limit.m_magnitude > 1.0f) {
                    nop_8240E6D0("LocomotionStateMf::Load - bad limit magnitude [%d] %f", i, limit.m_magnitude);
                    return false;
                }
                if (std::fabs(limit.m_heading) > kFullCircle ||
                    (i > 0 && limit.m_heading <= m_limits[i - 1].m_heading)) {
                    nop_8240E6D0("LocomotionStateMf::Load - bad / non sequential limit heading [%d] %f", i,
                                 limit.m_heading * kDegreesPerRadian);
                    return false;
                }
            }
        } else if (MatchToken(tokenizer, "realignment")) {
            m_realignment = tokenizer->GetFloat();
            if (m_realignment < 0.0f || m_realignment > 1.0f) {
                nop_8240E6D0("LocomotionStateMf::Load - bad realignment value %f", m_realignment);
                return false;
            }
        } else {
            return true;
        }
        m_playback->m_registeredRoot->m_realignment = m_realignment;
    }
}

/** LocomotionStateMf::Update @ 0x820E2120 | size: 0xF8 [vtable slot 4] */
void LocomotionStateMf::Update(float timeStep) {
    LocomotionState::Update(timeStep);

    const float frameTime = m_owner->m_controller->GetFrameTime();
    float realignment = m_realignment;
    if (std::fabs(frameTime - kTuningFrameTime) > 1e-4f) {
        realignment = (float)std::pow((double)realignment, (double)(kTuningFrameTime / frameTime));
    }
    m_playback->m_registeredRoot->m_realignment = realignment;

    const float step = m_rateScale * m_speedup * timeStep;
    if (step > 0.0f) {
        m_playback->Update(step, *m_weights);
    }

    if (m_blendFrom && !m_earlyRoot) {
        alignas(16) float root[16];
        m_blendFrom->GetRootMatrix(root);
        PlaceMover(root);
    }
}

/** LocomotionStateMf::Evaluate @ 0x820E2218 | size: 0x190 [vtable slot 7] */
bool LocomotionStateMf::Evaluate(AnimFrame* frame) {
    AnimFrame_Blend(frame, m_playback->m_frame, nullptr, nullptr, nullptr, 0.0f, AnimDof_CopyCallback, 0);
    ApplyOverlay(frame);
    if (m_blendFrom) {
        BlendOutgoingPose(frame);
    }
    return true;
}

/**
 * LocomotionStateMf::BlendFrom @ 0x820E23A8 | size: 0x1F0 [vtable slot 6]
 *
 * A positive phase is where the motion starts. A negative one is an offset
 * from the progress of the old state.
 */
void LocomotionStateMf::BlendFrom(LocomotionState* from, float duration, float phase) {
    LocomotionState::BlendFrom(from, duration, phase);
    m_playback->Reset();

    if (phase == 0.0f) {
        alignas(16) float root[16];
        m_blendFrom->GetRootMatrix(root);
        PlaceMover(root);
        return;
    }

    float u = 0.0f;
    if (phase < 0.0f) {
        const float progress = (float)std::fmod((double)(m_blendFrom->GetProgress() - phase), 1.0);
        for (int i = 0; i < (int)m_weights->size(); i++) {
            const float weight = (*m_weights)[i];
            if (weight <= kMinWeight) {
                continue;
            }
            const rage::mfMotionClipRAGE* clip = m_clips->m_clips[i];
            const int frameCount = clip->m_lastFrame - clip->m_firstFrame + 1;
            const float lastFrame = (float)frameCount - 1.0f + (float)clip->m_firstFrame;
            u += weight * m_curve->FindU(lastFrame * progress, i);
        }
    } else {
        u = phase;
    }
    m_playback->SetPosition(m_blendFromMatrix, *m_weights, u);
    m_playback->Evaluate(*m_weights);
}

/** LocomotionStateMf::GetLoopRootMatrix @ 0x820E2598 | size: 0xC0 [vtable slot 9] */
bool LocomotionStateMf::GetLoopRootMatrix(float* matrix) {
    GetRootMatrix(matrix);

    alignas(16) float old[16];
    if (!LocomotionState::GetLoopRootMatrix(old)) {
        return false;
    }
    alignas(16) float blended[16];
    Matrix_Interpolate(blended, matrix, old, m_blendTimeLeft / m_blendDuration);
    CopyMatrix(matrix, blended);
    return true;
}

/** LocomotionStateMf::GetTimeRemaining @ 0x820E2658 | size: 0x70 [vtable slot 10] */
float LocomotionStateMf::GetTimeRemaining() {
    if (!(m_playback->m_u <= 1.0f)) {
        return 0.0f;
    }
    return m_playback->GetTimeLeft(*m_weights) / m_speedup;
}

/** LocomotionStateMf::GetDuration @ 0x820E26C8 | size: 0x50 [vtable slot 11] */
float LocomotionStateMf::GetDuration() {
    return m_playback->m_registeredRoot->GetTime(0.0f, 1.0f, *m_weights) / m_speedup;
}

/** LocomotionStateMf::GetProgress @ 0x820E2718 | size: 0x108 [vtable slot 12] */
float LocomotionStateMf::GetProgress() {
    const rage::mfClipFrames frames = m_curve->GetFrames(m_playback->m_nextU);
    float progress = 0.0f;
    for (int i = 0; i < (int)m_weights->size(); i++) {
        const float weight = (*m_weights)[i];
        if (weight <= kMinWeight) {
            continue;
        }
        progress += frames[i] / (float)m_clips->m_clips[i]->m_lastFrame * weight;
    }
    return ClampUnit(progress);
}

/**
 * LocomotionStateMf::OnHeadingChanged @ 0x820E2820 | size: 0x138 [vtable slot 16]
 *
 * Lowers the magnitude step by step to the limit for the heading.
 */
void LocomotionStateMf::OnHeadingChanged() {
    for (int i = 1; i < m_limits.GetCount(); i++) {
        const Limit& next = m_limits[i];
        if (!(m_heading <= next.m_heading)) {
            continue;
        }
        const Limit& previous = m_limits[i - 1];
        if (m_heading >= previous.m_heading) {
            const float range = next.m_heading - previous.m_heading;
            const float part = range > 0.0f ? (m_heading - previous.m_heading) / range : 0.0f;
            const float limit = (next.m_magnitude - previous.m_magnitude) * part + previous.m_magnitude;
            if (limit < m_magnitude) {
                const float excess = m_magnitude - limit;
                const float largestDrop = m_owner->m_scaledStep * kMagnitudeDropRate;
                m_magnitude -= excess >= largestDrop ? largestDrop : excess;
            }
        }
        break;
    }

    float magnitude = m_magnitude;
    if (!m_fullMagnitude) {
        const LocomotionController* controller = m_owner->m_controller;
        const float lowest = controller->m_minMagnitude[controller->m_mode];
        const float highest = controller->m_maxMagnitude[controller->m_mode];
        magnitude = ClampUnit((highest - lowest) * magnitude + controller->m_magnitudeOffset + lowest);
    }
    SetWeights(m_heading, m_fromHeading, magnitude, m_weights);
}

/**
 * LocomotionStateMf::SetWeights @ 0x820E2958 | size: 0x4E8
 *
 * The heading lies between two clips of a set, the direction before the
 * change between two of the three approach sets, and the magnitude between the
 * slow and the fast ones.
 */
void LocomotionStateMf::SetWeights(float heading, float fromHeading, float magnitude,
                                   std::vector<float>* weights) const {
    std::vector<float>& w = *weights;
    for (float& weight : w) {
        weight = 0.0f;
    }
    if (m_pattern < kHeading || m_pattern > kHeadingApproachMagnitude) {
        return;
    }
    const int setCount = kClipSetCount[m_pattern];
    const int clipCount = (int)w.size() / setCount;

    const bool isFullCircle = clipCount == kFullCircleClips;
    const float halfRange = isFullCircle ? kPi : (float)(clipCount - 1) * (kQuarterPi * 0.5f);
    const float center = m_direction == kLeft ? kPi : 0.0f;
    const float angle = ClampHeading(Angle_Wrap(heading - center), halfRange) + halfRange;
    const int clip = ClampIndex((int)(angle * kPerQuarterPi), clipCount - (isFullCircle ? 1 : 2));
    const int nextClip = (clip + 1) % kFullCircleClips;
    w[nextClip] = ClampUnit((angle - (float)clip * kQuarterPi) * kPerQuarterPi);
    w[clip] = 1.0f - w[nextClip];
    if (setCount == 1) {
        return;
    }

    // The first set has the weights now; spread them over all.
    float setWeights[kMaxClipSets] = {};
    if (m_pattern == kHeadingMagnitude) {
        setWeights[0] = 1.0f - magnitude;
        setWeights[1] = magnitude;
    } else {
        const float approachCenter = m_approachDirection == kLeft ? kPi : 0.0f;
        const float approach = ClampHeading(Angle_Wrap(fromHeading - approachCenter), kHalfPi) + kHalfPi;
        const int set = ClampIndex((int)(approach * kPerHalfPi), 1);
        setWeights[set + 1] = ClampUnit((approach - (float)set * kHalfPi) * kPerHalfPi);
        setWeights[set] = 1.0f - setWeights[set + 1];
        if (m_pattern == kHeadingApproachMagnitude) {
            for (int i = 0; i < 3; i++) {
                setWeights[i + 3] = setWeights[i] * magnitude;
                setWeights[i] = (1.0f - magnitude) * setWeights[i];
            }
        }
    }
    for (int set = setCount - 1; set >= 0; set--) {
        for (int i = 0; i < clipCount; i++) {
            w[set * clipCount + i] = w[i] * setWeights[set];
        }
    }
}

/** LocomotionStateMf::PlaceMover @ 0x820E2E40 | size: 0x90. The direction is the owner's. */
void LocomotionStateMf::PlaceMover(const float* world) {
    alignas(16) float root[16];
    GetClipRootMatrix(root, m_playback->m_nextU);
    Matrix_MultiplyColumns(reinterpret_cast<phMat44*>(root), reinterpret_cast<const phMat44*>(m_owner->m_matrix));
    root[12] = world[12];
    root[13] = m_owner->m_matrix[13] + root[13];
    root[14] = world[14];
    m_playback->SetPosition(root, *m_weights, m_playback->m_nextU);
}

/** LocomotionStateMf::GetClipRootMatrix @ 0x820E2ED0 | size: 0x270 */
void LocomotionStateMf::GetClipRootMatrix(float* matrix, float u) {
    if (u < 0.0f) {
        u = m_playback->m_nextU;
    }
    const rage::mfClipFrames frames = m_playback->m_curve->GetFrames(u);

    alignas(16) float rotation[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    alignas(16) float translation[4] = {};
    alignas(16) float clipRotation[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    alignas(16) float clipTranslation[4] = {};
    float weightSum = 0.0f;
    for (int i = 0; i < (int)m_weights->size(); i++) {
        const float weight = (*m_weights)[i];
        if (weight <= kMinWeight) {
            continue;
        }
        AnimClip_Sample(m_clips->m_clips[i]->m_animation, frames[i], m_frame, false, true);
        const AnimDof* rotationDof = AnimFrame_FindDof(m_frame, kAnimDofRotation, 0);
        if (rotationDof != nullptr) {
            std::memcpy(clipRotation, rotationDof->GetQuaternion(), sizeof(clipRotation));
        }
        AnimFrame_GetRootTranslation(m_frame, 0, clipTranslation);

        if (weightSum > kMinWeight) {
            const float share = weight / (weight + weightSum);
            const float dot = rotation[2] * clipRotation[2] + rotation[1] * clipRotation[1] +
                              rotation[3] * clipRotation[3] + clipRotation[0] * rotation[0];
            if (dot < 0.0f) {
                for (float& lane : rotation) {
                    lane = -lane;
                }
            }
            Quat_SlerpInPlace(rotation, share, clipRotation);
            for (int lane = 0; lane < 4; lane++) {
                translation[lane] += (clipTranslation[lane] - translation[lane]) * share;
            }
        } else {
            std::memcpy(rotation, clipRotation, sizeof(rotation));
            std::memcpy(translation, clipTranslation, sizeof(translation));
        }
        weightSum += weight;
    }
    Quat_ToMatrix(matrix, rotation);
    std::memcpy(&matrix[12], translation, sizeof(translation));
}

/** LocomotionStateMf::GetMoveAmount @ 0x820E3140 | size: 0x8 [vtable slot 13] */
float LocomotionStateMf::GetMoveAmount() {
    return GetBlendedSpeed(*m_weights);
}

/** LocomotionStateMf::GetBlendedSpeed @ 0x820E3148 | size: 0x68 */
float LocomotionStateMf::GetBlendedSpeed(const std::vector<float>& weights) const {
    if (!m_looping) {
        return 0.0f;
    }
    float speed = 0.0f;
    for (int i = 0; i < (int)weights.size(); i++) {
        speed += weights[i] * m_clipSpeeds[i];
    }
    return speed * m_speedup;
}

/** LocomotionStateMf::GetMovementLimit @ 0x820E31B0 | size: 0x1F0 [vtable slot 14] */
float LocomotionStateMf::GetMovementLimit(bool atHeading, bool highest) {
    if (!m_looping) {
        return 0.0f;
    }
    std::vector<float> weights(m_weights->size(), 0.0f);
    if (atHeading) {
        SetWeights(m_heading, m_fromHeading, highest ? 1.0f : 0.0f, &weights);
        return GetBlendedSpeed(weights);
    }

    // The average of all clips, or of the half for that magnitude.
    unsigned int begin = 0;
    unsigned int end = (unsigned int)weights.size();
    if (m_pattern == kHeadingMagnitude || m_pattern == kHeadingApproachMagnitude) {
        if (highest) {
            begin = m_clipSpeeds.GetCount() / 2u;
        } else {
            end = m_clipSpeeds.GetCount() / 2u;
        }
    }
    const float weight = 1.0f / (float)(end - begin);
    for (unsigned int i = begin; i < end; i++) {
        weights[i] = weight;
    }
    return GetBlendedSpeed(weights);
}
