/**
 * rage_cm_arithmetic.cpp — scalar maths, interpolation and noise operators.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage_cm_math.hpp"
#include "rage/animation/anim_math.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

float ph_ClampAndSin(float t);  // @ 0x820CB6A0  sin(t * pi/2), clamped outside [0, 1]

namespace rage {

static constexpr float kPi = 3.1415927f;     // @ 0x82079B30
static constexpr float kTwoPi = 6.2831855f;  // @ 0x82079D30, a double there

// ── Port signatures ───────────────────────────────────────────────────────────────────────────────────────────────────

/** cmFloatUnary::RegisterPorts @ 0x822623F8 */
void cmFloatUnary::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_FLOAT, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_FLOAT},
    };
    ChooseSignature(kSignatures);
}

/** cmFloatBinary::RegisterPorts @ 0x82262438 */
void cmFloatBinary::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_FLOAT, CM_DIM_FLOAT, CM_DIM_NONE}, CM_DIM_FLOAT},
    };
    ChooseSignature(kSignatures);
}

/** cmFloatTernary::RegisterPorts @ 0x82262620 */
void cmFloatTernary::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_FLOAT, CM_DIM_FLOAT, CM_DIM_FLOAT}, CM_DIM_FLOAT},
    };
    ChooseSignature(kSignatures);
}

/** cmNumberUnary::RegisterPorts @ 0x82262478 */
void cmNumberUnary::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_FLOAT, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_FLOAT},
        {{CM_DIM_INT, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_INT},
    };
    ChooseSignature(kSignatures);
}

/** cmNumberBinary::RegisterPorts @ 0x822624F8 */
void cmNumberBinary::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_INT, CM_DIM_INT, CM_DIM_NONE}, CM_DIM_INT},
        {{CM_DIM_FLOAT, CM_DIM_FLOAT, CM_DIM_NONE}, CM_DIM_FLOAT},
    };
    ChooseSignature(kSignatures);
}

/** cmArithmeticBinary::RegisterPorts @ 0x822622A8 */
void cmArithmeticBinary::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_FLOAT, CM_DIM_FLOAT, CM_DIM_NONE}, CM_DIM_FLOAT},
        {{CM_DIM_INT, CM_DIM_INT, CM_DIM_NONE}, CM_DIM_INT},
        {{CM_DIM_VECTOR, CM_DIM_VECTOR, CM_DIM_NONE}, CM_DIM_VECTOR},
    };
    ChooseSignature(kSignatures);
}

/** cmNegate::RegisterPorts @ 0x82262350 */
void cmNegate::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_INT, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_INT},
        {{CM_DIM_FLOAT, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_FLOAT},
        {{CM_DIM_VECTOR, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_VECTOR},
    };
    ChooseSignature(kSignatures);
}

/** cmLerp::RegisterPorts @ 0x82262578 */
void cmLerp::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_FLOAT, CM_DIM_INT, CM_DIM_INT}, CM_DIM_INT},
        {{CM_DIM_FLOAT, CM_DIM_FLOAT, CM_DIM_FLOAT}, CM_DIM_FLOAT},
        {{CM_DIM_FLOAT, CM_DIM_VECTOR, CM_DIM_VECTOR}, CM_DIM_VECTOR},
    };
    ChooseSignature(kSignatures);
}

/** cmClamp::RegisterPorts @ 0x82262658 */
void cmClamp::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_INT, CM_DIM_INT, CM_DIM_INT}, CM_DIM_INT},
        {{CM_DIM_FLOAT, CM_DIM_FLOAT, CM_DIM_FLOAT}, CM_DIM_FLOAT},
        {{CM_DIM_VECTOR, CM_DIM_VECTOR, CM_DIM_VECTOR}, CM_DIM_VECTOR},
    };
    ChooseSignature(kSignatures);
}

// ── Basic arithmetic ──────────────────────────────────────────────────────────────────────────────────────────────────

/** cmAdd::GetVector @ 0x8227B158 */
void cmAdd::GetVector(cmVec4* pOut) {
    *pOut = m_aPorts[0].GetVector() + m_aPorts[1].GetVector();
}

