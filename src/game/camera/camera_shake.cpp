/**
 * camera_shake.cpp — trembling of the match camera
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "camera_shake.hpp"

#include <cmath>
#include <cstdint>

#include "rage/animation/anim_math.hpp"
#include "rage/math/refined_estimate.hpp"
#include "rage/math/scaled_sum.hpp"

using rage::Matrix34;
using rage::cmVec4;

float        pongCameraMgr_GetTuningFloat(const char* pName);   // @ 0x821734D0
uint8_t      pongCameraMgr_GetTuningBool(const char* pName);    // @ 0x821735C0
rage::cmVec4 pongCameraMgr_GetTuningVector(const char* pName);  // @ 0x82173638

/** A multiply-with-carry generator that nothing else uses. @ 0x825CAA14 */
static uint32_t s_aRandomState[4] = {1, 0x10001, 0, 0};           // @ 0x825CAA14  value, carry

/** Whole number from 0 to 2^23 - 1. */
static float RandomSteps() {
    const uint64_t product = static_cast<uint64_t>(s_aRandomState[0]) * 0x5CDCFAA7u + s_aRandomState[1];
    s_aRandomState[0] = static_cast<uint32_t>(product);
    s_aRandomState[1] = static_cast<uint32_t>(product >> 32);
    return static_cast<float>(s_aRandomState[0] & 0x7FFFFF);
}

static float RandomInRange(float lower, float upper) {
    constexpr float kRandomScale = 1.1920929e-07f;        // 2^-23
    return std::fma((upper - lower) * RandomSteps(), kRandomScale, lower);
}

/** Amplitude times the sine of the phase, plus noise; w is the product without a sine. Expanded inline in the original. */
static cmVec4 GetOffset(const cmVec4& phase, const cmVec4& amplitude, const cmVec4& random) {
    const cmVec4 wave = {std::sin(phase.x) * amplitude.x, std::sin(phase.y) * amplitude.y,
                         std::sin(phase.z) * amplitude.z, phase.w * amplitude.w};
    const float x = RandomInRange(-random.x, random.x);
    const float y = RandomInRange(-random.y, random.y);
    const float z = RandomInRange(-random.z, random.z);
    return {x + wave.x, y + wave.y, z + wave.z, wave.w};
}

/** cameraShakeLayer::LoadTuning @ 0x8216D0C0 | size: 0x128 */
void cameraShakeLayer::LoadTuning() {
    m_stompTime = pongCameraMgr_GetTuningFloat("SH_StompTime");
    m_magnitude = pongCameraMgr_GetTuningFloat("SH_Magnitude");
    m_rotationAmplitude = pongCameraMgr_GetTuningVector("SH_RotAmp");
    m_rotationFrequency = pongCameraMgr_GetTuningVector("SH_RotFreq");
    m_rotationRandom = pongCameraMgr_GetTuningVector("SH_RotRandom");
    m_translationAmplitude = pongCameraMgr_GetTuningVector("SH_TranAmp");
    m_translationFrequency = pongCameraMgr_GetTuningVector("SH_TranFreq");
    m_translationRandom = pongCameraMgr_GetTuningVector("SH_TranRandom");
    m_isEnabled = pongCameraMgr_GetTuningBool("SH_Enable") != 0;
    m_isContinuous = pongCameraMgr_GetTuningBool("SH_Continuous") != 0;
}

/** cameraShakeLayer::Update @ 0x8216D4B8 | size: 0x500 */
Matrix34 cameraShakeLayer::Update(float weight, float timeStep) {
    Matrix34 result;
    result.Identity();
    if (!m_isEnabled) {
        return result;
    }
    m_time += timeStep;
    if (!m_isContinuous && m_time > m_stompTime) {
        m_reservedFlag = false;
        return result;
    }

    const float fade = m_isContinuous ? 1.0f : 1.0f - m_time / m_stompTime;
    const float strength = m_magnitude * fade * weight;

    m_rotationPhase = rage::AddScaled(m_rotationPhase, m_rotationFrequency, timeStep);
    cmVec4 angles = GetOffset(m_rotationPhase, m_rotationAmplitude, m_rotationRandom) * strength;
    Matrix34 rotation;
    rotation.Identity();
    Matrix_FromEulersXYZ(&rotation, &angles);

    m_translationPhase = rage::AddScaled(m_translationPhase, m_translationFrequency, timeStep);
    const cmVec4 translation = GetOffset(m_translationPhase, m_translationAmplitude, m_translationRandom) * strength;
    result = rotation;
    result.m_aRows[3] = rotation.m_aRows[3] + translation;
    return result;
}

/** cameraShake::Update @ 0x8216D1E8 | size: 0x2D0 */
void cameraShake::Update(Matrix34* pMatrix, float timeStep) {
    Matrix34 displacement;
    if (m_blendTime < m_blendDuration) {
        if (!m_isSmooth || m_blendDuration == 0.0f) {
            m_blendTime = m_blendDuration;
        }
        m_blendTime += timeStep;
        m_blendTime = m_blendDuration - m_blendTime >= 0.0f ? m_blendTime : m_blendDuration;

        if (m_blendTime == m_blendDuration) {
            m_current = m_next;
            displacement = m_current.Update(1.0f, timeStep);
        } else {
            const float rate = 1.0f / m_blendDuration;
            const float weight = rate * m_blendTime;
            displacement = m_current.Update((m_blendDuration - m_blendTime) * rate, timeStep);
            const Matrix34 next = m_next.Update(weight, timeStep);
            for (int i = 0; i < 3; i++) {
                displacement.m_aRows[i] = rage::RefinedNormalized(displacement.m_aRows[i] + next.m_aRows[i]);
            }
            displacement.m_aRows[3] = displacement.m_aRows[3] + next.m_aRows[3];
        }
    } else {
        displacement = m_current.Update(1.0f, timeStep);
    }
    Matrix_PostMultiply(pMatrix, &displacement);
}
