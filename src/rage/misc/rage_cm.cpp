/**
 * rage_cm.cpp — values, ports and base classes of the rage::cm* operator graph.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * rage_cm_base.hpp lists the files that hold the individual operators.
 */
#include "rage_cm_base.hpp"

#include "physics/ph_segment_tests.hpp"
#include "rage/debug_log.h"
#include "rage/math/refined_estimate.hpp"

#include <cmath>

namespace rage {

// ── cmValue ──────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmValue::Reset @ 0x822752F0 | size: 0x90 — zeroes the value according to its type. */
void cmValue::Reset() {
    if (m_keepValue & 1) {
        return;
    }
    switch (m_dim) {
    case CM_DIM_NONE:
    case CM_DIM_INT:
        m_int = 0;
        break;
    case CM_DIM_FLOAT:
        m_float = 0.0f;
        break;
    case CM_DIM_BOOL:
        m_bool = false;
        break;
    case CM_DIM_VECTOR:
        m_vector = cmVec4();
        break;
    case CM_DIM_POINTER:
        m_pointer = nullptr;
        break;
    default:
        break;
    }
}

/** cmValue::SetFromPort @ 0x82275380 | size: 0xD8 — reads the port as this value's own type. */
void cmValue::SetFromPort(const cmNodePort& port) {
    switch (m_dim) {
    case CM_DIM_INT:
        m_int = port.GetInt();
        break;
    case CM_DIM_FLOAT:
        m_float = port.GetFloat();
        break;
    case CM_DIM_BOOL:
        m_bool = port.GetBool();
        break;
    case CM_DIM_VECTOR:
        m_vector = port.GetVector();
        break;
    case CM_DIM_POINTER:
        m_pointer = port.GetPointer();
        break;
    default:
        break;
    }
}

// ── cmNodePort ───────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmNodePort::GetVector @ 0x821792D8 */
cmVec4 cmNodePort::GetVector() const {
    if (m_type == CM_PORT_VALUE) {
        return m_pValue->m_vector;
    }
    if (m_type == CM_PORT_OPERATOR) {
        cmVec4 result;
        m_pOperator->EvaluateVector(&result);
        return result;
    }
    return cmVec4();
}

/** cmNodePort::GetFloat @ 0x82179350 */
float cmNodePort::GetFloat() const {
    if (m_type == CM_PORT_VALUE) {
        return m_pValue->m_float;
    }
    float result = 0.0f;
    if (m_type == CM_PORT_OPERATOR) {
        m_pOperator->EvaluateFloat(&result);
    }
    return result;
}

/** cmNodePort::GetInt @ 0x82184B60 */
int32_t cmNodePort::GetInt() const {
    if (m_type == CM_PORT_VALUE) {
        return m_pValue->m_int;
    }
    int32_t result = 0;
    if (m_type == CM_PORT_OPERATOR) {
        m_pOperator->EvaluateInteger(&result);
    }
    return result;
}

/** cmNodePort::GetBool @ 0x822621B0 */
bool cmNodePort::GetBool() const {
    if (m_type == CM_PORT_VALUE) {
        return m_pValue->m_bool;
    }
    bool result = false;
    if (m_type == CM_PORT_OPERATOR) {
        m_pOperator->EvaluateBool(&result);
    }
    return result;
}

/** cmNodePort::GetPointer @ 0x82184BD8 */
void* cmNodePort::GetPointer() const {
    if (m_type == CM_PORT_VALUE) {
        return m_pValue->m_pointer;
    }
    void* pResult = nullptr;
    if (m_type == CM_PORT_OPERATOR) {
        m_pOperator->EvaluatePointer(&pResult);
    }
    return pResult;
}

/** cmNodePort::GetDim — inlined everywhere in the original. */
int32_t cmNodePort::GetDim() const {
    switch (m_type) {
    case CM_PORT_VALUE:
        return m_pValue->m_dim;
    case CM_PORT_OPERATOR:
        return m_pOperator->m_outputType;
    default:
        return CM_DIM_NONE;
    }
}

/**
 * cmMatchPorts — expanded inline in the three copies of MatchSignature below.
 *
 * The last input that is not CM_DIM_NONE gives the number of ports the signature needs. Inputs before it are compared
 * even when they are CM_DIM_NONE. A signature without inputs always matches.
 */
bool cmMatchPorts(const cmNodePort* pPorts, int32_t numPorts, const cmPortSignature& signature) {
    int32_t numInputs = 3;
    while (numInputs > 0 && signature.m_aInputs[numInputs - 1] == CM_DIM_NONE) {
        --numInputs;
    }
    if (numInputs == 0) {
        return true;
    }
    if (numPorts != numInputs) {
        return false;
    }
    for (int32_t i = 0; i < numInputs; ++i) {
        if (pPorts[i].GetDim() != signature.m_aInputs[i]) {
            return false;
        }
    }
    return true;
}

template <int N>
bool cmNaryOperator<N>::MatchSignature(const cmPortSignature& signature) {
    if (!cmMatchPorts(m_aPorts, m_numPorts, signature)) {
        return false;
    }
    m_outputType = signature.m_output;
    return true;
}
template bool cmNaryOperator<1>::MatchSignature(const cmPortSignature& signature);  // 0x821854C8 | size: 0x1D0
template bool cmNaryOperator<2>::MatchSignature(const cmPortSignature& signature);  // 0x82185698 | size: 0x1D0
template bool cmNaryOperator<3>::MatchSignature(const cmPortSignature& signature);  // 0x82185868 | size: 0x1D0

/** cmVisitPort @ 0x82271038 | size: 0x78 — visits the operator behind a port, then that operator's own ports. */
void cmVisitPort(const cmNodePort& port, cmPortVisitor* pVisitor) {
    if (port.m_type == CM_PORT_OPERATOR && (*pVisitor)(port.m_pOperator)) {
        port.m_pOperator->VisitPorts(pVisitor);
    }
}

void cmVisitPortToStart(const cmNodePort& port) {
    cmPortVisitor visitor(+[](cmOperator* pOperator) { return pOperator->VisitStart(); });      // @ 0x8224BB98
    cmVisitPort(port, &visitor);
}

void cmVisitPortToUpdate(const cmNodePort& port) {
    cmPortVisitor visitor(+[](cmOperator* pOperator) { return pOperator->VisitUpdate(); });     // @ 0x82228BD8
    cmVisitPort(port, &visitor);
}

// ── cmOperator ───────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmOperator::EnsureStarted @ 0x82270EC0 | size: 0x7C */
void cmOperator::EnsureStarted() {
    if (!(m_flags & kStarted)) {
        m_flags |= kStarting;
        Start();
        m_flags &= ~kStarting;
    }
}

/** cmOperator::TransformValue @ 0x82270E30 | size: 0x90 — moves a stored vector as a point, if the operator asks. */
void cmOperator::TransformValue(cmValue* pValue, const cmMatrix34* pMatrix) const {
    if (pValue && pValue->m_dim == CM_DIM_VECTOR && pMatrix && (m_flags & kWorldSpace)) {
        phMat44_TransformPoint(reinterpret_cast<const phMat44*>(pMatrix), reinterpret_cast<phVec4*>(&pValue->m_vector));
    }
}

// ── cmEvaluatedOperator ──────────────────────────────────────────────────────────────────────────────────────────────

/** cmEvaluatedOperator::EvaluatePointer @ 0x82262268 */
void cmEvaluatedOperator::EvaluatePointer(void** /*ppOut*/) {
    rage_DebugLog("cmNaryOperator::Evaluate - Can't evaluate to 'Pointer'");
}

/** cmEvaluatedOperator::EvaluateVector @ 0x82262258 */
void cmEvaluatedOperator::EvaluateVector(cmVec4* /*pOut*/) {
    rage_DebugLog("cmNaryOperator::Evaluate - Can't evaluate to 'Vector'");
}

/** cmEvaluatedOperator::EvaluateBool @ 0x82262248 */
void cmEvaluatedOperator::EvaluateBool(bool* /*pOut*/) {
    rage_DebugLog("cmNaryOperator::Evaluate - Can't evaluate to 'Bool'");
}

/** cmEvaluatedOperator::EvaluateFloat @ 0x82262238 */
void cmEvaluatedOperator::EvaluateFloat(float* /*pOut*/) {
    rage_DebugLog("cmNaryOperator::Evaluate - Can't evaluate to 'Float'");
}

/** cmEvaluatedOperator::EvaluateInteger @ 0x82262228 */
void cmEvaluatedOperator::EvaluateInteger(int32_t* /*pOut*/) {
    rage_DebugLog("cmNaryOperator::Evaluate - Can't evaluate to 'Integer'");
}

// ── Helpers ──────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmEaseIn @ 0x820CB6F0 | size: 0x74 */
float cmEaseIn(float t) {
    const float kHalfPi = 1.5707964f;  // @ 0x8202CFF0
    if (!(t > 0.0f)) {
        return 0.0f;
    }
    return t < 1.0f ? 1.0f - std::cos(t * kHalfPi) : 1.0f;
}

/** cmEaseInOut @ 0x820CB768 | size: 0x98 */
float cmEaseInOut(float t) {
    const float kPi = 3.1415927f;  // @ 0x82079B30
    if (!(t > 0.0f)) {
        return 0.0f;
    }
    return t < 1.0f ? (1.0f - std::cos(t * kPi)) * 0.5f : 1.0f;
}

// The original inlines both of these, with vrsqrtefp and one Newton step.
float cmLength(const cmVec4& v) {
    return RefinedLength(cmDot3(v, v));
}

// The constants of the step are 0 in the fourth lane, so w is scaled with the estimate itself.
cmVec4 cmNormalize(const cmVec4& v) {
    const float squared = cmDot3(v, v);
    const float scale = RefinedInverseRoot(squared);
    return {v.x * scale, v.y * scale, v.z * scale, v.w * EstimatedInverseRoot(squared)};
}

}  // namespace rage
