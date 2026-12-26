/**
 * rage_cm_logic.cpp — comparison, boolean, selection and reference operators.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage_cm_block.hpp"
#include "rage_cm_math.hpp"
#include "rage_cm_value_set.hpp"

namespace rage {

extern bool g_cm_localRestart;  // @ 0x82606563

// ── Port signatures ───────────────────────────────────────────────────────────────────────────────────────────────────

/** cmBoolSource::RegisterPorts @ 0x82262278 */
void cmBoolSource::RegisterPorts() {
    m_outputType = CM_DIM_BOOL;
}

/** cmVectorSource::RegisterPorts @ 0x82262288 */
void cmVectorSource::RegisterPorts() {
    m_outputType = CM_DIM_VECTOR;
}

/** cmFloatSource::RegisterPorts @ 0x82262298 */
void cmFloatSource::RegisterPorts() {
    m_outputType = CM_DIM_FLOAT;
}

/** cmPassThroughUnary::RegisterPorts @ 0x82262C10 */
void cmPassThroughUnary::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_INT, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_INT},
        {{CM_DIM_FLOAT, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_FLOAT},
        {{CM_DIM_BOOL, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_BOOL},
        {{CM_DIM_VECTOR, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_VECTOR},
        {{CM_DIM_POINTER, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_POINTER},
    };
    ChooseSignature(kSignatures);
}

/** cmGraph::RegisterPorts @ 0x82262D10 */
void cmGraph::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_INT, CM_DIM_INT, CM_DIM_NONE}, CM_DIM_INT},
        {{CM_DIM_FLOAT, CM_DIM_INT, CM_DIM_NONE}, CM_DIM_FLOAT},
        {{CM_DIM_BOOL, CM_DIM_INT, CM_DIM_NONE}, CM_DIM_BOOL},
    };
    ChooseSignature(kSignatures);
}

/** cmEquals::RegisterPorts @ 0x822626F8 */
void cmEquals::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_INT, CM_DIM_INT, CM_DIM_NONE}, CM_DIM_BOOL},
        {{CM_DIM_FLOAT, CM_DIM_FLOAT, CM_DIM_NONE}, CM_DIM_BOOL},
        {{CM_DIM_VECTOR, CM_DIM_VECTOR, CM_DIM_NONE}, CM_DIM_BOOL},
        {{CM_DIM_BOOL, CM_DIM_BOOL, CM_DIM_NONE}, CM_DIM_BOOL},
    };
    ChooseSignature(kSignatures);
}

/** cmCompareBinary::RegisterPorts @ 0x822627B8 */
void cmCompareBinary::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_FLOAT, CM_DIM_FLOAT, CM_DIM_NONE}, CM_DIM_BOOL},
        {{CM_DIM_INT, CM_DIM_INT, CM_DIM_NONE}, CM_DIM_BOOL},
    };
    ChooseSignature(kSignatures);
}

/** cmLogicBinary::RegisterPorts @ 0x82262820 */
void cmLogicBinary::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_BOOL, CM_DIM_BOOL, CM_DIM_NONE}, CM_DIM_BOOL},
        {{CM_DIM_INT, CM_DIM_INT, CM_DIM_NONE}, CM_DIM_INT},
    };
    ChooseSignature(kSignatures);
}

/** cmXor::RegisterPorts @ 0x822628A0 */
void cmXor::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_BOOL, CM_DIM_BOOL, CM_DIM_NONE}, CM_DIM_BOOL},
    };
    ChooseSignature(kSignatures);
}

/** cmNot::RegisterPorts @ 0x82277948 */
void cmNot::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_BOOL, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_BOOL},
    };
    ChooseSignature(kSignatures);
}

/** cmIf::RegisterPorts @ 0x82262DD8 */
void cmIf::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_BOOL, CM_DIM_FLOAT, CM_DIM_FLOAT}, CM_DIM_FLOAT},
        {{CM_DIM_BOOL, CM_DIM_INT, CM_DIM_INT}, CM_DIM_INT},
        {{CM_DIM_BOOL, CM_DIM_VECTOR, CM_DIM_VECTOR}, CM_DIM_VECTOR},
        {{CM_DIM_BOOL, CM_DIM_BOOL, CM_DIM_BOOL}, CM_DIM_BOOL},
        {{CM_DIM_BOOL, CM_DIM_POINTER, CM_DIM_POINTER}, CM_DIM_POINTER},
    };
    ChooseSignature(kSignatures);
}

