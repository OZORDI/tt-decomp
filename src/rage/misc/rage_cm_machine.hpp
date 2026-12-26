/**
 * rage_cm_machine.hpp — state machines of blocks
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage_cm_block.hpp"

namespace rage {

/** cmTransition — leads to another state once its condition is true. 12 bytes */
struct cmTransition {
    int32_t    m_target = 0;                                // +0x00
    cmNodePort m_condition;                                 // +0x04
};

/** cmState — a block and what it gets. 0x18 bytes. The original has no vtable for this and the next class. */
class cmState {
public:
    explicit cmState(cmBlock* pBlock) : m_pBlock(pBlock) {}
    ~cmState();                                             // @ 0x82272778

    void Enter(cmBlockUpdateData* pData);                   // @ 0x82272910
    /** Enters the state that is to follow, if this one is over, and returns its index, or else -1. @ 0x822729E8 */
    int32_t Leave(const atArray<cmState*>& states, cmBlockUpdateData* pData);

    cmBlock*               m_pBlock;                        // +0x00
    atArray<cmTransition*> m_transitions;                   // +0x04  owned; the first one that is true counts
    atArray<cmNodePort>    m_ports;                         // +0x0C  of the block
    cmTransition*          m_pNext = nullptr;               // +0x14  for the end of the block; has no condition
};

/** Whether states can still be added. Machines from a file stay at the initial value. */
enum cmBuildState : int32_t {
    CM_NOT_BUILT = 0,
    CM_BUILDING  = 1,
    CM_BUILT     = 2,
};

/** cmStateMachine — states of which one is current. 0x20 bytes */
class cmStateMachine {
public:
    static constexpr int32_t kStopped = -2;

    /** What BeginSample does if the machine has been running before. */
    enum ResumeMode : int32_t {
        kResumeState = 0,                                   // goes to m_resumeState
        kFirstState  = 1,                                   // goes to m_firstState
    };                                                      // others keep the current state

    explicit cmStateMachine(uint32_t slotMask) : m_slotMask(slotMask) {}
    ~cmStateMachine();                                      // @ 0x82272C88

    /** Returns its index. @ 0x82272E80 */
    int32_t AddState(cmBlock* pBlock);
    /** The caller connects its condition. @ 0x82273030 */
    cmTransition* AddTransition(int32_t state, int32_t target);

    void Stop();                                            // @ 0x82272D88
    void Update(cmBlockUpdateData* pData);                  // @ 0x82272F38
    void BeginSample(cmBlockUpdateData* pData);             // expanded inline
    cmBlock* GetCurrentBlock() const { return m_states[m_current]->m_pBlock; }

    int32_t           m_firstState = -1;                    // +0x00
    int32_t           m_resumeState = -1;                   // +0x04
    int32_t           m_current = -1;                       // +0x08
    atArray<cmState*> m_states;                             // +0x0C  owned
    uint32_t          m_slotMask;                           // +0x14
    cmBuildState      m_buildState = CM_BUILDING;           // +0x18  AddState does nothing for another value
    int32_t           m_resumeMode = kResumeState;          // +0x1C
};

/** cmMachine — runs state machines side by side. vtable @ 0x82056304 */
class cmMachine : public cmBlock {
public:
    cmMachine(const char* pName, cmBlockEnd end, const uint32_t& slotMask) : cmBlock(pName, end, slotMask) {
        m_type = CM_BLOCK_MACHINE;
    }
    ~cmMachine() override;                                  // [0]  @ 0x82272728, body @ 0x822730C8

    void End() override;                                    // [3]  @ 0x822731D8
    void BeginSample(cmBlockUpdateData* pData) override;    // [5]  @ 0x82273238
    void Sample(cmBlockUpdateData* pData) override;         // [6]  @ 0x822732D8
    void Update(cmBlockUpdateData* pData) override;         // [7]  @ 0x82273350
    void Stop() override;                                   // [9]  @ 0x822733A8
    void ShiftOrigin(const cmVec4& position) override;      // [10] @ 0x82273448

    /** For the values in slotMask. @ 0x822734C0 */
    cmStateMachine* AddStateMachine(const uint32_t& slotMask);
    /** After the last state. Expanded inline in the original. */
    void FinishBuilding() {
        m_buildState = CM_BUILT;
        for (cmStateMachine* pStateMachine : m_stateMachines) {
            pStateMachine->m_buildState = CM_BUILT;
        }
    }

    atArray<cmStateMachine*> m_stateMachines;               // +0x58  owned
    cmBuildState             m_buildState = CM_NOT_BUILT;   // +0x60
};

/** cmSimple — vtable @ 0x820562D0, 0x64 bytes. Its destructor (0x82273578) is that of cmMachine. */
class cmSimple : public cmMachine {
public:
    using cmMachine::cmMachine;
};

/** cmGang — vtable @ 0x82056338, 0x64 bytes */
class cmGang : public cmMachine {
public:
    using cmMachine::cmMachine;
};

/** cmMachineBank — machines, and the actions of their own that they have. vtable @ 0x8205636C, 0x1C bytes */
class cmMachineBank : public cmBlockBank {
public:
    cmMachineBank() : cmBlockBank(CM_BLOCK_MACHINE) {}
    ~cmMachineBank() override;                              // [0] @ 0x8216DCB8, body @ 0x822735D8
    void Begin(cmMachineRunner* /*pRunner*/) override {}    // [1]
    void End() override;                                    // [3] @ 0x82273788

    /** Null for an unknown name. @ 0x822737E8 */
    cmBlock* FindMachine(const char* pName) const;
    /** All callers give an empty suffix. @ 0x822738A0 */
    cmGang* CreateMachine(const char* pName, const char* pSuffix, cmBlockEnd end, const uint32_t& slotMask);

protected:
    atArray<cmBlockEntry*> m_machines;                      // +0x14  owned
};

}  // namespace rage
