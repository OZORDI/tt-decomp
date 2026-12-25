/**
 * rage_cm_arithmetic.cpp — scalar maths, interpolation and noise operators.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage_cm_math.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/math/scaled_sum.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

float ph_ClampAndSin(float t);  // @ 0x820CB6A0  sin(t * pi/2), clamped outside [0, 1]

namespace rage {

static constexpr float kPi = 3.1415927f;     // @ 0x82079B30
static constexpr float kTwoPi = 6.2831855f;  // @ 0x82079D30, a double there

// ── Helpers ───────────────────────────────────────────────────────────────────────────────────────────────────────────

static float Max(float a, float b) {
    return a - b >= 0.0f ? a : b;
}

static float Min(float a, float b) {
    return a - b >= 0.0f ? b : a;
}

// Where value lies between minimum (0) and maximum (1), not clamped.
static float Range(float value, float minimum, float maximum) {
    return minimum == maximum ? 1.0f : (value - minimum) / (maximum - minimum);
}

static float ClampRange(float value, float minimum, float maximum) {
    if (value <= minimum) {
        return 0.0f;
    }
    if (value >= maximum) {
        return 1.0f;
    }
    return (value - minimum) / (maximum - minimum);
}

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

/** cmAdd::EvaluateVector @ 0x8227B158 */
void cmAdd::EvaluateVector(cmVec4* pOut) {
    *pOut = m_aPorts[0].GetVector() + m_aPorts[1].GetVector();
}

/** cmAdd::EvaluateFloat @ 0x8227B100 */
void cmAdd::EvaluateFloat(float* pOut) {
    *pOut = m_aPorts[0].GetFloat() + m_aPorts[1].GetFloat();
}

/** cmAdd::EvaluateInteger @ 0x8227B0C8 */
void cmAdd::EvaluateInteger(int32_t* pOut) {
    *pOut = m_aPorts[0].GetInt() + m_aPorts[1].GetInt();
}

/** cmSubtract::EvaluateVector @ 0x8227B250 */
void cmSubtract::EvaluateVector(cmVec4* pOut) {
    *pOut = m_aPorts[0].GetVector() - m_aPorts[1].GetVector();
}

/** cmSubtract::EvaluateFloat @ 0x8227B1F8 */
void cmSubtract::EvaluateFloat(float* pOut) {
    *pOut = m_aPorts[0].GetFloat() - m_aPorts[1].GetFloat();
}

/** cmSubtract::EvaluateInteger @ 0x8227B1C0 */
void cmSubtract::EvaluateInteger(int32_t* pOut) {
    *pOut = m_aPorts[0].GetInt() - m_aPorts[1].GetInt();
}

/** cmMultiply::EvaluateFloat @ 0x8227B2F0 */
void cmMultiply::EvaluateFloat(float* pOut) {
    *pOut = m_aPorts[0].GetFloat() * m_aPorts[1].GetFloat();
}

/** cmMultiply::EvaluateInteger @ 0x8227B2B8 */
void cmMultiply::EvaluateInteger(int32_t* pOut) {
    *pOut = m_aPorts[0].GetInt() * m_aPorts[1].GetInt();
}

/** cmDivide::EvaluateFloat @ 0x8227B398 */
void cmDivide::EvaluateFloat(float* pOut) {
    *pOut = m_aPorts[0].GetFloat() / m_aPorts[1].GetFloat();
}

/** cmDivide::EvaluateInteger @ 0x8227B348 */
void cmDivide::EvaluateInteger(int32_t* pOut) {
    *pOut = m_aPorts[0].GetInt() / m_aPorts[1].GetInt();
}

/** cmModulo::EvaluateFloat @ 0x8227B448 */
void cmModulo::EvaluateFloat(float* pOut) {
    *pOut = static_cast<float>(std::fmod(m_aPorts[0].GetFloat(), m_aPorts[1].GetFloat()));
}

/** cmModulo::EvaluateInteger @ 0x8227B3F0 */
void cmModulo::EvaluateInteger(int32_t* pOut) {
    *pOut = m_aPorts[0].GetInt() % m_aPorts[1].GetInt();
}

/** cmNegate::EvaluateVector @ 0x8227B518 */
void cmNegate::EvaluateVector(cmVec4* pOut) {
    *pOut = m_aPorts[0].GetVector() * -1.0f;
}