/** cmIsValid::RegisterPorts @ 0x82262F18 */
void cmIsValid::RegisterPorts() {
    static const cmPortSignature kSignatures[] = {
        {{CM_DIM_POINTER, CM_DIM_NONE, CM_DIM_NONE}, CM_DIM_BOOL},
    };
    ChooseSignature(kSignatures);
}

/** cmSelectPointerFromArray::RegisterPorts @ 0x82262ED8 — has no effect */
void cmSelectPointerFromArray::RegisterPorts() {
    // The original looks for (pointer, int) as an operator with one port, and there the second port has overwritten the
    // port count. The signature is therefore never accepted and the output type stays unset.
}

// ── Comparisons ───────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmEquals::EvaluateBool @ 0x8227C6D0 — leaves the output alone for other types */
void cmEquals::EvaluateBool(bool* pOut) {
    switch (m_aPorts[0].GetDim()) {
    case CM_DIM_INT:
        *pOut = m_aPorts[0].GetInt() == m_aPorts[1].GetInt();
        break;
    case CM_DIM_FLOAT:
        *pOut = m_aPorts[0].GetFloat() == m_aPorts[1].GetFloat();
        break;
    case CM_DIM_BOOL:
        *pOut = m_aPorts[0].GetBool() == m_aPorts[1].GetBool();
        break;
    case CM_DIM_VECTOR: {
        const cmVec4 b = m_aPorts[1].GetVector();
        const cmVec4 a = m_aPorts[0].GetVector();
        *pOut = a.x == b.x && a.y == b.y && a.z == b.z;
        break;
    }
    default:
        break;
    }
}

/** cmGreaterThan::EvaluateBool @ 0x8227C830 — leaves the output alone for other types */
void cmGreaterThan::EvaluateBool(bool* pOut) {
    switch (m_aPorts[0].GetDim()) {
    case CM_DIM_INT:
        *pOut = m_aPorts[0].GetInt() > m_aPorts[1].GetInt();
        break;
    case CM_DIM_FLOAT:
        *pOut = m_aPorts[0].GetFloat() > m_aPorts[1].GetFloat();
        break;
    default:
        break;
    }
}

/** cmLessThan::EvaluateBool @ 0x8227C8D0 — leaves the output alone for other types */
void cmLessThan::EvaluateBool(bool* pOut) {
    switch (m_aPorts[0].GetDim()) {
    case CM_DIM_INT:
        *pOut = m_aPorts[0].GetInt() < m_aPorts[1].GetInt();
        break;
    case CM_DIM_FLOAT:
        *pOut = m_aPorts[0].GetFloat() < m_aPorts[1].GetFloat();
        break;
    default:
        break;
    }
}

// ── Boolean operators ─────────────────────────────────────────────────────────────────────────────────────────────────

/** cmOr::EvaluateBool @ 0x8227C970 */
void cmOr::EvaluateBool(bool* pOut) {
    *pOut = m_aPorts[0].GetBool() || m_aPorts[1].GetBool();
}

/** cmOr::EvaluateInteger @ 0x8227C9D8 */
void cmOr::EvaluateInteger(int32_t* pOut) {
    *pOut = m_aPorts[0].GetInt() | m_aPorts[1].GetInt();
}

/** cmXor::EvaluateBool @ 0x8227CA10 */
void cmXor::EvaluateBool(bool* pOut) {
    *pOut = m_aPorts[0].GetBool() != m_aPorts[1].GetBool();
}

/** cmAnd::EvaluateBool @ 0x8227CA88 */
void cmAnd::EvaluateBool(bool* pOut) {
    *pOut = m_aPorts[0].GetBool() && m_aPorts[1].GetBool();
}

/** cmAnd::EvaluateInteger @ 0x8227CAF0 */
void cmAnd::EvaluateInteger(int32_t* pOut) {
    *pOut = m_aPorts[0].GetInt() & m_aPorts[1].GetInt();
}

