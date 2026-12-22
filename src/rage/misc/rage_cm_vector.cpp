/**
 * rage_cm_vector.cpp — vector operators.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage_cm_math.hpp"

#include <cmath>

namespace rage {

static constexpr float kPi = 3.1415927f;        // @ 0x82079B30
static constexpr float kHeightToWidth = 0.75f;  // @ 0x8202D124  4:3 screen

// ── Port signatures ───────────────────────────────────────────────────────────────────────────────────────────────────

/** cmVectorUnary::RegisterPorts @ 0x82262F58 */
void cmVectorUnary::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_VECTOR, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_VECTOR},
    };
    ChooseSignature(kSignatures);
}

/** cmVectorBinary::RegisterPorts @ 0x82262F98 */
void cmVectorBinary::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_VECTOR, CM_DIM_VECTOR, CM_DIM_NONE}, CM_DIM_VECTOR},
    };
    ChooseSignature(kSignatures);
}

/** cmVectorToFloat::RegisterPorts @ 0x82262FD8 */
void cmVectorToFloat::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_VECTOR, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_FLOAT},
    };
    ChooseSignature(kSignatures);
}

/** cmVectorPairToFloat::RegisterPorts @ 0x82263018 */
void cmVectorPairToFloat::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_VECTOR, CM_DIM_VECTOR, CM_DIM_NONE}, CM_DIM_FLOAT},
    };
    ChooseSignature(kSignatures);
}

/** cmVectorFloatToVector::RegisterPorts @ 0x82263058 */
void cmVectorFloatToVector::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_VECTOR, CM_DIM_FLOAT, CM_DIM_NONE}, CM_DIM_VECTOR},
    };
    ChooseSignature(kSignatures);
}

/** cmVector::RegisterPorts @ 0x82279DC8 */
void cmVector::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_FLOAT, CM_DIM_FLOAT, CM_DIM_FLOAT}, CM_DIM_VECTOR},
    };
    ChooseSignature(kSignatures);
}

/** cmDrawVec::RegisterPorts @ 0x82262DA0 */
void cmDrawVec::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_VECTOR, CM_DIM_VECTOR, CM_DIM_VECTOR}, CM_DIM_VECTOR},
    };
    ChooseSignature(kSignatures);
}

/** cmCameraProjection::RegisterPorts @ 0x82262288 */
void cmCameraProjection::RegisterPorts() {
    m_outputType = CM_DIM_VECTOR;
}

/** cmVizVectorSpline::RegisterPorts @ 0x82262288 */
void cmVizVectorSpline::RegisterPorts() {
    m_outputType = CM_DIM_VECTOR;
}

// ── Components ────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmVector::EvaluateVector @ 0x82279E50 */
void cmVector::EvaluateVector(cmVec4* pOut) {
    pOut->x = m_aPorts[0].GetFloat();
    pOut->y = m_aPorts[1].GetFloat();
    pOut->z = m_aPorts[2].GetFloat();
}

/** cmX::EvaluateFloat @ 0x82279EC0 */
void cmX::EvaluateFloat(float* pOut) {
    *pOut = m_aPorts[0].GetVector().x;
}

/** cmY::EvaluateFloat @ 0x82279F00 */
void cmY::EvaluateFloat(float* pOut) {
    *pOut = m_aPorts[0].GetVector().y;
}

/** cmZ::EvaluateFloat @ 0x82279F40 */
void cmZ::EvaluateFloat(float* pOut) {
    *pOut = m_aPorts[0].GetVector().z;
}

/** cmFlatten::EvaluateVector @ 0x8227A758 */
void cmFlatten::EvaluateVector(cmVec4* pOut) {
    const cmVec4 v = m_aPorts[0].GetVector();
    *pOut = {v.x, 0.0f, v.z, v.w};
}

// ── Products ──────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmDot::EvaluateFloat @ 0x82279F80 */
void cmDot::EvaluateFloat(float* pOut) {
    *pOut = cmDot3(m_aPorts[0].GetVector(), m_aPorts[1].GetVector());
}

/** cmFlatDot::EvaluateFloat @ 0x82279FF0 */
void cmFlatDot::EvaluateFloat(float* pOut) {
    const cmVec4 a = m_aPorts[0].GetVector();
    const cmVec4 b = m_aPorts[1].GetVector();
    *pOut = a.x * b.x + a.z * b.z;
}

/** cmCross::EvaluateVector @ 0x8227A068 */
void cmCross::EvaluateVector(cmVec4* pOut) {
    const cmVec4 a = m_aPorts[0].GetVector();
    const cmVec4 b = m_aPorts[1].GetVector();
    *pOut = {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x, 0.0f};
}