/** cmAdd::GetFloat @ 0x8227B100 */
void cmAdd::GetFloat(float* pOut) {
    *pOut = m_aPorts[0].GetFloat() + m_aPorts[1].GetFloat();
}

/** cmAdd::GetInt @ 0x8227B0C8 */
void cmAdd::GetInt(int32_t* pOut) {
    *pOut = m_aPorts[0].GetInt() + m_aPorts[1].GetInt();
}

/** cmSubtract::GetVector @ 0x8227B250 */
void cmSubtract::GetVector(cmVec4* pOut) {
    *pOut = m_aPorts[0].GetVector() - m_aPorts[1].GetVector();
}

/** cmSubtract::GetFloat @ 0x8227B1F8 */
void cmSubtract::GetFloat(float* pOut) {
    *pOut = m_aPorts[0].GetFloat() - m_aPorts[1].GetFloat();
}

/** cmSubtract::GetInt @ 0x8227B1C0 */
void cmSubtract::GetInt(int32_t* pOut) {
    *pOut = m_aPorts[0].GetInt() - m_aPorts[1].GetInt();
}

/** cmMultiply::GetFloat @ 0x8227B2F0 */
void cmMultiply::GetFloat(float* pOut) {
    *pOut = m_aPorts[0].GetFloat() * m_aPorts[1].GetFloat();
}

/** cmMultiply::GetInt @ 0x8227B2B8 */
void cmMultiply::GetInt(int32_t* pOut) {
    *pOut = m_aPorts[0].GetInt() * m_aPorts[1].GetInt();
}

/** cmDivide::GetFloat @ 0x8227B398 */
void cmDivide::GetFloat(float* pOut) {
    *pOut = m_aPorts[0].GetFloat() / m_aPorts[1].GetFloat();
}

/** cmDivide::GetInt @ 0x8227B348 */
void cmDivide::GetInt(int32_t* pOut) {
    *pOut = m_aPorts[0].GetInt() / m_aPorts[1].GetInt();
}

/** cmModulo::GetFloat @ 0x8227B448 */
void cmModulo::GetFloat(float* pOut) {
    *pOut = static_cast<float>(std::fmod(m_aPorts[0].GetFloat(), m_aPorts[1].GetFloat()));
}

/** cmModulo::GetInt @ 0x8227B3F0 */
void cmModulo::GetInt(int32_t* pOut) {
    *pOut = m_aPorts[0].GetInt() % m_aPorts[1].GetInt();
}

/** cmNegate::GetVector @ 0x8227B518 */
void cmNegate::GetVector(cmVec4* pOut) {
    *pOut = m_aPorts[0].GetVector() * -1.0f;
}

/** cmNegate::GetFloat @ 0x8227B4E0 */
void cmNegate::GetFloat(float* pOut) {
    *pOut = -m_aPorts[0].GetFloat();
}

/** cmNegate::GetInt @ 0x8227B4A8 */
void cmNegate::GetInt(int32_t* pOut) {
    *pOut = -m_aPorts[0].GetInt();
}

/** cmInverse::GetFloat @ 0x8227B6D8 */
void cmInverse::GetFloat(float* pOut) {
    *pOut = 1.0f / m_aPorts[0].GetFloat();
}

/** cmAbs::GetFloat @ 0x8227B758 */
void cmAbs::GetFloat(float* pOut) {
    *pOut = std::fabs(m_aPorts[0].GetFloat());
}

/** cmAbs::GetInt @ 0x8227B718 */
void cmAbs::GetInt(int32_t* pOut) {
    *pOut = std::abs(m_aPorts[0].GetInt());
}

/** cmSign::GetFloat @ 0x8227B7D8 */
void cmSign::GetFloat(float* pOut) {
    *pOut = m_aPorts[0].GetFloat() >= 0.0f ? 1.0f : -1.0f;
}

/** cmSign::GetInt @ 0x8227B790 */
void cmSign::GetInt(int32_t* pOut) {
    *pOut = m_aPorts[0].GetInt() >= 0 ? 1 : -1;
}

/** cmMax::GetFloat @ 0x8227B838 */
void cmMax::GetFloat(float* pOut) {
    const float a = m_aPorts[0].GetFloat();
    const float b = m_aPorts[1].GetFloat();
    *pOut = a - b >= 0.0f ? a : b;
}

