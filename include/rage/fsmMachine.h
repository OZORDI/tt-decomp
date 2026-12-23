/**
 * rage/fsmMachine.h — Finite State Machine base class
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * fsmMachine — Finite State Machine base class
 * 
 * Base class for finite state machines used throughout the game.
 * Vtable @ 0x8204DD14
 * 
 * The C++ version of the class is StateMachine in src/game/network/pong_net_state_machine.hpp.
 */
typedef struct fsmMachine {
    void**    m_pVtable;         /* +0x00 */
    int32_t   m_numStates;       /* +0x04 */
    void**    m_pStates;         /* +0x08  each starts with a vtable */
    int32_t   m_currentState;    /* +0x0C  -1 if there is none */
    int32_t   m_requestedState;  /* +0x10  likewise */
} fsmMachine;

/**
 * fsmMachine_Destructor @ 0x822227A8 (was fsmMachine_Destructor_27A8) | size: 0x58
 * 
 * Original symbol: gameLoop_DestroyAudio_27A8 (auto-named, misleading)
 * Actual function: fsmMachine::~fsmMachine()
 * 
 * Destructor for fsmMachine base class:
 *   1. Sets vtable to fsmMachine base vtable (0x8204DD14)
 *   2. Frees m_pStates if non-null
 *   3. Sets final vtable to rage::datBase (0x820276C4)
 */
void fsmMachine_Destructor(fsmMachine* pMachine);

/** fsmMachine_Start @ 0x82222930 | size: 0x90 — creates the states and enters the first one. */
void fsmMachine_Start(void* pMachine, void* pArgument);

/** fsmMachine_Stop @ 0x822229C0 | size: 0xB4 — leaves the current state and destroys all of them. */
void fsmMachine_Stop(void* pMachine);

#ifdef __cplusplus
}
#endif
