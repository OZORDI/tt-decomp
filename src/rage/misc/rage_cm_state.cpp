/**
 * rage_cm_state.cpp — operators that keep state between updates.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage_cm_state.hpp"

#include "rage/math/scaled_sum.hpp"
#include "rage/time_manager.hpp"

namespace rage {

// ── cmBufferedOperator ───────────────────────────────────────────────────────────────────────────────────────────────

template <class Ports>
void cmBufferedOperator<Ports>::EvaluatePointer(void** ppOut) {
    this->EnsureStarted();
    *ppOut = m_pOutput->m_pointer;
}

template <class Ports>
void cmBufferedOperator<Ports>::EvaluateVector(cmVec4* pOut) {
    this->EnsureStarted();
    *pOut = m_pOutput->m_vector;
}

template <class Ports>
void cmBufferedOperator<Ports>::EvaluateBool(bool* pOut) {
    this->EnsureStarted();
    *pOut = m_pOutput->m_bool;
}

template <class Ports>
void cmBufferedOperator<Ports>::EvaluateFloat(float* pOut) {
    this->EnsureStarted();
    *pOut = m_pOutput->m_float;
}

template <class Ports>
void cmBufferedOperator<Ports>::EvaluateInteger(int32_t* pOut) {
    this->EnsureStarted();
    *pOut = m_pOutput->m_int;
}

// The original transforms the output first for two and three ports. The two values do not depend on each other.
template <class Ports>
void cmBufferedOperator<Ports>::TransformState(const Matrix34* pMatrix) {
    this->TransformValue(m_pState, pMatrix);
    this->TransformValue(m_pOutput, pMatrix);
}

template <class Ports>
void cmBufferedOperator<Ports>::CommitState() {
    m_pOutput->SetFromPort(cmNodePort(m_pState));
}

/** Replaces a value by a new one of the given type. Expanded inline in the original. */
static void RenewValue(cmValue** ppValue, int32_t type) {
    delete *ppValue;
    *ppValue = cmNewValue(type);
}

template <class Ports>
void cmBufferedOperator<Ports>::AllocateState() {
    RenewValue(&m_pState, this->m_outputType);
    RenewValue(&m_pOutput, this->m_outputType);
}

/**
 * cmBufferedOperator::Start @ 0x82271188, 0x82271468, 0x82278AE0 for one, two and three ports
 * With several ports, a is the initial value. An operator of one port starts from zero.
 */
template <class Ports>
void cmBufferedOperator<Ports>::Start() {
    if constexpr (Ports::kNumPorts == 1) {
        m_pState->Reset();
        m_pOutput->Reset();
    } else {
        m_pState->SetFromPort(this->m_aPorts[0]);
        cmBufferedOperator::CommitState();  // not a virtual call
    }
    this->m_flags |= cmOperator::kStarted;
}

template class cmBufferedOperator<cmUnaryOperator>;
template class cmBufferedOperator<cmBinaryOperator>;
template class cmBufferedOperator<cmNaryOperator<3>>;

// ── cmMemory ─────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmMemory::RegisterPorts @ 0x82262960 */
void cmMemory::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_FLOAT, CM_DIM_FLOAT, CM_DIM_NONE}, CM_DIM_FLOAT},
        {{CM_DIM_INT, CM_DIM_INT, CM_DIM_NONE}, CM_DIM_INT},
        {{CM_DIM_BOOL, CM_DIM_BOOL, CM_DIM_NONE}, CM_DIM_BOOL},
        {{CM_DIM_VECTOR, CM_DIM_VECTOR, CM_DIM_NONE}, CM_DIM_VECTOR},
        {{CM_DIM_POINTER, CM_DIM_POINTER, CM_DIM_NONE}, CM_DIM_POINTER},
    };
    ChooseSignature(kSignatures);
}

// ── Integration and differentiation ──────────────────────────────────────────────────────────────────────────────────

