/**
 * rage_cm_animation.cpp — operators that read an animation
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage_cm_animation.hpp"

#include <cmath>

#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"

extern "C" void nop_8240E6D0(const char* pFormat, ...);  // debug text, compiled out

namespace rage {

namespace {

// Tracks of an animated camera, besides kAnimDofTranslation and kAnimDofRotation.
constexpr uint8_t kFocalLengthTrack = 10;   // in millimetres
constexpr uint8_t kFStopTrack = 14;

// AnimDof::m_unk04 of each class of dof.
constexpr uint8_t kVectorKind = 0;
constexpr uint8_t kQuaternionKind = 1;
constexpr uint8_t kFloatKind = 2;

constexpr float kDefaultFStop = 5.6f;
constexpr float kInchesPerMillimetre = 0.03937f;
constexpr float kFilmHeight = 0.7085f;      // in inches

const AnimClip* GetAnimation(const cmNodePort& port) {
    return static_cast<const AnimClip*>(port.GetPointer());
}

/**
 * GetEulers @ 0x82175008 | size: 0xC8 — angles about x, y and z of the rotation in a matrix.
 *
 * The original also gets the order of the axes, "zxy", but does not read it.
 */
cmVec4 GetEulers(const float* pMatrix) {
    alignas(16) float basis[16];
    for (int i = 0; i < 16; i++) {
        basis[i] = pMatrix[i];
    }
    Matrix_Orthonormalize(basis);
    cmVec4 angles;
    angles.z = std::atan2(basis[1], basis[5]);
    angles.y = std::atan2(basis[8], basis[10]);
    angles.x = std::asin(-basis[9]);
    return angles;
}

void SampleTranslation(const AnimClip* pAnimation, uint16_t boneId, float time, cmVec4* pOut) {
    AnimDofVector3 dof(kVectorKind, kAnimDofTranslation, boneId);
    if (AnimClip_SampleDof(pAnimation, time, &dof)) {
        *pOut = {dof.m_value[0], dof.m_value[1], dof.m_value[2], dof.m_value[3]};
    }
}

void SampleRotation(const AnimClip* pAnimation, uint16_t boneId, float time, cmVec4* pOut) {
    AnimDofQuaternion dof(kQuaternionKind, kAnimDofRotation, boneId);
    if (AnimClip_SampleDof(pAnimation, time, &dof)) {
        alignas(16) float matrix[16];
        Quat_ToMatrix(matrix, dof.m_value);
        *pOut = GetEulers(matrix);
    }
}

}  // namespace

// ── Camera ────────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmAnimCamPosition::EvaluateVector @ 0x82184FB0 | size: 0xA8 */
void cmAnimCamPosition::EvaluateVector(cmVec4* pOut) {
    const AnimClip* const pAnimation = GetAnimation(m_aPorts[0]);
    *pOut = {};
    if (pAnimation == nullptr) {
        nop_8240E6D0("cmAnimCamPosition: NULL animation");
        return;
    }
    SampleTranslation(pAnimation, 0, m_aPorts[1].GetFloat(), pOut);
}

/** cmAnimCamPosition::RegisterPorts @ 0x82184C50 | size: 0x48 */
void cmAnimCamPosition::RegisterPorts() {
    MatchSignature({{CM_DIM_POINTER, CM_DIM_FLOAT, CM_DIM_NONE}, CM_DIM_VECTOR});
}

/** cmAnimCamOrientation::EvaluateVector @ 0x82185058 | size: 0xE8 */
void cmAnimCamOrientation::EvaluateVector(cmVec4* pOut) {
    const AnimClip* const pAnimation = GetAnimation(m_aPorts[0]);
    *pOut = {};
    if (pAnimation == nullptr) {
        nop_8240E6D0("cmAnimCamOrientation: NULL animation");
        return;
    }
    SampleRotation(pAnimation, 0, m_aPorts[1].GetFloat(), pOut);
}

void cmAnimCamOrientation::RegisterPorts() {
    MatchSignature({{CM_DIM_POINTER, CM_DIM_FLOAT, CM_DIM_NONE}, CM_DIM_VECTOR});
}

/** cmAnimCamFov::EvaluateFloat @ 0x82185140 | size: 0xD8 */
void cmAnimCamFov::EvaluateFloat(float* pOut) {
    const AnimClip* const pAnimation = GetAnimation(m_aPorts[0]);
    *pOut = 1.0f;
    if (pAnimation == nullptr) {
        nop_8240E6D0("cmAnimCamFov: NULL animation");
        return;
    }
    AnimDofFloat dof(kFloatKind, kFocalLengthTrack, 0);
    if (AnimClip_SampleDof(pAnimation, m_aPorts[1].GetFloat(), &dof)) {
        *pOut = 2.0f * std::atan(kFilmHeight / (dof.m_value * kInchesPerMillimetre));
    }
}

