/**
 * fsm_machine.cpp — state machines
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/core/fsm_machine.hpp"

#include "rage/debug_log.h"

/** fsmState::Create @ 0x82222D48 | size: 0x18 */
void fsmState::Create(fsmMachine* machine, void* argument) {
    m_pMachine = machine;
    onCreate(argument);
}

/** Frees the array only; Stop() deletes the states. @ 0x822227A8 */
fsmMachine::~fsmMachine() {
    if (m_pStates != nullptr) {
        delete[] m_pStates;
        m_pStates = nullptr;
    }
}

fsmState* fsmMachine::GetCurrentState() const {
    return m_currentState != kNoState ? m_pStates[m_currentState] : nullptr;
}

/** fsmMachine::Start @ 0x82222930 | size: 0x90 */
void fsmMachine::Start(void* argument) {
    m_requestedState = kNoState;
    CreateStates(argument);
    for (int i = 0; i < m_stateCount; ++i) {
        m_pStates[i]->Create(this, argument);
    }
    Reset();
}

/** fsmMachine::Stop @ 0x822229C0 | size: 0xB4 */
void fsmMachine::Stop() {
    if (m_stateCount != 0 && m_pStates != nullptr && m_currentState != kNoState) {
        m_pStates[m_currentState]->Exit(kNoState);
    }
    for (int i = 0; i < m_stateCount; ++i) {
        m_pStates[i]->Destroy();
    }
    DestroyStates();
}

/** fsmMachine::Reset @ 0x82222A78 | size: 0xA4 */
void fsmMachine::Reset() {
    m_requestedState = kNoState;
    onReset();
    for (int i = 0; i < m_stateCount; ++i) {
        m_pStates[i]->Reset();
    }
    m_currentState = 0;
    if (m_pStates != nullptr && m_pStates[0] != nullptr) {
        m_pStates[0]->Enter(kNoState);
    }
}

/** fsmMachine::Update @ 0x82222B20 | size: 0x80 */
void fsmMachine::Update() {
    ApplyTransition();
    OnBeforeUpdate();
    m_pStates[m_currentState]->Update();
    OnAfterUpdate();
}

/** fsmMachine::CanEnter @ 0x82222BA0 | size: 0x50 */
bool fsmMachine::CanEnter(int state) {
    return state > kNoState && onIsStateChangeOK(state);
}

/** fsmMachine::IsValidState @ 0x82222BF0 | size: 0x28 */
bool fsmMachine::IsValidState(int state) const {
    return state > kNoState && state < m_stateCount;
}

/**
 * fsmMachine::ApplyTransition @ 0x82222C18 | size: 0xAC
 *
 * A state may ask for the next one while it is entered; at most 20 transitions
 * are made in one call.
 */
void fsmMachine::ApplyTransition() {
    constexpr int kMaxTransitions = 20;
    for (int i = 0; i < kMaxTransitions && m_requestedState != kNoState; ++i) {
        OnTransition();
        const int previousState = m_currentState;
        m_pStates[previousState]->Exit(m_requestedState);
        m_currentState = m_requestedState;
        m_requestedState = kNoState;
        m_pStates[m_currentState]->Enter(previousState);
    }
}

/** fsmMachine::DestroyStates @ 0x82222CC8 | size: 0x80 */
void fsmMachine::DestroyStates() {
    if (m_pStates == nullptr) {
        return;
    }
    for (int i = 0; i < m_stateCount; ++i) {
        delete m_pStates[i];
    }
    delete[] m_pStates;
    m_pStates = nullptr;
}

/** fsmMachine::GetStateName @ 0x822228B8 | size: 0x78 */
const char* fsmMachine::GetStateName(int state) const {
    return IsValidState(state) ? m_pStates[state]->GetName() : "UNKNOWN";
}

/** fsmMachine::SetNextState @ 0x82222800 | size: 0xB8 */
void fsmMachine::SetNextState(int state) {
    if (m_requestedState != kNoState) {
        rage_DebugLog("Attempting to set next machine state to %s (%d) when it is already %s (%d)",
                      GetStateName(state), state, GetStateName(m_requestedState), m_requestedState);
    }
    if (CanEnter(state)) {
        m_requestedState = state;
    } else {
        rage_DebugLog("Invalid state transition (%s -> %s)", GetStateName(m_currentState),
                      GetStateName(state));
    }
}