// Adds rate * time step to a float or vector; other types are left alone.
static void Integrate(cmValue* pValue, int32_t type, const cmNodePort& rate) {
    if (type == CM_DIM_FLOAT) {
        pValue->m_float += rate.GetFloat() * cmGetTimeStep();
    } else if (type == CM_DIM_VECTOR) {
        pValue->m_vector = AddScaled(pValue->m_vector, rate.GetVector(), cmGetTimeStep());
    }
}

/** cmIntegrate::Update @ 0x82278420 | size: 0xF0 */
void cmIntegrate::Update() {
    Integrate(m_pState, m_aPorts[0].GetDim(), m_aPorts[1]);
}

/** cmIntegrate::RegisterPorts @ 0x82262A60 */
void cmIntegrate::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_FLOAT, CM_DIM_FLOAT, CM_DIM_NONE}, CM_DIM_FLOAT},
        {{CM_DIM_VECTOR, CM_DIM_VECTOR, CM_DIM_NONE}, CM_DIM_VECTOR},
    };
    ChooseSignature(kSignatures);
}

// Shared by cmIntegrate0, cmDifferential and cmDifferentiate.
static const cmPortSignature kFloatOrVectorSignatures[] = {
    {{CM_DIM_FLOAT, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_FLOAT},
    {{CM_DIM_VECTOR, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_VECTOR},
};

/** cmIntegrate0::Update @ 0x82278510 | size: 0xCC */
void cmIntegrate0::Update() {
    Integrate(m_pState, m_outputType, m_aPorts[0]);
}

/** cmIntegrate0::RegisterPorts @ 0x822628E0 */
void cmIntegrate0::RegisterPorts() {
    ChooseSignature(kFloatOrVectorSignatures);
}

/** cmDifferential::EvaluateVector @ 0x82277E78 | size: 0x74 */
void cmDifferential::EvaluateVector(cmVec4* pOut) {
    *pOut = m_aPorts[0].GetVector() * cmGetTimeStep();
}

/** cmDifferential::EvaluateFloat @ 0x82277E28 | size: 0x50 */
void cmDifferential::EvaluateFloat(float* pOut) {
    *pOut = m_aPorts[0].GetFloat() * g_timeManager.m_frameTime * g_cm_timeScale;
}

/** cmDifferential::RegisterPorts @ 0x822628E0 */
void cmDifferential::RegisterPorts() {
    ChooseSignature(kFloatOrVectorSignatures);
}

// ── Timers ───────────────────────────────────────────────────────────────────────────────────────────────────────────

// Writes the timer result in the type of the operator.
static void SetTimerResult(cmValue* pValue, int32_t type, float elapsed, float duration) {
    if (type == CM_DIM_FLOAT) {
        pValue->m_float = elapsed / duration;
    } else if (type == CM_DIM_BOOL) {
        pValue->m_bool = elapsed >= duration;
    }
}

/** cmTimer::Start @ 0x822785E0 | size: 0x4C */
void cmTimer::Start() {
    cmBufferedOperator::Start();
    m_elapsed = 0.0f;
}

/** cmTimer::Update @ 0x82278630 | size: 0xC8 */
void cmTimer::Update() {
    if (m_useTimeScale) {
        m_elapsed += g_timeManager.m_frameTime * g_cm_timeScale;
    } else {
        m_elapsed += g_timeManager.m_realFrameTime;
    }
    SetTimerResult(m_pState, m_outputType, m_elapsed, m_aPorts[0].GetFloat());
}

// a: the duration. The timers with and without the time scale differ only in the constructor.
static const cmPortSignature kElapsedFractionSignatures[] = {
    {{CM_DIM_FLOAT, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_FLOAT},
};
static const cmPortSignature kIsElapsedSignatures[] = {
    {{CM_DIM_FLOAT, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_BOOL},
};

/** cmNormalizedTimer::RegisterPorts @ 0x822623F8 */
void cmNormalizedTimer::RegisterPorts() {
    ChooseSignature(kElapsedFractionSignatures);
}

/** cmUnwarpedNormalizedTimer::RegisterPorts @ 0x822623F8 */
void cmUnwarpedNormalizedTimer::RegisterPorts() {
    ChooseSignature(kElapsedFractionSignatures);
}

/** cmAlarmTimer::RegisterPorts @ 0x82262AE0 */
void cmAlarmTimer::RegisterPorts() {
    ChooseSignature(kIsElapsedSignatures);
}

/** cmUnwarpedAlarmTimer::RegisterPorts @ 0x82262AE0 */
void cmUnwarpedAlarmTimer::RegisterPorts() {
    ChooseSignature(kIsElapsedSignatures);
}

/** cmResettableTimer::Start @ 0x822786F8 | size: 0x38 — the output starts as the duration, not as zero. */
void cmResettableTimer::Start() {
    cmBufferedOperator::Start();
    m_elapsed = 0.0f;
}

/** cmResettableTimer::Update @ 0x82278730 | size: 0xC4 */
void cmResettableTimer::Update() {
    m_elapsed += g_timeManager.m_frameTime * g_cm_timeScale;
    const float duration = m_aPorts[0].GetFloat();
    if (m_aPorts[1].GetBool()) {
        m_elapsed = 0.0f;
    }
    SetTimerResult(m_pState, m_outputType, m_elapsed, duration);
}

/** cmResettableTimer::RegisterPorts @ 0x82277988 */
void cmResettableTimer::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_FLOAT, CM_DIM_BOOL, CM_DIM_NONE}, CM_DIM_FLOAT},
    };
    ChooseSignature(kSignatures);
}