/** cmCompMult::EvaluateVector @ 0x8227A140 */
void cmCompMult::EvaluateVector(cmVec4* pOut) {
    const cmVec4 a = m_aPorts[0].GetVector();
    const cmVec4 b = m_aPorts[1].GetVector();
    *pOut = {a.x * b.x, a.y * b.y, a.z * b.z, a.w * b.w};
}

/** cmScale::EvaluateVector @ 0x8227A6E0 */
void cmScale::EvaluateVector(cmVec4* pOut) {
    *pOut = m_aPorts[0].GetVector() * m_aPorts[1].GetFloat();
}

// ── Lengths ───────────────────────────────────────────────────────────────────────────────────────────────────────────

static float LengthXZ(const cmVec4& v) {
    return std::sqrt(v.x * v.x + v.z * v.z);
}

/** cmNormal::EvaluateVector @ 0x8227A1A8 */
void cmNormal::EvaluateVector(cmVec4* pOut) {
    *pOut = cmNormalize(m_aPorts[0].GetVector());
}

/** cmMag::EvaluateFloat @ 0x8227A240 */
void cmMag::EvaluateFloat(float* pOut) {
    *pOut = cmLength(m_aPorts[0].GetVector());
}

/** cmMag2::EvaluateFloat @ 0x8227A2E0 */
void cmMag2::EvaluateFloat(float* pOut) {
    const cmVec4 v = m_aPorts[0].GetVector();
    *pOut = cmDot3(v, v);
}

/** cmDist::EvaluateFloat @ 0x8227A330 */
void cmDist::EvaluateFloat(float* pOut) {
    *pOut = cmLength(m_aPorts[0].GetVector() - m_aPorts[1].GetVector());
}

/** cmFlatDist::EvaluateFloat @ 0x8227A400 */
void cmFlatDist::EvaluateFloat(float* pOut) {
    *pOut = LengthXZ(m_aPorts[0].GetVector() - m_aPorts[1].GetVector());
}

/** cmDist2::EvaluateFloat @ 0x8227A488 */
void cmDist2::EvaluateFloat(float* pOut) {
    const cmVec4 difference = m_aPorts[0].GetVector() - m_aPorts[1].GetVector();
    *pOut = cmDot3(difference, difference);
}

/** cmFlatDist2::EvaluateFloat @ 0x8227A508 */
void cmFlatDist2::EvaluateFloat(float* pOut) {
    const cmVec4 difference = m_aPorts[0].GetVector() - m_aPorts[1].GetVector();
    *pOut = difference.x * difference.x + difference.z * difference.z;
}

// ── Angles and rotation ───────────────────────────────────────────────────────────────────────────────────────────────

/** AngleBetween @ 0x8223ABE0 | size: 0xCC — unsigned angle between two vectors; 0 if either has no length. */
static float AngleBetween(const cmVec4& a, const cmVec4& b) {
    const float lengths = std::sqrt(cmDot3(b, b) * cmDot3(a, a));
    if (lengths == 0.0f) {
        return 0.0f;
    }
    const float cosine = cmDot3(a, b) / lengths;
    if (cosine > 0.9999999f) {  // @ 0x82079C50
        return 0.0f;
    }
    return cosine < -1.0f ? kPi : std::acos(cosine);
}

/** cmAngle::EvaluateFloat @ 0x8227A0E0 */
void cmAngle::EvaluateFloat(float* pOut) {
    *pOut = AngleBetween(m_aPorts[0].GetVector(), m_aPorts[1].GetVector());
}

/** cmVectorToBearing::EvaluateFloat @ 0x82279E08 */
void cmVectorToBearing::EvaluateFloat(float* pOut) {
    const cmVec4 v = m_aPorts[0].GetVector();
    *pOut = std::atan2(v.x, v.z);
}

/** cmRotateX::EvaluateVector @ 0x8227A588 */
void cmRotateX::EvaluateVector(cmVec4* pOut) {
    const cmVec4 v = m_aPorts[0].GetVector();
    const float angle = m_aPorts[1].GetFloat();
    const float sine = std::sin(angle);
    const float cosine = std::cos(angle);
    *pOut = v;
    pOut->y = v.y * cosine - v.z * sine;
    pOut->z = v.z * cosine + v.y * sine;
}

/** cmRotateY::EvaluateVector @ 0x8227A5E8 */
void cmRotateY::EvaluateVector(cmVec4* pOut) {
    const cmVec4 v = m_aPorts[0].GetVector();
    const float angle = m_aPorts[1].GetFloat();
    const float sine = std::sin(angle);
    const float cosine = std::cos(angle);
    *pOut = v;
    pOut->z = v.z * cosine - v.x * sine;
    pOut->x = v.x * cosine + v.z * sine;
}