/** cmMax::GetInt @ 0x8227B898 */
void cmMax::GetInt(int32_t* pOut) {
    *pOut = std::max(m_aPorts[0].GetInt(), m_aPorts[1].GetInt());
}

/** cmMin::GetFloat @ 0x8227B8E0 */
void cmMin::GetFloat(float* pOut) {
    const float a = m_aPorts[0].GetFloat();
    const float b = m_aPorts[1].GetFloat();
    *pOut = a - b >= 0.0f ? b : a;
}

/** cmMin::GetInt @ 0x8227B940 */
void cmMin::GetInt(int32_t* pOut) {
    *pOut = std::min(m_aPorts[0].GetInt(), m_aPorts[1].GetInt());
}

/** cmSqrt::GetFloat @ 0x8227C318 */
void cmSqrt::GetFloat(float* pOut) {
    *pOut = std::sqrt(m_aPorts[0].GetFloat());
}

/** cmPow::GetFloat @ 0x8227C358 */
void cmPow::GetFloat(float* pOut) {
    *pOut = static_cast<float>(std::pow(m_aPorts[0].GetFloat(), m_aPorts[1].GetFloat()));
}

// ── Trigonometry ──────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmSine::GetFloat @ 0x8227B578 */
void cmSine::GetFloat(float* pOut) {
    *pOut = std::sin(m_aPorts[0].GetFloat());
}

/** cmCosine::GetFloat @ 0x8227B5B8 */
void cmCosine::GetFloat(float* pOut) {
    *pOut = std::cos(m_aPorts[0].GetFloat());
}

/** cmArcCosine::GetFloat @ 0x8227B5F8 */
void cmArcCosine::GetFloat(float* pOut) {
    *pOut = std::acos(m_aPorts[0].GetFloat());
}

/** cmTangent::GetFloat @ 0x8227B638 */
void cmTangent::GetFloat(float* pOut) {
    *pOut = std::tan(m_aPorts[0].GetFloat());
}

/** cmArcTangent::GetFloat @ 0x8227B678 */
void cmArcTangent::GetFloat(float* pOut) {
    *pOut = std::atan2(m_aPorts[0].GetFloat(), m_aPorts[1].GetFloat());
}

/** cmFOV::GetFloat @ 0x8227C2A0 */
void cmFOV::GetFloat(float* pOut) {
    const float distance = m_aPorts[0].GetFloat();
    const float size = m_aPorts[1].GetFloat();
    *pOut = 2.0f * std::atan2(size, 2.0f * distance);
}

/** cmAbsAngleDiff::GetFloat @ 0x8227BF68 */
void cmAbsAngleDiff::GetFloat(float* pOut) {
    const float difference = std::fabs(m_aPorts[0].GetFloat() - m_aPorts[1].GetFloat());
    const float angle = std::fmod(difference, kTwoPi);
    *pOut = angle > kPi ? kTwoPi - angle : angle;
}

/** cmAngleDiff::GetFloat @ 0x8227BFF8 */
void cmAngleDiff::GetFloat(float* pOut) {
    float angle = std::fmod(m_aPorts[0].GetFloat() - m_aPorts[1].GetFloat(), kTwoPi);
    if (angle > kPi) {
        angle -= kTwoPi;
    } else if (angle < -kPi) {
        angle += kTwoPi;
    }
    *pOut = angle;
}

// ── Interpolation ─────────────────────────────────────────────────────────────────────────────────────────────────────

// Weights this close to 0 or 1 select an end without evaluating the other port.
static bool IsNearZero(float weight) { return weight < 1e-4f && weight > -1e-4f; }
static bool IsNearOne(float weight) { return weight > 0.9999f && weight < 1.0001f; }

/** cmLerp::GetVector @ 0x8227BB48 */
void cmLerp::GetVector(cmVec4* pOut) {
    const float weight = m_aPorts[0].GetFloat();
    if (IsNearZero(weight)) {
        *pOut = m_aPorts[1].GetVector();
    } else if (IsNearOne(weight)) {
        *pOut = m_aPorts[2].GetVector();
    } else {
        const cmVec4 to = m_aPorts[2].GetVector();
        const cmVec4 from = m_aPorts[1].GetVector();
        *pOut = from + (to - from) * weight;
    }
}