// ── Change detection ─────────────────────────────────────────────────────────────────────────────────────────────────

/** cmPreviousValueOperator::Start @ 0x82278018 | size: 0x50 */
void cmPreviousValueOperator::Start() {
    m_pPrevious->Reset();
    m_isFirstUpdate = true;
    cmBufferedOperator::Start();
}

/** cmPreviousValueOperator::AllocateState @ 0x82278168 | size: 0xB8 */
void cmPreviousValueOperator::AllocateState() {
    m_pPrevious = cmNewValue(m_aPorts[0].GetDim());  // does not free the last one
    cmBufferedOperator::AllocateState();
}

/** cmChanged::Update @ 0x82277EF0 | size: 0x128 */
void cmChanged::Update() {
    switch (m_aPorts[0].GetDim()) {
    case CM_DIM_INT: {
        const int32_t value = m_aPorts[0].GetInt();
        m_pState->m_bool = !m_isFirstUpdate && value != m_pPrevious->m_int;
        m_pPrevious->m_int = value;
        break;
    }
    case CM_DIM_BOOL: {
        const bool value = m_aPorts[0].GetBool();
        m_pState->m_bool = !m_isFirstUpdate && value != m_pPrevious->m_bool;
        m_pPrevious->m_bool = value;
        break;
    }
    case CM_DIM_POINTER: {
        void* const pValue = m_aPorts[0].GetPointer();
        m_pState->m_bool = !m_isFirstUpdate && pValue != m_pPrevious->m_pointer;
        m_pPrevious->m_pointer = pValue;
        break;
    }
    default:
        break;
    }
    m_isFirstUpdate = false;
}

/** cmChanged::RegisterPorts @ 0x822778B8 */
void cmChanged::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_INT, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_BOOL},
        {{CM_DIM_POINTER, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_BOOL},
        {{CM_DIM_BOOL, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_BOOL},
    };
    ChooseSignature(kSignatures);
}

