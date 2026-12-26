/**
 * fsm_machine.hpp — state machines
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The screens, the logic of a match, the network game, the camera shots and the memory
 * card all derive their states from fsmState.
 */
#pragma once

#include <cstdint>

#include "rage/data/dat_base.hpp"

class fsmMachine;

/** One state of a fsmMachine. */
class fsmState : public rage::datBase {
public:
    ~fsmState() override = default;                                // [0]
    virtual void Create(fsmMachine* machine, void* argument); // [1]  @ 0x82222D48
    virtual void Destroy() { onDestroy(); }                     // [2]  @ 0x82222D68
    virtual void Reset() { onReset(); }                         // [3]  @ 0x82222D78
    virtual void Update() { onUpdate(); }                       // [4]  @ 0x82222D88
    virtual void Enter(int previousState) { onEnterState(previousState); }  // [5]  @ 0x82228BD8
    virtual void Exit(int nextState) { onExitState(nextState); }  // [6]  @ 0x82494130
    virtual void onCreate(void* /*argument*/) {}                // [7]
    virtual void onDestroy() {}                                 // [8]
    virtual void onReset() {}                                   // [9]
    virtual void onUpdate() {}                                  // [10]
    virtual void onEnterState(int /*previousState*/) {}         // [11]
    virtual void onExitState(int /*nextState*/) {}              // [12]
    virtual const char* GetName() const = 0;                    // [13]

    fsmMachine* m_pMachine = nullptr;   // +0x04
};

/** vtable @ 0x8204DD14 */
class fsmMachine : public rage::datBase {
public:
    static constexpr int kNoState = -1;

    ~fsmMachine() override;                     // [0]  @ 0x822227A8 (deleting: 0x82222758)
    virtual void Start(void* argument);           // [1]  @ 0x82222930
    virtual void Stop();                          // [2]  @ 0x822229C0
    virtual void Reset();                         // [3]  @ 0x82222A78
    virtual void Update();                        // [4]  @ 0x82222B20, through 0x823D1AD0 in NetDataQuery and NetStateSync
    virtual bool CanEnter(int state);             // [5]  @ 0x82222BA0
    virtual bool IsValidState(int state) const;   // [6]  @ 0x82222BF0
    virtual void ApplyTransition();               // [7]  @ 0x82222C18
    virtual void CreateStates(void* /*argument*/) {}            // [8]
    virtual void DestroyStates();                 // [9]  @ 0x82222CC8
    virtual void onReset() {}                     // [10]
    virtual void OnBeforeUpdate() {}              // [11]
    virtual void OnAfterUpdate() {}               // [12]
    virtual bool onIsStateChangeOK(int /*state*/) { return false; }  // [13]
    virtual void OnTransition() {}                // [14]

    /** Asks for another state. It is entered at the next Update. @ 0x82222800 */
    void SetNextState(int state);
    const char* GetStateName(int state) const;    // @ 0x822228B8

    int32_t m_stateCount = 0;              // +0x04
    fsmState** m_pStates = nullptr;           // +0x08
    int32_t m_currentState = kNoState;     // +0x0C
    int32_t m_requestedState = kNoState;   // +0x10

protected:
    /** The state the machine is in, null if there is none. */
    fsmState* GetCurrentState() const;
};
