/**
 * rage_cm_machine.cpp — state machines of blocks
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage_cm_machine.hpp"

namespace rage {

// ── cmState ──────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmState::~cmState @ 0x82272778 | size: 0x198 */
cmState::~cmState() {
    m_pBlock = nullptr;
    m_pNext = nullptr;      // not freed
    for (cmTransition* pTransition : m_transitions) {
        if (pTransition != nullptr) {
            pTransition->m_target = -1;
            delete pTransition;
        }
    }
}

/** cmState::Enter @ 0x82272910 | size: 0xD4 */
void cmState::Enter(cmBlockUpdateData* pData) {
    for (const cmNodePort& port : m_ports) {
        cmVisitPortToStart(port);
        cmVisitPortToUpdate(port);
    }
    m_pBlock->Start(&m_ports);
    m_pBlock->BeginSample(pData);
}

/** Whether the value of a port says that the block is done. */
static bool IsDone(const cmNodePort& port) {
    switch (port.GetDim()) {
        case CM_DIM_FLOAT: return port.GetFloat() >= 1.0f;
        case CM_DIM_BOOL:  return port.GetBool();
        default:           return false;
    }
}

/** cmState::Leave @ 0x822729E8 | size: 0x29C */
int32_t cmState::Leave(const atArray<cmState*>& states, cmBlockUpdateData* pData) {
    const cmTransition* pTaken = nullptr;
    for (const cmTransition* pTransition : m_transitions) {
        if (pTransition->m_condition.GetDim() != CM_DIM_NONE && pTransition->m_condition.GetBool()) {
            pTaken = pTransition;
            break;
        }
    }
    if (pTaken == nullptr &&
        (m_pBlock->m_end == CM_BLOCK_ENDS_AT_ONCE ||
         (m_pBlock->m_end == CM_BLOCK_ENDS_WHEN_DONE && IsDone(m_pBlock->m_done)))) {
        pTaken = m_pNext;
    } else if (pTaken == nullptr) {
        return -1;
    }

    const int32_t target = pTaken->m_target;
    m_pBlock->Stop();
    states[target]->Enter(pData);
    return target;
}

// ── cmStateMachine ───────────────────────────────────────────────────────────────────────────────────────────────────

/** cmStateMachine::~cmStateMachine @ 0x82272C88 | size: 0xFC */
cmStateMachine::~cmStateMachine() {
    for (cmState* pState : m_states) {
        delete pState;
    }
}

/** cmStateMachine::Stop @ 0x82272D88 | size: 0xF4 — also starts the operators that the states read. */
void cmStateMachine::Stop() {
    m_current = kStopped;
    for (cmState* pState : m_states) {
        pState->m_pBlock->Stop();
        for (const cmNodePort& port : pState->m_ports) {
            cmVisitPortToStart(port);
        }
    }
}

/** cmStateMachine::AddState @ 0x82272E80 | size: 0xB8 */
int32_t cmStateMachine::AddState(cmBlock* pBlock) {
    if (m_buildState != CM_BUILDING) {
        return -1;
    }
    m_states.Append(16) = new cmState(pBlock);
    if (m_resumeState < 0) {
        m_firstState = 0;
        m_resumeState = 0;
    }
    return m_states.GetCount() - 1;
}

/** cmStateMachine::Update @ 0x82272F38 | size: 0xF8 */
void cmStateMachine::Update(cmBlockUpdateData* pData) {
    cmBlock* const pBlock = GetCurrentBlock();
    if (pBlock->m_end == CM_BLOCK_ENDS_AT_ONCE) {
        // The next state goes on from what this one has made
        pBlock->Sample(pData);
        if (GetCurrentBlock()->m_slotMask == pData->m_allSlots) {
            pData->CopyOutputToInput();
        }
    }

    const int32_t next = m_states[m_current]->Leave(m_states, pData);
    if (next >= 0) {
        m_current = next;
    }
    GetCurrentBlock()->Update(pData);
}

/** cmStateMachine::AddTransition @ 0x82273030 | size: 0x98 — the caller has to connect its condition. */
cmTransition* cmStateMachine::AddTransition(int32_t state, int32_t target) {
    cmTransition* const pTransition = new cmTransition;
    pTransition->m_target = target;
    m_states[state]->m_transitions.Append(16) = pTransition;
    return pTransition;
}