/** cmLerp::GetFloat @ 0x8227BA78 */
void cmLerp::GetFloat(float* pOut) {
    const float weight = m_aPorts[0].GetFloat();
    if (IsNearZero(weight)) {
        *pOut = m_aPorts[1].GetFloat();
    } else if (IsNearOne(weight)) {
        *pOut = m_aPorts[2].GetFloat();
    } else {
        const float to = m_aPorts[2].GetFloat();
        const float from = m_aPorts[1].GetFloat();
        *pOut = from + (to - from) * weight;
    }
}

/** cmLerp::GetInt @ 0x8227B988 — truncates towards zero */
void cmLerp::GetInt(int32_t* pOut) {
    const float weight = m_aPorts[0].GetFloat();
    if (IsNearZero(weight)) {
        *pOut = m_aPorts[1].GetInt();
    } else if (IsNearOne(weight)) {
        *pOut = m_aPorts[2].GetInt();
    } else {
        const int32_t to = m_aPorts[2].GetInt();
        const int32_t from = m_aPorts[1].GetInt();
        *pOut = static_cast<int32_t>(static_cast<float>(from) + static_cast<float>(to - from) * weight);
    }
}

/** cmAngleLerp::GetFloat @ 0x8227BC50 */
void cmAngleLerp::GetFloat(float* pOut) {
    const float weight = m_aPorts[0].GetFloat();
    if (IsNearZero(weight)) {
        *pOut = m_aPorts[1].GetFloat();
    } else if (IsNearOne(weight)) {
        *pOut = m_aPorts[2].GetFloat();
    } else {
        const float to = m_aPorts[2].GetFloat();
        const float from = m_aPorts[1].GetFloat();
        *pOut = Angle_Wrap(from + Angle_Wrap(to - from) * weight);
    }
}

/** cmRange::GetFloat @ 0x8227BD30 */
void cmRange::GetFloat(float* pOut) {
    const float value = m_aPorts[0].GetFloat();
    const float minimum = m_aPorts[1].GetFloat();
    const float maximum = m_aPorts[2].GetFloat();
    *pOut = minimum == maximum ? 1.0f : (value - minimum) / (maximum - minimum);
}

/** cmClampRange::GetFloat @ 0x8227C0A8 */
void cmClampRange::GetFloat(float* pOut) {
    const float value = m_aPorts[0].GetFloat();
    const float minimum = m_aPorts[1].GetFloat();
    const float maximum = m_aPorts[2].GetFloat();
    if (value <= minimum) {
        *pOut = 0.0f;
    } else if (value >= maximum) {
        *pOut = 1.0f;
    } else {
        *pOut = (value - minimum) / (maximum - minimum);
    }
}

// Applies the lower limit first, so the upper one wins when they are crossed. A NaN value becomes the lower limit.
static float ClampFloat(float value, float minimum, float maximum) {
    const float raised = value >= minimum ? value : minimum;
    return raised >= maximum ? maximum : raised;
}

/** cmClamp::GetVector @ 0x8227BEA0 */
void cmClamp::GetVector(cmVec4* pOut) {
    const cmVec4 value = m_aPorts[0].GetVector();
    const cmVec4 minimum = m_aPorts[1].GetVector();
    const cmVec4 maximum = m_aPorts[2].GetVector();
    pOut->x = ClampFloat(value.x, minimum.x, maximum.x);
    pOut->y = ClampFloat(value.y, minimum.y, maximum.y);
    pOut->z = ClampFloat(value.z, minimum.z, maximum.z);
}

/** cmClamp::GetFloat @ 0x8227BE20 */
void cmClamp::GetFloat(float* pOut) {
    *pOut = ClampFloat(m_aPorts[0].GetFloat(), m_aPorts[1].GetFloat(), m_aPorts[2].GetFloat());
}

