/**
 * rage_cm_approach.cpp — operators that move a value towards a target over time.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage_cm_state.hpp"

#include "rage/animation/anim_math.hpp"
#include "rage/debug_log.h"
#include "rage/math/rounded_product.hpp"
#include "rage/math/scaled_sum.hpp"

#include <cmath>

float ph_ClampAndSin(float t);  // @ 0x820CB6A0  sin(t * pi/2), clamped outside [0, 1]

namespace rage {

// ── Steps ────────────────────────────────────────────────────────────────────────────────────────────────────────────
//
// Each returns whether the target was reached; no operator uses it.

static bool IsSamePlace(const cmVec4& a, const cmVec4& b) {
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

/** StepLinear @ 0x82277CD8 | size: 0x60 */
static bool StepLinear(float* pCurrent, float target, float rate, float timeStep) {
    const float step = rate * timeStep;
    const float distance = std::fabs(*pCurrent - target);
    if (step >= distance) {
        *pCurrent = target;
        return true;
    }
    *pCurrent = std::fma(target - *pCurrent, step / distance, *pCurrent);
    return *pCurrent == target;
}

/** StepLinear @ 0x82277D38 | size: 0xF0 */
static bool StepLinear(cmVec4* pCurrent, const cmVec4& target, float rate, float timeStep) {
    const float step = rate * timeStep;
    const float distance = cmLength(*pCurrent - target);
    if (step >= distance) {
        *pCurrent = target;
        return true;
    }
    *pCurrent = AddScaled(*pCurrent, target - *pCurrent, step / distance);
    return IsSamePlace(*pCurrent, target);
}

// Step length that grows with distance^0.75.
static float GetPowerStep(float distance, float rate, float timeStep) {
    return static_cast<float>(std::pow(static_cast<double>(distance), 0.75)) * rate * timeStep;
}

/** StepPower @ 0x82277AC8 | size: 0xB0 */
static bool StepPower(float* pCurrent, float target, float rate, float timeStep) {
    const float distance = std::fabs(*pCurrent - target);
    const float step = GetPowerStep(distance, rate, timeStep);
    if (step > distance) {
        *pCurrent = target;
        return true;
    }
    *pCurrent += target > *pCurrent ? step : -step;
    return *pCurrent == target;
}

/** StepPower @ 0x82277B78 | size: 0x160 */
static bool StepPower(cmVec4* pCurrent, const cmVec4& target, float rate, float timeStep) {
    const float distance = cmLength(*pCurrent - target);
    const float step = GetPowerStep(distance, rate, timeStep);
    if (step >= distance) {
        *pCurrent = target;
        return true;
    }
    *pCurrent = AddScaled(*pCurrent, target - *pCurrent, step / distance);
    return IsSamePlace(*pCurrent, target);
}

// ── Continuous approaches ────────────────────────────────────────────────────────────────────────────────────────────

/** cmApproachOperator::AllocateState @ 0x82278A18 | size: 0xC4 — does not free the values it had. */
void cmApproachOperator::AllocateState() {
    m_pState = cmNewValue(m_outputType);
    m_pOutput = cmNewValue(m_outputType);
}

/** cmApproachOperator::Update @ 0x82278B90 | size: 0x104 */
void cmApproachOperator::Update() {
    const float timeStep = cmGetTimeStep();
    if (m_pState->m_dim == CM_DIM_VECTOR) {
        const cmVec4 target = m_aPorts[1].GetVector();
        StepLinear(&m_pState->m_vector, target, m_aPorts[2].GetFloat(), timeStep);
    } else if (m_pState->m_dim == CM_DIM_FLOAT) {
        float current = m_pState->m_float;
        const float target = m_aPorts[1].GetFloat();
        const float rate = m_aPorts[2].GetFloat();
        if (current < target) {
            current = std::fma(rate, timeStep, current);
            if (current > target) {
                current = target;
            }
        } else if (current > target) {
            current = std::fma(-rate, timeStep, current);
            if (current < target) {
                current = target;
            }
        }
        m_pState->m_float = current;
    }
}