void cmStateMachine::BeginSample(cmBlockUpdateData* pData) {
    if (m_current == kStopped) {
        m_current = m_firstState;
    } else if (m_resumeMode == kResumeState) {
        m_current = m_resumeState;
    } else if (m_resumeMode == kFirstState) {
        m_current = m_firstState;
    }
    m_states[m_current]->Enter(pData);
}

// ── cmMachine ────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmMachine::~cmMachine @ 0x822730C8 | size: 0x110 */
cmMachine::~cmMachine() {
    for (cmStateMachine* pStateMachine : m_stateMachines) {
        delete pStateMachine;
    }
}

/** cmMachine::End @ 0x822731D8 | size: 0x60 */
void cmMachine::End() {
    cmBlock::End();
    for (cmStateMachine* pStateMachine : m_stateMachines) {
        pStateMachine->Stop();
    }
}

/** cmMachine::BeginSample @ 0x82273238 | size: 0xA0 */
void cmMachine::BeginSample(cmBlockUpdateData* pData) {
    for (cmStateMachine* pStateMachine : m_stateMachines) {
        pStateMachine->BeginSample(pData);
    }
}

/** cmMachine::Sample @ 0x822732D8 | size: 0x74 */
void cmMachine::Sample(cmBlockUpdateData* pData) {
    for (cmStateMachine* pStateMachine : m_stateMachines) {
        pStateMachine->GetCurrentBlock()->Sample(pData);
    }
}

/** cmMachine::Update @ 0x82273350 | size: 0x58 */
void cmMachine::Update(cmBlockUpdateData* pData) {
    cmBlock::Update(pData);
    for (cmStateMachine* pStateMachine : m_stateMachines) {
        pStateMachine->Update(pData);
    }
}

/** cmMachine::Stop @ 0x822733A8 | size: 0x9C */
void cmMachine::Stop() {
    cmBlock::Stop();
    for (cmStateMachine* pStateMachine : m_stateMachines) {
        if (pStateMachine->m_current >= 0) {
            pStateMachine->GetCurrentBlock()->Stop();
        }
    }
}

/** cmMachine::ShiftOrigin @ 0x82273448 | size: 0x78 */
void cmMachine::ShiftOrigin(const cmVec4& position) {
    cmBlock::ShiftOrigin(position);
    for (cmStateMachine* pStateMachine : m_stateMachines) {
        pStateMachine->GetCurrentBlock()->ShiftOrigin(position);
    }
}

/** cmMachine::AddStateMachine @ 0x822734C0 | size: 0xB8 */
cmStateMachine* cmMachine::AddStateMachine(const uint32_t& slotMask) {
    cmStateMachine* const pStateMachine = new cmStateMachine(slotMask);
    m_stateMachines.Append(16) = pStateMachine;
    return pStateMachine;
}

// ── cmMachineBank ────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmMachineBank::~cmMachineBank @ 0x822735D8 | size: 0x1AC */
cmMachineBank::~cmMachineBank() {
    for (cmBlockEntry* pEntry : m_blocks) {
        delete pEntry->m_pBlock;
    }
    for (cmBlockEntry* pEntry : m_machines) {
        delete pEntry->m_pBlock;
        delete pEntry;
    }
}

/** cmMachineBank::End @ 0x82273788 | size: 0x60 */
void cmMachineBank::End() {
    cmBlockBank::End();
    for (cmBlockEntry* pEntry : m_machines) {
        pEntry->m_pBlock->End();
    }
}

/** cmMachineBank::FindMachine @ 0x822737E8 | size: 0xB8 — like cmBlockBank::FindBlock. */
cmBlock* cmMachineBank::FindMachine(const char* pName) const {
    return FindBlock(m_machines, pName);
}

/** cmMachineBank::CreateMachine @ 0x822738A0 | size: 0xF0 */
cmGang* cmMachineBank::CreateMachine(const char* pName, const char* pSuffix, cmBlockEnd end, const uint32_t& slotMask) {
    cmGang* const pMachine = new cmGang(pName, end, slotMask);
    m_machines.Append(16) = new cmBlockEntry{pSuffix, pMachine};
    return pMachine;
}

}  // namespace rage
