/**
 * rage_cm_operator_list.cpp — the operators that a block of a camera machine runs each frame
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage_cm_operator_list.hpp"

extern "C" void nop_8240E6D0(const char* pFormat, ...);         // debug text, compiled out

namespace rage {

extern bool g_cm_localRestart;  // @ 0x82606563

// ── Operators ────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmStartOperators @ 0x822720B8 | size: 0x98 */
void cmStartOperators(cmOperatorArray& operators) {
    for (cmOperator* pOperator : operators) {
        pOperator->m_flags &= ~cmOperator::kStarted;
    }
    for (cmOperator* pOperator : operators) {
        pOperator->EnsureStarted();
    }
}

/** cmUpdateOperators @ 0x822721B8 | size: 0xF8 */
void cmUpdateOperators(cmOperatorArray& operators) {
    for (cmOperator* pOperator : operators) {
        pOperator->Update();
        if (pOperator->m_flags & cmOperator::kCommitsAtOnce) {
            pOperator->CommitState();
        }
    }
    for (cmOperator* pOperator : operators) {
        if (!(pOperator->m_flags & cmOperator::kCommitsAtOnce)) {
            pOperator->CommitState();
        }
    }
}

/** cmConnectOperator @ 0x8217F138 | size: 0x6C */
cmOperator* cmConnectOperator(cmOperator* pOperator, const cmNodePort& port) {
    pOperator->SetPort(0, &port);
    pOperator->RegisterPorts();
    pOperator->AllocateState();
    return pOperator;
}

/** cmConnectOperator @ 0x82183B50 | size: 0xA0 */
cmOperator* cmConnectOperator(cmOperator* pOperator, const cmNodePort& port0, const cmNodePort& port1,
                              const cmNodePort& port2) {
    pOperator->SetPort(0, &port0);
    pOperator->SetPort(1, &port1);
    pOperator->SetPort(2, &port2);
    pOperator->RegisterPorts();
    pOperator->AllocateState();
    return pOperator;
}

/** cmFinishOperator @ 0x82270FE8 | size: 0x50 */
void cmFinishOperator(cmOperator* pOperator) {
    pOperator->RegisterPorts();
    pOperator->AllocateState();
}

// ── cmCachedOperator ─────────────────────────────────────────────────────────────────────────────────────────────────

/** cmCachedOperator::cmCachedOperator @ 0x82271690 | size: 0xE8 */
cmCachedOperator::cmCachedOperator(int32_t dim) {
    m_outputType = dim;
    m_pLastValue = new cmValue(static_cast<cmDimType>(dim));
    m_pValue = new cmValue(static_cast<cmDimType>(dim));
}

/** cmCachedOperator::~cmCachedOperator @ 0x82271778 | size: 0x74 */
cmCachedOperator::~cmCachedOperator() {
    delete m_pLastValue;
    delete m_pValue;
}

/** While the port is read, an operator that depends on this one gets the value of the last frame. */
void cmCachedOperator::EnsureEvaluated() {
    if (!(m_flags & (kEvaluated | kStarting))) {
        m_flags |= kStarting;
        m_pValue->SetFromPort(m_aPorts[0]);
        m_flags = (m_flags | kEvaluated) & ~kStarting;
    }
}

/** cmCachedOperator::EvaluatePointer @ 0x822724B8 | size: 0xD0 */
void cmCachedOperator::EvaluatePointer(void** ppOut) {
    EnsureEvaluated();
    *ppOut = m_pValue->m_pointer;
}

/** cmCachedOperator::EvaluateVector @ 0x82272658 | size: 0xD0 */
void cmCachedOperator::EvaluateVector(cmVec4* pOut) {
    EnsureEvaluated();
    *pOut = m_pValue->m_vector;
}

/** cmCachedOperator::EvaluateBool @ 0x822723E8 | size: 0xD0 */
void cmCachedOperator::EvaluateBool(bool* pOut) {
    EnsureEvaluated();
    *pOut = m_pValue->m_bool;
}

/** cmCachedOperator::EvaluateFloat @ 0x82272588 | size: 0xD0 */
void cmCachedOperator::EvaluateFloat(float* pOut) {
    EnsureEvaluated();
    *pOut = m_pValue->m_float;
}

/** cmCachedOperator::EvaluateInteger @ 0x822724B8, the code of EvaluatePointer */
void cmCachedOperator::EvaluateInteger(int32_t* pOut) {
    EnsureEvaluated();
    *pOut = m_pValue->m_int;
}

/** AddFlagsVisitor::Visit @ 0x823999E0 | size: 0x18, which calls 0x82270E10 */
namespace {
struct AddFlagsVisitor : cmPortVisitor {
    explicit AddFlagsVisitor(uint32_t flags) : cmPortVisitor{{nullptr, nullptr, nullptr}, Visit}, m_flags(flags) {}