/** cmApproachOperator::RegisterPorts @ 0x82262B20 */
void cmApproachOperator::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_FLOAT, CM_DIM_FLOAT, CM_DIM_FLOAT}, CM_DIM_FLOAT},
        {{CM_DIM_VECTOR, CM_DIM_VECTOR, CM_DIM_FLOAT}, CM_DIM_VECTOR},
    };
    ChooseSignature(kSignatures);
}

/** cmPowerApproach::Update @ 0x82278D70 | size: 0xE8 */
void cmPowerApproach::Update() {
    const float timeStep = cmGetTimeStep();
    if (m_pState->m_dim == CM_DIM_VECTOR) {
        cmVec4 current = m_pState->m_vector;
        const cmVec4 target = m_aPorts[1].GetVector();
        StepPower(&current, target, m_aPorts[2].GetFloat(), timeStep);
        m_pState->m_vector = current;
    } else if (m_pState->m_dim == CM_DIM_FLOAT) {
        float current = m_pState->m_float;
        const float target = m_aPorts[1].GetFloat();
        StepPower(&current, target, m_aPorts[2].GetFloat(), timeStep);
        m_pState->m_float = current;
    }
}

// Shared by the two angle approaches.
static const cmPortSignature kAngleSignatures[] = {
    {{CM_DIM_FLOAT, CM_DIM_FLOAT, CM_DIM_FLOAT}, CM_DIM_FLOAT},
};

/** cmAngleLinearApproach::Update @ 0x82278F10 | size: 0xD8 */
void cmAngleLinearApproach::Update() {
    if (m_pState->m_dim != CM_DIM_FLOAT) {
        return;
    }
    float current = m_pState->m_float;
    const float target = m_aPorts[1].GetFloat();
    const float step = RoundedProduct(m_aPorts[2].GetFloat(), cmGetTimeStep());
    const float difference = Angle_Wrap(current - target);
    if (difference < 0.0f) {
        current = -difference < step ? target : current + step;
    } else if (difference > 0.0f) {
        current = difference < step ? target : current - step;
    }
    m_pState->m_float = Angle_Wrap(current);
}

/** cmAngleLinearApproach::RegisterPorts @ 0x82262620 */
void cmAngleLinearApproach::RegisterPorts() {
    ChooseSignature(kAngleSignatures);
}

/** cmAnglePowerApproach::Update @ 0x82278E58 | size: 0xB4 */
void cmAnglePowerApproach::Update() {
    if (m_pState->m_dim != CM_DIM_FLOAT) {
        return;
    }
    const float current = m_pState->m_float;
    const float target = m_aPorts[1].GetFloat();
    const float rate = m_aPorts[2].GetFloat();
    float turn = 0.0f;
    StepPower(&turn, Angle_Wrap(target - current), rate, cmGetTimeStep());
    m_pState->m_float = Angle_Wrap(current + turn);
}

/** cmAnglePowerApproach::RegisterPorts @ 0x82262620 */
void cmAnglePowerApproach::RegisterPorts() {
    ChooseSignature(kAngleSignatures);
}

// ── Approaches that pause ────────────────────────────────────────────────────────────────────────────────────────────

/** cmPauseApproach::Start @ 0x822791B8 | size: 0x10 */
void cmPauseApproach::Start() {
    m_pauseLeft = 0.0f;
    cmBufferedOperator::Start();
}

template <class Condition>
void cmPauseApproach::UpdateWith(Condition shouldFollow) {
    const float timeStep = cmGetTimeStep();
    const float current = m_pState->m_float;    // read before the ports are evaluated
    const float input = m_aPorts[0].GetFloat();
    const float pause = m_aPorts[1].GetFloat();
    const float rate = m_aPorts[2].GetFloat();
    if (shouldFollow(input, current)) {
        m_pState->m_float = input;
        m_pauseLeft = pause;
    } else if (m_pauseLeft > 0.0f) {
        m_pauseLeft -= timeStep;
    } else {
        float value = m_pState->m_float;
        StepLinear(&value, input, rate, timeStep);
        m_pState->m_float = value;
    }
}

/** cmMinPauseApproach::Update @ 0x82278FE8 | size: 0xE8 */
void cmMinPauseApproach::Update() {
    UpdateWith([](float input, float current) { return input <= current; });
}