/** cmAnimCamFov::RegisterPorts @ 0x82184C98 | size: 0x40 */
void cmAnimCamFov::RegisterPorts() {
    MatchSignature({{CM_DIM_POINTER, CM_DIM_FLOAT, CM_DIM_NONE}, CM_DIM_FLOAT});
}

/** cmAnimCamFStop::EvaluateFloat @ 0x82185218 | size: 0xAC */
void cmAnimCamFStop::EvaluateFloat(float* pOut) {
    const AnimClip* const pAnimation = GetAnimation(m_aPorts[0]);
    *pOut = kDefaultFStop;
    if (pAnimation == nullptr) {
        nop_8240E6D0("cmAnimCamFStop: NULL animation");
        return;
    }
    AnimDofFloat dof(kFloatKind, kFStopTrack, 0);
    if (AnimClip_SampleDof(pAnimation, m_aPorts[1].GetFloat(), &dof)) {
        *pOut = dof.m_value;
    }
}

void cmAnimCamFStop::RegisterPorts() {
    MatchSignature({{CM_DIM_POINTER, CM_DIM_FLOAT, CM_DIM_NONE}, CM_DIM_FLOAT});
}

/** cmAnimDuration::EvaluateFloat @ 0x821852C8 | size: 0x58 */
void cmAnimDuration::EvaluateFloat(float* pOut) {
    const AnimClip* const pAnimation = GetAnimation(m_aPorts[0]);
    if (pAnimation == nullptr) {
        nop_8240E6D0("cmAnimDuration: NULL animation");
        *pOut = 1.0f;
        return;
    }
    *pOut = pAnimation->m_duration;
}

/** cmAnimDuration::RegisterPorts @ 0x82184CD8 | size: 0x40 */
void cmAnimDuration::RegisterPorts() {
    MatchSignature({{CM_DIM_POINTER, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_FLOAT});
}

// ── Bones ─────────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmAnimBonePosition::EvaluateVector @ 0x82185320 | size: 0xB4 */
void cmAnimBonePosition::EvaluateVector(cmVec4* pOut) {
    const AnimClip* const pAnimation = GetAnimation(m_aPorts[0]);
    *pOut = {};
    if (pAnimation == nullptr) {
        nop_8240E6D0("cmAnimBonePosition: NULL animation");
        return;
    }
    const uint16_t boneId = static_cast<uint16_t>(m_aPorts[1].GetInt());
    SampleTranslation(pAnimation, boneId, m_aPorts[2].GetFloat(), pOut);
}

/** cmAnimBonePosition::RegisterPorts @ 0x82184D18 | size: 0x48 */
void cmAnimBonePosition::RegisterPorts() {
    MatchSignature({{CM_DIM_POINTER, CM_DIM_INT, CM_DIM_FLOAT}, CM_DIM_VECTOR});
}

/** cmAnimBoneOrientation::EvaluateVector @ 0x821853D8 | size: 0xEC */
void cmAnimBoneOrientation::EvaluateVector(cmVec4* pOut) {
    const AnimClip* const pAnimation = GetAnimation(m_aPorts[0]);
    *pOut = {};
    if (pAnimation == nullptr) {
        nop_8240E6D0("cmAnimBoneOrientation: NULL animation");
        return;
    }
    const uint16_t boneId = static_cast<uint16_t>(m_aPorts[1].GetInt());
    SampleRotation(pAnimation, boneId, m_aPorts[2].GetFloat(), pOut);
}

void cmAnimBoneOrientation::RegisterPorts() {
    MatchSignature({{CM_DIM_POINTER, CM_DIM_INT, CM_DIM_FLOAT}, CM_DIM_VECTOR});
}

// ── Registration ──────────────────────────────────────────────────────────────────────────────────────────────────────

/**
 * cmRegisterAnimationOperators @ 0x82184D60 | size: 0x250
 *
 * The addresses in the list are those of the Create functions of the ctors.
 */
void cmRegisterAnimationOperators(cmOperatorSet* pSet) {
    pSet->Register("AnimCamPosition", new cmOperatorCtor<cmAnimCamPosition>);          // @ 0x82185A38
    pSet->Register("AnimCamOrientation", new cmOperatorCtor<cmAnimCamOrientation>);    // @ 0x82185AD0
    pSet->Register("AnimCamFov", new cmOperatorCtor<cmAnimCamFov>);                    // @ 0x82185B68
    pSet->Register("AnimBonePosition", new cmOperatorCtor<cmAnimBonePosition>);        // @ 0x82185C00
    pSet->Register("AnimBoneOrientation", new cmOperatorCtor<cmAnimBoneOrientation>);  // @ 0x82185CA0
    pSet->Register("AnimDuration", new cmOperatorCtor<cmAnimDuration>);                // @ 0x82185D40
    pSet->Register("AnimCamFStop", new cmOperatorCtor<cmAnimCamFStop>);                // @ 0x82185DD0
}

}  // namespace rage