/** cmNot::EvaluateBool @ 0x8227CB28 */
void cmNot::EvaluateBool(bool* pOut) {
    *pOut = !m_aPorts[0].GetBool();
}

/** cmNot::EvaluateInteger @ 0x8227CB68 */
void cmNot::EvaluateInteger(int32_t* pOut) {
    *pOut = ~m_aPorts[0].GetInt();
}

/** cmIsValid::EvaluateBool @ 0x8227B068 */
void cmIsValid::EvaluateBool(bool* pOut) {
    *pOut = m_aPorts[0].GetPointer() != nullptr;
}

// ── Selection ─────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmIf::EvaluatePointer @ 0x8227AE80 */
void cmIf::EvaluatePointer(void** ppOut) {
    *ppOut = m_aPorts[0].GetBool() ? m_aPorts[1].GetPointer() : m_aPorts[2].GetPointer();
}

/** cmIf::EvaluateVector @ 0x8227ACF8 */
void cmIf::EvaluateVector(cmVec4* pOut) {
    *pOut = m_aPorts[0].GetBool() ? m_aPorts[1].GetVector() : m_aPorts[2].GetVector();
}

/** cmIf::EvaluateBool @ 0x8227AE28 */
void cmIf::EvaluateBool(bool* pOut) {
    *pOut = m_aPorts[0].GetBool() ? m_aPorts[1].GetBool() : m_aPorts[2].GetBool();
}

/** cmIf::EvaluateFloat @ 0x8227AD78 */
void cmIf::EvaluateFloat(float* pOut) {
    *pOut = m_aPorts[0].GetBool() ? m_aPorts[1].GetFloat() : m_aPorts[2].GetFloat();
}

/** cmIf::EvaluateInteger @ 0x8227ADD0 */
void cmIf::EvaluateInteger(int32_t* pOut) {
    *pOut = m_aPorts[0].GetBool() ? m_aPorts[1].GetInt() : m_aPorts[2].GetInt();
}

/** cmSelectPointerFromArray::EvaluatePointer @ 0x8227B028 */
void cmSelectPointerFromArray::EvaluatePointer(void** ppOut) {
    void** const ppArray = *static_cast<void***>(m_aPorts[0].GetPointer());
    *ppOut = ppArray[m_aPorts[1].GetInt()];
}

// ── Pass-through ──────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmPassThroughOperator::EvaluatePointer @ 0x8227ACB0 */
void cmPassThroughOperator::EvaluatePointer(void** ppOut) {
    *ppOut = m_aPorts[0].GetPointer();
}

/** cmPassThroughOperator::EvaluateVector @ 0x8227AC70 */
void cmPassThroughOperator::EvaluateVector(cmVec4* pOut) {
    *pOut = m_aPorts[0].GetVector();
}

/** cmPassThroughOperator::EvaluateBool @ 0x8227AC38 */
void cmPassThroughOperator::EvaluateBool(bool* pOut) {
    *pOut = m_aPorts[0].GetBool();
}

/** cmPassThroughOperator::EvaluateFloat @ 0x8227AC00 */
void cmPassThroughOperator::EvaluateFloat(float* pOut) {
    *pOut = m_aPorts[0].GetFloat();
}

/** cmPassThroughOperator::EvaluateInteger @ 0x8227ABC8 */
void cmPassThroughOperator::EvaluateInteger(int32_t* pOut) {
    *pOut = m_aPorts[0].GetInt();
}

/** cmGraph::EvaluateBool @ 0x8227AC38 */
void cmGraph::EvaluateBool(bool* pOut) {
    *pOut = m_aPorts[0].GetBool();
}

/** cmGraph::EvaluateFloat @ 0x8227AC00 */
void cmGraph::EvaluateFloat(float* pOut) {
    *pOut = m_aPorts[0].GetFloat();
}

/** cmGraph::EvaluateInteger @ 0x8227ABC8 */
void cmGraph::EvaluateInteger(int32_t* pOut) {
    *pOut = m_aPorts[0].GetInt();
}

// ── Sources ───────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmInfo::EvaluateBool @ 0x8227ABB8 */
void cmInfo::EvaluateBool(bool* pOut) {
    *pOut = true;
}