/** cmMaxPauseApproach::Update @ 0x822790D0 | size: 0xE8 */
void cmMaxPauseApproach::Update() {
    UpdateWith([](float input, float current) { return input >= current; });
}

/** cmExpandPauseApproach::Update @ 0x822791C8 | size: 0x110 */
void cmExpandPauseApproach::Update() {
    UpdateWith([](float input, float current) {
        return input * current > 0.0f && std::fabs(input) >= std::fabs(current);
    });
}

/** cmPauseApproach::RegisterPorts @ 0x82262B98 */
void cmPauseApproach::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_FLOAT, CM_DIM_FLOAT, CM_DIM_FLOAT}, CM_DIM_FLOAT},
        {{CM_DIM_VECTOR, CM_DIM_FLOAT, CM_DIM_FLOAT}, CM_DIM_VECTOR},
    };
    ChooseSignature(kSignatures);
}

// ── cmApproach2 ──────────────────────────────────────────────────────────────────────────────────────────────────────

static constexpr float kPi = 3.1415927f;     // @ 0x82079B30
static constexpr float kTwoPi = 6.2831855f;  // @ 0x8202C02C

/** cmApproach2::EvaluateVector @ 0x82279568 | size: 0xA0 — writes nothing for angles. */
void cmApproach2::EvaluateVector(cmVec4* pOut) {
    EnsureStarted();
    if (!m_isAngle) {
        const cmVec4 target = m_aPorts[1].GetVector();
        const cmVec4 start = m_pStartValue->m_vector;
        *pOut = AddScaled(start, target - start, GetEasedTime());
    }
}

/**
 * cmApproach2::EvaluateFloat @ 0x82279608 | size: 0xE8
 *
 * Angles are expected in [0, 2 pi] and take the shorter arc. The result can leave that range: the original calls the
 * range wrap at 0x821129D0 only after storing the value, and drops what it returns.
 */
void cmApproach2::EvaluateFloat(float* pOut) {
    EnsureStarted();
    const float t = GetEasedTime();
    const float start = m_pStartValue->m_float;
    float target = m_aPorts[1].GetFloat();
    if (m_isAngle) {
        if (start < kPi && target > start + kPi) {
            target -= kTwoPi;
        } else if (start > kPi && target < start - kPi) {
            target += kTwoPi;
        }
    }
    *pOut = std::fma(target - start, t, start);
}

/** cmApproach2::Start @ 0x822793C8 | size: 0x50 */
void cmApproach2::Start() {
    m_time = 0.0f;
    m_pStartValue->SetFromPort(m_aPorts[0]);
    m_flags |= kStarted;
}

/** cmApproach2::TransformState @ 0x82279418 */
void cmApproach2::TransformState(const Matrix34* pMatrix) {
    TransformValue(m_pStartValue, pMatrix);
}

/** cmApproach2::Update @ 0x82279428 | size: 0x80 */
void cmApproach2::Update() {
    m_time = cmSaturate(m_time + cmGetTimeStep() / m_aPorts[2].GetFloat());
}

/** cmApproach2::RegisterPorts @ 0x82262B20 */
void cmApproach2::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_FLOAT, CM_DIM_FLOAT, CM_DIM_FLOAT}, CM_DIM_FLOAT},
        {{CM_DIM_VECTOR, CM_DIM_VECTOR, CM_DIM_FLOAT}, CM_DIM_VECTOR},
    };
    ChooseSignature(kSignatures);
}

/** cmApproach2::AllocateState @ 0x82279348 | size: 0x7C */
void cmApproach2::AllocateState() {
    m_pStartValue = cmNewValue(m_outputType);  // does not free the last one
}

/** cmApproach2::GetEasedTime @ 0x822794A8 | size: 0xC0 — unknown ease types act as kLinear. */
float cmApproach2::GetEasedTime() const {
    switch (m_ease) {
    case kLinear:
        return m_time;
    case kEaseIn:
        return cmEaseIn(m_time);
    case kEaseOut:
        return ph_ClampAndSin(m_time);
    case kEaseInOut:
        return cmEaseInOut(m_time);
    default:
        rage_DebugLog("Error: Invalid ease type");
        return m_time;
    }
}

}  // namespace rage