/** cmClamp::GetInt @ 0x8227BDB8 — unlike the other forms, the lower limit wins when they are crossed */
void cmClamp::GetInt(int32_t* pOut) {
    const int32_t maximum = m_aPorts[2].GetInt();
    const int32_t minimum = m_aPorts[1].GetInt();
    const int32_t value = m_aPorts[0].GetInt();
    if (value < minimum) {
        *pOut = minimum;
    } else {
        *pOut = std::min(value, maximum);
    }
}

/** cmSlowIn::GetFloat @ 0x8227C150 */
void cmSlowIn::GetFloat(float* pOut) {
    *pOut = cmEaseIn(cmSaturate(m_aPorts[0].GetFloat()));
}

/** cmSlowOut::GetFloat @ 0x8227C1A8 */
void cmSlowOut::GetFloat(float* pOut) {
    *pOut = ph_ClampAndSin(cmSaturate(m_aPorts[0].GetFloat()));
}

/** cmSlowInOut::GetFloat @ 0x8227C248 */
void cmSlowInOut::GetFloat(float* pOut) {
    *pOut = cmEaseInOut(cmSaturate(m_aPorts[0].GetFloat()));
}

// ── Noise ─────────────────────────────────────────────────────────────────────────────────────────────────────────────

// Multiply-with-carry random number generator shared by the noise operators.
struct RandomState {
    uint32_t m_low;             // +0x00
    uint32_t m_carry;           // +0x04
    bool     m_hasSpareNormal;  // +0x08
    float    m_spareNormal;     // +0x0C

    float NextUniform();
    float NextNormal();
};
static RandomState s_random = {1, 0x10001, false, 0.0f};  // @ 0x825CB9F0

/** Uniform in [-1, 1), in steps of 2^-22. Inlined in the original. */
float RandomState::NextUniform() {
    const uint64_t product = static_cast<uint64_t>(m_low) * 0x5CDCFAA7u + m_carry;
    m_low = static_cast<uint32_t>(product);
    m_carry = static_cast<uint32_t>(product >> 32);
    return static_cast<float>(m_low & 0x7FFFFF) * (1.0f / 4194304.0f) - 1.0f;
}

/**
 * RandomState::NextNormal @ 0x8212B468 | size: 0x148 — polar Box-Muller, which makes two values at a time.
 * The original also takes a mean and a deviation but ignores them; the callers pass 0 and 1.
 */
float RandomState::NextNormal() {
    if (m_hasSpareNormal) {
        m_hasSpareNormal = false;
        return m_spareNormal;
    }

    float first;
    float second;
    float lengthSquared;
    do {
        first = NextUniform();
        second = NextUniform();
        lengthSquared = second * second + first * first;
    } while (lengthSquared >= 1.0f || lengthSquared == 0.0f);

    const float scale = std::sqrt(std::log(lengthSquared) / lengthSquared * -2.0f);
    m_hasSpareNormal = true;
    m_spareNormal = scale * first;
    return scale * second;
}

/** cmNoise::GetFloat @ 0x8227C3B8 */
void cmNoise::GetFloat(float* pOut) {
    *pOut = s_random.NextUniform();
}

/** cmVectorNoise::GetVector @ 0x8227C418 */
void cmVectorNoise::GetVector(cmVec4* pOut) {
    pOut->x = s_random.NextUniform();
    pOut->y = s_random.NextUniform();
    pOut->z = s_random.NextUniform();
}

/** cmSphericalNoise::GetVector @ 0x8227C4F8 */
void cmSphericalNoise::GetVector(cmVec4* pOut) {
    do {
        pOut->x = s_random.NextUniform();
        pOut->y = s_random.NextUniform();
        pOut->z = s_random.NextUniform();
    } while (cmDot3(*pOut, *pOut) > 1.0f);
}

/** cmGNoise::GetFloat @ 0x8227C5F0 */
void cmGNoise::GetFloat(float* pOut) {
    *pOut = s_random.NextNormal();
}

/** cmVectorGNoise::GetVector @ 0x8227C638 */
void cmVectorGNoise::GetVector(cmVec4* pOut) {
    pOut->x = s_random.NextNormal();
    pOut->y = s_random.NextNormal();
    pOut->z = s_random.NextNormal();
}

}  // namespace rage