/** cmDevArg::EvaluateBool @ 0x8227ACE8 */
void cmDevArg::EvaluateBool(bool* pOut) {
    *pOut = false;
}

/** cmLocalRestart::EvaluateBool @ 0x8227AED8 */
void cmLocalRestart::EvaluateBool(bool* pOut) {
    *pOut = g_cm_localRestart;
}

/** cmTunable::EvaluatePointer @ 0x8227AFD8 */
void cmTunable::EvaluatePointer(void** ppOut) {
    *ppOut = m_pTuningSet->GetValue(m_index)->m_pointer;
}

/** cmTunable::EvaluateVector @ 0x8227AEE8 */
void cmTunable::EvaluateVector(cmVec4* pOut) {
    *pOut = m_pTuningSet->GetValue(m_index)->m_vector;
}

/** cmTunable::EvaluateBool @ 0x8227AF38 */
void cmTunable::EvaluateBool(bool* pOut) {
    *pOut = m_pTuningSet->GetValue(m_index)->m_bool;
}

/** cmTunable::EvaluateFloat @ 0x8227AF88 */
void cmTunable::EvaluateFloat(float* pOut) {
    *pOut = m_pTuningSet->GetValue(m_index)->m_float;
}

/** cmTunable::EvaluateInteger @ 0x8227AFD8 */
void cmTunable::EvaluateInteger(int32_t* pOut) {
    *pOut = m_pTuningSet->GetValue(m_index)->m_int;
}

const cmNodePort& cmControlRef::GetControl() const {
    return (*m_pBlock->m_pPorts)[m_index];
}

// The getters below are not those of cmNodePort: the operator gets the caller's memory, so one that leaves its output
// alone leaves the caller's value alone.

/** cmControlRef::EvaluatePointer @ 0x8227CD68 */
void cmControlRef::EvaluatePointer(void** ppOut) {
    const cmNodePort& control = GetControl();
    if (control.m_type == CM_PORT_VALUE) {
        *ppOut = control.m_pValue->m_pointer;
    } else if (control.m_type == CM_PORT_OPERATOR) {
        control.m_pOperator->EvaluatePointer(ppOut);
    } else {
        *ppOut = nullptr;
    }
}

/** cmControlRef::EvaluateVector @ 0x8227CD08 */
void cmControlRef::EvaluateVector(cmVec4* pOut) {
    const cmNodePort& control = GetControl();
    if (control.m_type == CM_PORT_VALUE) {
        *pOut = control.m_pValue->m_vector;
    } else if (control.m_type == CM_PORT_OPERATOR) {
        control.m_pOperator->EvaluateVector(pOut);
    } else {
        *pOut = cmVec4();
    }
}

/** cmControlRef::EvaluateBool @ 0x8227CCA8 */
void cmControlRef::EvaluateBool(bool* pOut) {
    const cmNodePort& control = GetControl();
    if (control.m_type == CM_PORT_VALUE) {
        *pOut = control.m_pValue->m_bool;
    } else if (control.m_type == CM_PORT_OPERATOR) {
        control.m_pOperator->EvaluateBool(pOut);
    } else {
        *pOut = false;
    }
}

/** cmControlRef::EvaluateFloat @ 0x8227CC48 */
void cmControlRef::EvaluateFloat(float* pOut) {
    const cmNodePort& control = GetControl();
    if (control.m_type == CM_PORT_VALUE) {
        *pOut = control.m_pValue->m_float;
    } else if (control.m_type == CM_PORT_OPERATOR) {
        control.m_pOperator->EvaluateFloat(pOut);
    } else {
        *pOut = 0.0f;
    }
}

/** cmControlRef::EvaluateInteger @ 0x8227CBE8 */
void cmControlRef::EvaluateInteger(int32_t* pOut) {
    const cmNodePort& control = GetControl();
    if (control.m_type == CM_PORT_VALUE) {
        *pOut = control.m_pValue->m_int;
    } else if (control.m_type == CM_PORT_OPERATOR) {
        control.m_pOperator->EvaluateInteger(pOut);
    } else {
        *pOut = 0;
    }
}

}  // namespace rage