    static bool Visit(cmPortVisitor* pVisitor, cmOperator* pOperator) {
        return pOperator->VisitAddFlags(&static_cast<AddFlagsVisitor*>(pVisitor)->m_flags);
    }

    uint32_t m_flags;
};
}  // namespace

/** cmCachedOperator::PassFlagsOn @ 0x822717F0 | size: 0xA0 */
void cmCachedOperator::PassFlagsOn() {
    AddFlagsVisitor visitor(m_flags & (kLatched | kCommitsAtOnce));
    cmVisitPort(m_aPorts[0], &visitor);
}

// ── cmCachedOperatorList ─────────────────────────────────────────────────────────────────────────────────────────────

/** cmCachedOperatorList::~cmCachedOperatorList @ 0x822718B0 | size: 0xFC */
cmCachedOperatorList::~cmCachedOperatorList() {
    for (cmCachedOperator* pOperator : m_operators) {
        delete pOperator;
    }
}

/** cmCachedOperatorList::Add @ 0x822719B0 | size: 0x100 */
cmNodePort cmCachedOperatorList::Add(const cmNodePort& port) {
    cmCachedOperator* const pOperator = new cmCachedOperator(port.GetDim());
    m_operators.Append(16) = pOperator;
    m_restartConditions.Append(16);
    cmConnectOperator(pOperator, port);
    return cmNodePort(pOperator);
}

/** cmCachedOperatorList::Add @ 0x82271AB0 | size: 0xAC */
cmCachedOperator* cmCachedOperatorList::Add(int32_t dim) {
    cmCachedOperator* const pOperator = new cmCachedOperator(dim);
    m_operators.Append(16) = pOperator;
    m_restartConditions.Append(16);
    return pOperator;
}

/** cmCachedOperatorList::StoreLastValues @ 0x82272030 | size: 0x88 */
void cmCachedOperatorList::StoreLastValues() {
    for (cmCachedOperator* pOperator : m_operators) {
        if (pOperator->m_flags & cmOperator::kLatched) {
            pOperator->m_pLastValue->SetFromPort(cmNodePort(pOperator->m_pValue));
        }
    }
}

/** cmCachedOperatorList::Restart @ 0x82271B60 | size: 0x38C */
void cmCachedOperatorList::Restart() {
    const int count = m_operators.GetCount();
    atArray<bool> restarts;     // on the stack in the original
    restarts.Resize(count);
    bool isAnyRestarted = false;
    for (int i = 0; i < count; ++i) {
        const cmNodePort& condition = m_restartConditions[i];
        restarts[i] = condition.GetDim() != CM_DIM_NONE && condition.GetBool();
        isAnyRestarted |= restarts[i];
    }
    if (!isAnyRestarted) {
        return;
    }

    // What the operators read while they start
    for (cmCachedOperator* pOperator : m_operators) {
        if (pOperator->m_flags & cmOperator::kLatched) {
            pOperator->m_pValue->SetFromPort(cmNodePort(pOperator->m_pLastValue));
            pOperator->m_flags |= cmOperator::kEvaluated;
        } else {
            pOperator->m_flags &= ~cmOperator::kEvaluated;
        }
    }

    g_cm_localRestart = true;
    for (int i = 0; i < count; ++i) {
        if (restarts[i]) {
            cmVisitPortToStart(m_operators[i]->m_aPorts[0]);
            cmVisitPortToStart(m_restartConditions[i]);
        }
    }
    for (int i = 0; i < count; ++i) {
        if (restarts[i]) {
            cmVisitPortToUpdate(m_operators[i]->m_aPorts[0]);
            cmVisitPortToUpdate(m_restartConditions[i]);
        }
    }
    g_cm_localRestart = false;
}

/** cmCachedOperatorList::Evaluate @ 0x82271EF0 | size: 0x140 */
void cmCachedOperatorList::Evaluate() {
    for (cmCachedOperator* pOperator : m_operators) {
        if (!(pOperator->m_flags & cmOperator::kLatched)) {
            continue;
        }
        cmValue value;
        switch (pOperator->m_outputType) {
            case CM_DIM_INT:     pOperator->EvaluateInteger(&value.m_int); break;
            case CM_DIM_FLOAT:   pOperator->EvaluateFloat(&value.m_float); break;
            case CM_DIM_BOOL:    pOperator->EvaluateBool(&value.m_bool); break;
            case CM_DIM_VECTOR:  pOperator->EvaluateVector(&value.m_vector); break;
            case CM_DIM_POINTER: pOperator->EvaluatePointer(&value.m_pointer); break;
            default:
                nop_8240E6D0("Invalid operator type for cached operator: %d", pOperator->m_outputType);
                break;
        }
    }
}

}  // namespace rage