/** cmNegate::EvaluateFloat @ 0x8227B4E0 */
void cmNegate::EvaluateFloat(float* pOut) {
    *pOut = -m_aPorts[0].GetFloat();
}

/** cmNegate::EvaluateInteger @ 0x8227B4A8 */
void cmNegate::EvaluateInteger(int32_t* pOut) {
    *pOut = -m_aPorts[0].GetInt();
}

/** cmInverse::EvaluateFloat @ 0x8227B6D8 */
void cmInverse::EvaluateFloat(float* pOut) {
    *pOut = 1.0f / m_aPorts[0].GetFloat();
}

/** cmAbs::EvaluateFloat @ 0x8227B758 */
void cmAbs::EvaluateFloat(float* pOut) {
    *pOut = std::fabs(m_aPorts[0].GetFloat());
}

/** cmAbs::EvaluateInteger @ 0x8227B718 */
void cmAbs::EvaluateInteger(int32_t* pOut) {
    const int32_t value = m_aPorts[0].GetInt();
    *pOut = value < 0 ? -value : value;
}

/** cmSign::EvaluateFloat @ 0x8227B7D8 */
void cmSign::EvaluateFloat(float* pOut) {
    *pOut = m_aPorts[0].GetFloat() >= 0.0f ? 1.0f : -1.0f;
}

/** cmSign::EvaluateInteger @ 0x8227B790 */
void cmSign::EvaluateInteger(int32_t* pOut) {
    *pOut = m_aPorts[0].GetInt() >= 0 ? 1 : -1;
}

/** cmMax::EvaluateFloat @ 0x8227B838 */
void cmMax::EvaluateFloat(float* pOut) {
    *pOut = Max(m_aPorts[0].GetFloat(), m_aPorts[1].GetFloat());
}

/** cmMax::EvaluateInteger @ 0x8227B898 */
void cmMax::EvaluateInteger(int32_t* pOut) {
    *pOut = std::max(m_aPorts[0].GetInt(), m_aPorts[1].GetInt());
}

/** cmMin::EvaluateFloat @ 0x8227B8E0 */
void cmMin::EvaluateFloat(float* pOut) {
    *pOut = Min(m_aPorts[0].GetFloat(), m_aPorts[1].GetFloat());
}

/** cmMin::EvaluateInteger @ 0x8227B940 */
void cmMin::EvaluateInteger(int32_t* pOut) {
    *pOut = std::min(m_aPorts[0].GetInt(), m_aPorts[1].GetInt());
}

/** cmSqrt::EvaluateFloat @ 0x8227C318 */
void cmSqrt::EvaluateFloat(float* pOut) {
    *pOut = std::sqrt(m_aPorts[0].GetFloat());
}

/** cmPow::EvaluateFloat @ 0x8227C358 */
void cmPow::EvaluateFloat(float* pOut) {
    *pOut = static_cast<float>(std::pow(m_aPorts[0].GetFloat(), m_aPorts[1].GetFloat()));
}

// ── Trigonometry ──────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmSine::EvaluateFloat @ 0x8227B578 */
void cmSine::EvaluateFloat(float* pOut) {
    *pOut = std::sin(m_aPorts[0].GetFloat());
}

/** cmCosine::EvaluateFloat @ 0x8227B5B8 */
void cmCosine::EvaluateFloat(float* pOut) {
    *pOut = std::cos(m_aPorts[0].GetFloat());
}

/** cmArcCosine::EvaluateFloat @ 0x8227B5F8 */
void cmArcCosine::EvaluateFloat(float* pOut) {
    *pOut = std::acos(m_aPorts[0].GetFloat());
}

/** cmTangent::EvaluateFloat @ 0x8227B638 */
void cmTangent::EvaluateFloat(float* pOut) {
    *pOut = std::tan(m_aPorts[0].GetFloat());
}

/** cmArcTangent::EvaluateFloat @ 0x8227B678 */
void cmArcTangent::EvaluateFloat(float* pOut) {
    *pOut = std::atan2(m_aPorts[0].GetFloat(), m_aPorts[1].GetFloat());
}

