/**
 * rage_cm_logic.cpp — comparison, boolean, selection and reference operators.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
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
    // The original looks for (pointer, int) with the matcher for one-port operators, which takes the second port's data
    // pointer for the port count. The signature is therefore never accepted and the output type stays unset.
}

// ── Comparisons ───────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmEquals::GetBool @ 0x8227C6D0 — leaves the output alone for other types */
void cmEquals::GetBool(bool* pOut) {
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

/** cmGreaterThan::GetBool @ 0x8227C830 — leaves the output alone for other types */
void cmGreaterThan::GetBool(bool* pOut) {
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

/** cmLessThan::GetBool @ 0x8227C8D0 — leaves the output alone for other types */
void cmLessThan::GetBool(bool* pOut) {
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

/** cmOr::GetBool @ 0x8227C970 */
void cmOr::GetBool(bool* pOut) {
    *pOut = m_aPorts[0].GetBool() || m_aPorts[1].GetBool();
}

/** cmOr::GetInt @ 0x8227C9D8 */
void cmOr::GetInt(int32_t* pOut) {
    *pOut = m_aPorts[0].GetInt() | m_aPorts[1].GetInt();
}

/** cmXor::GetBool @ 0x8227CA10 */
void cmXor::GetBool(bool* pOut) {
    *pOut = m_aPorts[0].GetBool() != m_aPorts[1].GetBool();
}

/** cmAnd::GetBool @ 0x8227CA88 */
void cmAnd::GetBool(bool* pOut) {
    *pOut = m_aPorts[0].GetBool() && m_aPorts[1].GetBool();
}

/** cmAnd::GetInt @ 0x8227CAF0 */
void cmAnd::GetInt(int32_t* pOut) {
    *pOut = m_aPorts[0].GetInt() & m_aPorts[1].GetInt();
}

/** cmNot::GetBool @ 0x8227CB28 */
void cmNot::GetBool(bool* pOut) {
    *pOut = !m_aPorts[0].GetBool();
}

/** cmNot::GetInt @ 0x8227CB68 */
void cmNot::GetInt(int32_t* pOut) {
    *pOut = ~m_aPorts[0].GetInt();
}

/** cmIsValid::GetBool @ 0x8227B068 */
void cmIsValid::GetBool(bool* pOut) {
    *pOut = m_aPorts[0].GetPointer() != nullptr;
}

// ── Selection ─────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmIf::GetPointer @ 0x8227AE80 */
void cmIf::GetPointer(void** ppOut) {
    *ppOut = m_aPorts[0].GetBool() ? m_aPorts[1].GetPointer() : m_aPorts[2].GetPointer();
}

/** cmIf::GetVector @ 0x8227ACF8 */
void cmIf::GetVector(cmVec4* pOut) {
    *pOut = m_aPorts[0].GetBool() ? m_aPorts[1].GetVector() : m_aPorts[2].GetVector();
}

/** cmIf::GetBool @ 0x8227AE28 */
void cmIf::GetBool(bool* pOut) {
    *pOut = m_aPorts[0].GetBool() ? m_aPorts[1].GetBool() : m_aPorts[2].GetBool();
}

/** cmIf::GetFloat @ 0x8227AD78 */
void cmIf::GetFloat(float* pOut) {
    *pOut = m_aPorts[0].GetBool() ? m_aPorts[1].GetFloat() : m_aPorts[2].GetFloat();
}

/** cmIf::GetInt @ 0x8227ADD0 */
void cmIf::GetInt(int32_t* pOut) {
    *pOut = m_aPorts[0].GetBool() ? m_aPorts[1].GetInt() : m_aPorts[2].GetInt();
}

/** cmSelectPointerFromArray::GetPointer @ 0x8227B028 */
void cmSelectPointerFromArray::GetPointer(void** ppOut) {
    void** const ppArray = *static_cast<void***>(m_aPorts[0].GetPointer());
    *ppOut = ppArray[m_aPorts[1].GetInt()];
}

// ── Pass-through ──────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmPassThrough::GetPointer @ 0x8227ACB0 */
void cmPassThrough::GetPointer(void** ppOut) {
    *ppOut = m_aPorts[0].GetPointer();
}

/** cmPassThrough::GetVector @ 0x8227AC70 */
void cmPassThrough::GetVector(cmVec4* pOut) {
    *pOut = m_aPorts[0].GetVector();
}

/** cmPassThrough::GetBool @ 0x8227AC38 */
void cmPassThrough::GetBool(bool* pOut) {
    *pOut = m_aPorts[0].GetBool();
}

/** cmPassThrough::GetFloat @ 0x8227AC00 */
void cmPassThrough::GetFloat(float* pOut) {
    *pOut = m_aPorts[0].GetFloat();
}

/** cmPassThrough::GetInt @ 0x8227ABC8 */
void cmPassThrough::GetInt(int32_t* pOut) {
    *pOut = m_aPorts[0].GetInt();
}

/** cmGraph::GetBool @ 0x8227AC38 */
void cmGraph::GetBool(bool* pOut) {
    *pOut = m_aPorts[0].GetBool();
}

/** cmGraph::GetFloat @ 0x8227AC00 */
void cmGraph::GetFloat(float* pOut) {
    *pOut = m_aPorts[0].GetFloat();
}

/** cmGraph::GetInt @ 0x8227ABC8 */
void cmGraph::GetInt(int32_t* pOut) {
    *pOut = m_aPorts[0].GetInt();
}

// ── Sources ───────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmInfo::GetBool @ 0x8227ABB8 */
void cmInfo::GetBool(bool* pOut) {
    *pOut = true;
}

/** cmDevArg::GetBool @ 0x8227ACE8 */
void cmDevArg::GetBool(bool* pOut) {
    *pOut = false;
}

/** cmLocalRestart::GetBool @ 0x8227AED8 */
void cmLocalRestart::GetBool(bool* pOut) {
    *pOut = g_cm_localRestart;
}

/** cmTunable::GetPointer @ 0x8227AFD8 */
void cmTunable::GetPointer(void** ppOut) {
    *ppOut = m_pTuningSet->GetValue(m_index)->m_pointer;
}

/** cmTunable::GetVector @ 0x8227AEE8 */
void cmTunable::GetVector(cmVec4* pOut) {
    *pOut = m_pTuningSet->GetValue(m_index)->m_vector;
}

/** cmTunable::GetBool @ 0x8227AF38 */
void cmTunable::GetBool(bool* pOut) {
    *pOut = m_pTuningSet->GetValue(m_index)->m_bool;
}

/** cmTunable::GetFloat @ 0x8227AF88 */
void cmTunable::GetFloat(float* pOut) {
    *pOut = m_pTuningSet->GetValue(m_index)->m_float;
}

/** cmTunable::GetInt @ 0x8227AFD8 */
void cmTunable::GetInt(int32_t* pOut) {
    *pOut = m_pTuningSet->GetValue(m_index)->m_int;
}

/** cmControlRef::GetPointer @ 0x8227CD68 */
void cmControlRef::GetPointer(void** ppOut) {
    *ppOut = GetControl().GetPointer();
}

/** cmControlRef::GetVector @ 0x8227CD08 */
void cmControlRef::GetVector(cmVec4* pOut) {
    *pOut = GetControl().GetVector();
}

/** cmControlRef::GetBool @ 0x8227CCA8 */
void cmControlRef::GetBool(bool* pOut) {
    *pOut = GetControl().GetBool();
}

/** cmControlRef::GetFloat @ 0x8227CC48 */
void cmControlRef::GetFloat(float* pOut) {
    *pOut = GetControl().GetFloat();
}

/** cmControlRef::GetInt @ 0x8227CBE8 */
void cmControlRef::GetInt(int32_t* pOut) {
    *pOut = GetControl().GetInt();
}

}  // namespace rage