// Shared by cmTurnsOn and cmTurnsOff.
static const cmPortSignature kBoolSignatures[] = {
    {{CM_DIM_BOOL, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_BOOL},
};

/** cmTurnsOn::Update @ 0x82278068 | size: 0x78 */
void cmTurnsOn::Update() {
    const bool value = m_aPorts[0].GetBool();
    m_pState->m_bool = !m_isFirstUpdate && value && !m_pPrevious->m_bool;
    m_pPrevious->m_bool = value;
    m_isFirstUpdate = false;
}

/** cmTurnsOn::RegisterPorts @ 0x82277948 */
void cmTurnsOn::RegisterPorts() {
    ChooseSignature(kBoolSignatures);
}

/** cmTurnsOff::Update @ 0x822780E0 | size: 0x78 */
void cmTurnsOff::Update() {
    const bool value = m_aPorts[0].GetBool();
    m_pState->m_bool = !m_isFirstUpdate && !value && m_pPrevious->m_bool;
    m_pPrevious->m_bool = value;
    m_isFirstUpdate = false;
}

/** cmTurnsOff::RegisterPorts @ 0x82277948 */
void cmTurnsOff::RegisterPorts() {
    ChooseSignature(kBoolSignatures);
}

/** cmDifferentiate::Start @ 0x82278220 | size: 0x50 */
void cmDifferentiate::Start() {
    cmBufferedOperator::Start();
    m_pPrevious->Reset();
    m_isFirstUpdate = true;
}

/** cmDifferentiate::TransformState @ 0x82278270 | size: 0x60 */
void cmDifferentiate::TransformState(const Matrix34* pMatrix) {
    TransformValue(m_pPrevious, pMatrix);
    cmBufferedOperator::TransformState(pMatrix);
}

/** cmDifferentiate::Update @ 0x822782D0 | size: 0x14C */
void cmDifferentiate::Update() {
    if (m_outputType == CM_DIM_FLOAT) {
        const float value = m_aPorts[0].GetFloat();
        m_pState->m_float = m_isFirstUpdate ? 0.0f : (value - m_pPrevious->m_float) / cmGetTimeStep();
        m_pPrevious->m_float = value;
    } else if (m_outputType == CM_DIM_VECTOR) {
        const cmVec4 value = m_aPorts[0].GetVector();
        m_pState->m_vector =
            m_isFirstUpdate ? cmVec4() : (value - m_pPrevious->m_vector) * (1.0f / cmGetTimeStep());
        m_pPrevious->m_vector = value;
    }
    m_isFirstUpdate = false;
}

/** cmDifferentiate::RegisterPorts @ 0x822628E0 */
void cmDifferentiate::RegisterPorts() {
    ChooseSignature(kFloatOrVectorSignatures);
}

// ── cmCapture ────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmCapture::EvaluatePointer @ 0x822789C8 | size: 0x50 */
void cmCapture::EvaluatePointer(void** ppOut) {
    EnsureStarted();
    *ppOut = m_pCaptured->m_pointer;
}

/** cmCapture::EvaluateVector @ 0x82278928 | size: 0x50 */
void cmCapture::EvaluateVector(cmVec4* pOut) {
    EnsureStarted();
    *pOut = m_pCaptured->m_vector;
}

/** cmCapture::EvaluateBool @ 0x82278978 | size: 0x50 */
void cmCapture::EvaluateBool(bool* pOut) {
    EnsureStarted();
    *pOut = m_pCaptured->m_bool;
}

/** cmCapture::EvaluateFloat @ 0x822788D8 | size: 0x50 */
void cmCapture::EvaluateFloat(float* pOut) {
    EnsureStarted();
    *pOut = m_pCaptured->m_float;
}

/** cmCapture::EvaluateInteger @ 0x822789C8 | size: 0x50 */
void cmCapture::EvaluateInteger(int32_t* pOut) {
    EnsureStarted();
    *pOut = m_pCaptured->m_int;
}

/** cmCapture::Start @ 0x82278880 | size: 0x44 */
void cmCapture::Start() {
    m_pCaptured->SetFromPort(m_aPorts[0]);
    m_flags |= kStarted;
}

/** cmCapture::TransformState @ 0x822788C8 */
void cmCapture::TransformState(const Matrix34* pMatrix) {
    TransformValue(m_pCaptured, pMatrix);
}

/** cmCapture::RegisterPorts @ 0x822779C8 */
void cmCapture::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_BOOL, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_BOOL},
        {{CM_DIM_INT, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_INT},
        {{CM_DIM_FLOAT, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_FLOAT},
        {{CM_DIM_VECTOR, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_VECTOR},
        {{CM_DIM_POINTER, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_POINTER},
    };
    ChooseSignature(kSignatures);
}

/** cmCapture::AllocateState @ 0x822787F8 | size: 0x84 */
void cmCapture::AllocateState() {
    RenewValue(&m_pCaptured, m_outputType);
}

}  // namespace rage