/** cmRotateZ::EvaluateVector @ 0x8227A648 */
void cmRotateZ::EvaluateVector(cmVec4* pOut) {
    const cmVec4 v = m_aPorts[0].GetVector();
    const float angle = m_aPorts[1].GetFloat();
    const float sine = std::sin(angle);
    const float cosine = std::cos(angle);
    *pOut = v;
    pOut->x = v.x * cosine - v.y * sine;
    pOut->y = v.y * cosine + v.x * sine;
}

/** cmLookAtAngles::EvaluateVector @ 0x8227AA40 */
void cmLookAtAngles::EvaluateVector(cmVec4* pOut) {
    const cmVec4 from = m_aPorts[0].GetVector();
    const cmVec4 to = m_aPorts[1].GetVector();
    const cmVec4 forward = {0.0f, 0.0f, -1.0f, 0.0f};

    cmVec4 flat = to - from;
    flat.y = 0.0f;
    const float heading = AngleBetween(flat, forward);
    const float pitch = std::atan((to.y - from.y) / cmLength(flat));
    *pOut = {pitch, flat.x > 0.0f ? -heading : heading, 0.0f, 0.0f};
}

// ── Camera projection ─────────────────────────────────────────────────────────────────────────────────────────────────

cmMatrix34 cmCameraProjection::GetCameraMatrix() const {
    return {{m_aPorts[1].GetVector(), m_aPorts[2].GetVector(), m_aPorts[3].GetVector(), m_aPorts[4].GetVector()}};
}

/** cmWorldToScreen::EvaluateVector @ 0x8227A7A8 */
void cmWorldToScreen::EvaluateVector(cmVec4* pOut) {
    const cmVec4 point = m_aPorts[0].GetVector();
    const cmMatrix34 camera = GetCameraMatrix();
    const float halfWidthAtUnitDepth = GetHalfWidthAtUnitDepth();

    const cmVec4 offset = point - camera.m_aRows[3];
    const float halfWidth = -(cmDot3(camera.m_aRows[2], offset) * halfWidthAtUnitDepth);
    if (halfWidth == 0.0f) {
        pOut->x = 0.0f;
        pOut->y = 0.0f;
    } else {
        pOut->x = cmDot3(camera.m_aRows[0], offset) / halfWidth;
        pOut->y = cmDot3(camera.m_aRows[1], offset) / (halfWidth * kHeightToWidth);
    }
    pOut->z = -1.0f;
}

/** cmScreenToWorld::EvaluateVector @ 0x8227A8E0 */
void cmScreenToWorld::EvaluateVector(cmVec4* pOut) {
    const cmVec4 screen = m_aPorts[0].GetVector();
    const cmMatrix34 camera = GetCameraMatrix();
    const float halfWidth = -(GetHalfWidthAtUnitDepth() * screen.z);
    if (halfWidth == 0.0f) {
        pOut->x = 0.0f;
        pOut->y = 0.0f;
        pOut->z = 0.0f;
        return;
    }
    const cmVec4* const pRows = camera.m_aRows;
    *pOut = pRows[0] * (screen.x * halfWidth) + pRows[1] * (screen.y * halfWidth * kHeightToWidth) + pRows[2] * screen.z +
            pRows[3];
}

// ── Debug drawing ─────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmDrawVec::EvaluateVector @ 0x8227AC70 */
void cmDrawVec::EvaluateVector(cmVec4* pOut) {
    *pOut = m_aPorts[0].GetVector();
}

/** cmVizVectorRed::EvaluateVector @ 0x8227AC70 */
void cmVizVectorRed::EvaluateVector(cmVec4* pOut) {
    *pOut = m_aPorts[0].GetVector();
}

/** cmVizVectorWhite::EvaluateVector @ 0x8227AC70 */
void cmVizVectorWhite::EvaluateVector(cmVec4* pOut) {
    *pOut = m_aPorts[0].GetVector();
}

/** cmVizVectorBlue::EvaluateVector @ 0x8227AC70 */
void cmVizVectorBlue::EvaluateVector(cmVec4* pOut) {
    *pOut = m_aPorts[0].GetVector();
}

/** cmVizVectorSpline::EvaluateVector @ 0x8227AC70 */
void cmVizVectorSpline::EvaluateVector(cmVec4* pOut) {
    *pOut = m_aPorts[0].GetVector();
}

}  // namespace rage