/** cmFOV::EvaluateFloat @ 0x8227C2A0 */
void cmFOV::EvaluateFloat(float* pOut) {
    const float distance = m_aPorts[0].GetFloat();
    const float size = m_aPorts[1].GetFloat();
    *pOut = 2.0f * std::atan2(size, 2.0f * distance);
}

/** cmAbsAngleDiff::EvaluateFloat @ 0x8227BF68 */
void cmAbsAngleDiff::EvaluateFloat(float* pOut) {
    const float difference = std::fabs(m_aPorts[0].GetFloat() - m_aPorts[1].GetFloat());
    const float angle = std::fmod(difference, kTwoPi);
    *pOut = angle > kPi ? kTwoPi - angle : angle;
}

/** cmAngleDiff::EvaluateFloat @ 0x8227BFF8 */
void cmAngleDiff::EvaluateFloat(float* pOut) {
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

/** cmLerp::EvaluateVector @ 0x8227BB48 */
void cmLerp::EvaluateVector(cmVec4* pOut) {
    const float weight = m_aPorts[0].GetFloat();
    if (IsNearZero(weight)) {
        *pOut = m_aPorts[1].GetVector();
    } else if (IsNearOne(weight)) {
        *pOut = m_aPorts[2].GetVector();
    } else {
        const cmVec4 to = m_aPorts[2].GetVector();
        const cmVec4 from = m_aPorts[1].GetVector();
        *pOut = AddScaled(from, to - from, weight);
    }
}

/** cmLerp::EvaluateFloat @ 0x8227BA78 */
void cmLerp::EvaluateFloat(float* pOut) {
    const float weight = m_aPorts[0].GetFloat();
    if (IsNearZero(weight)) {
        *pOut = m_aPorts[1].GetFloat();
    } else if (IsNearOne(weight)) {
        *pOut = m_aPorts[2].GetFloat();
    } else {
        const float to = m_aPorts[2].GetFloat();
        const float from = m_aPorts[1].GetFloat();
        *pOut = std::fma(to - from, weight, from);
    }
}

/** cmLerp::EvaluateInteger @ 0x8227B988 — truncates towards zero */
void cmLerp::EvaluateInteger(int32_t* pOut) {
    const float weight = m_aPorts[0].GetFloat();
    if (IsNearZero(weight)) {
        *pOut = m_aPorts[1].GetInt();
    } else if (IsNearOne(weight)) {
        *pOut = m_aPorts[2].GetInt();
    } else {
        const int32_t to = m_aPorts[2].GetInt();
        const int32_t from = m_aPorts[1].GetInt();
        *pOut = static_cast<int32_t>(std::fma(static_cast<float>(to - from), weight, static_cast<float>(from)));
    }
}

/** cmAngleLerp::EvaluateFloat @ 0x8227BC50 */
void cmAngleLerp::EvaluateFloat(float* pOut) {
    const float weight = m_aPorts[0].GetFloat();
    if (IsNearZero(weight)) {
        *pOut = m_aPorts[1].GetFloat();
    } else if (IsNearOne(weight)) {
        *pOut = m_aPorts[2].GetFloat();
    } else {
        const float to = m_aPorts[2].GetFloat();
        const float from = m_aPorts[1].GetFloat();
        *pOut = Angle_Wrap(std::fma(Angle_Wrap(to - from), weight, from));
    }
}

/** cmRange::EvaluateFloat @ 0x8227BD30 */
void cmRange::EvaluateFloat(float* pOut) {
    *pOut = Range(m_aPorts[0].GetFloat(), m_aPorts[1].GetFloat(), m_aPorts[2].GetFloat());
}

/** cmClampRange::EvaluateFloat @ 0x8227C0A8 */
void cmClampRange::EvaluateFloat(float* pOut) {
    *pOut = ClampRange(m_aPorts[0].GetFloat(), m_aPorts[1].GetFloat(), m_aPorts[2].GetFloat());
}

// Applies the lower limit first, so the upper one wins when they are crossed. A NaN value becomes the lower limit.
static float ClampFloat(float value, float minimum, float maximum) {
    const float raised = value >= minimum ? value : minimum;
    return raised >= maximum ? maximum : raised;
}

/** cmClamp::EvaluateVector @ 0x8227BEA0 */
void cmClamp::EvaluateVector(cmVec4* pOut) {
    const cmVec4 value = m_aPorts[0].GetVector();
    const cmVec4 minimum = m_aPorts[1].GetVector();
    const cmVec4 maximum = m_aPorts[2].GetVector();
    pOut->x = ClampFloat(value.x, minimum.x, maximum.x);
    pOut->y = ClampFloat(value.y, minimum.y, maximum.y);
    pOut->z = ClampFloat(value.z, minimum.z, maximum.z);
}

/** cmClamp::EvaluateFloat @ 0x8227BE20 */
void cmClamp::EvaluateFloat(float* pOut) {
    *pOut = ClampFloat(m_aPorts[0].GetFloat(), m_aPorts[1].GetFloat(), m_aPorts[2].GetFloat());
}

/** cmClamp::EvaluateInteger @ 0x8227BDB8 — unlike the other forms, the lower limit wins when they are crossed */
void cmClamp::EvaluateInteger(int32_t* pOut) {
    const int32_t maximum = m_aPorts[2].GetInt();
    const int32_t minimum = m_aPorts[1].GetInt();
    const int32_t value = m_aPorts[0].GetInt();
    if (value < minimum) {
        *pOut = minimum;
    } else {
        *pOut = std::min(value, maximum);
    }
}

/** cmSlowIn::EvaluateFloat @ 0x8227C150 */
void cmSlowIn::EvaluateFloat(float* pOut) {
    *pOut = cmEaseIn(cmSaturate(m_aPorts[0].GetFloat()));
}

/** cmSlowOut::EvaluateFloat @ 0x8227C1A8 */
void cmSlowOut::EvaluateFloat(float* pOut) {
    *pOut = ph_ClampAndSin(cmSaturate(m_aPorts[0].GetFloat()));
}

/** cmSlowInOut::EvaluateFloat @ 0x8227C248 */
void cmSlowInOut::EvaluateFloat(float* pOut) {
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
 * RandomNormal @ 0x8212B468 | size: 0x148 — normally distributed: polar Box-Muller, which makes two values at a time.
 * The original also takes a mean and a deviation but ignores them; the callers pass 0 and 1.
 */
static float RandomNormal() {
    if (s_random.m_hasSpareNormal) {
        s_random.m_hasSpareNormal = false;
        return s_random.m_spareNormal;
    }

    float first;
    float second;
    float lengthSquared;
    do {
        first = s_random.NextUniform();
        second = s_random.NextUniform();
        lengthSquared = std::fma(second, second, first * first);    // near 1, the logarithm shows a last digit
    } while (lengthSquared >= 1.0f || lengthSquared == 0.0f);

    const float logarithm = static_cast<float>(std::log(static_cast<double>(lengthSquared)));
    const float scale = std::sqrt(logarithm / lengthSquared * -2.0f);
    s_random.m_hasSpareNormal = true;
    s_random.m_spareNormal = scale * first;
    return scale * second;
}

/** cmNoise::EvaluateFloat @ 0x8227C3B8 */
void cmNoise::EvaluateFloat(float* pOut) {
    *pOut = s_random.NextUniform();
}

/** cmVectorNoise::EvaluateVector @ 0x8227C418 */
void cmVectorNoise::EvaluateVector(cmVec4* pOut) {
    pOut->x = s_random.NextUniform();
    pOut->y = s_random.NextUniform();
    pOut->z = s_random.NextUniform();
}

/** cmSphericalNoise::EvaluateVector @ 0x8227C4F8 */
void cmSphericalNoise::EvaluateVector(cmVec4* pOut) {
    do {
        pOut->x = s_random.NextUniform();
        pOut->y = s_random.NextUniform();
        pOut->z = s_random.NextUniform();
    } while (cmDot3(*pOut, *pOut) > 1.0f);
}

/** cmGNoise::EvaluateFloat @ 0x8227C5F0 */
void cmGNoise::EvaluateFloat(float* pOut) {
    *pOut = RandomNormal();
}

/** cmVectorGNoise::EvaluateVector @ 0x8227C638 */
void cmVectorGNoise::EvaluateVector(cmVec4* pOut) {
    pOut->x = RandomNormal();
    pOut->y = RandomNormal();
    pOut->z = RandomNormal();
}

}  // namespace rage
