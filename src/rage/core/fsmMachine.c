#include <stddef.h>
/**
 * rage/fsmMachine.c — Finite State Machine base class implementation
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/fsmMachine.h"
#include <stdint.h>

/* Heap free @ 0x820C00C0 */
extern void rage_free(void* ptr);

/* fsmMachine base vtable @ 0x8204DD14 */
extern void* fsmMachine_vtable;  /* lbl_8204DD14 */

/* rage::datBase vtable @ 0x820276C4 */
extern void* rage_datBase_vtable;  /* lbl_820276C4 */

/**
 * fsmMachine_Destroy @ 0x822227A8 | size: 0x58
 * 
 * Original symbol: gameLoop_DestroyAudio_27A8 (auto-named, misleading)
 * Actual function: fsmMachine::~fsmMachine()
 * 
 * Destructor for fsmMachine base class. This is the standard two-phase
 * C++ destructor pattern seen in PowerPC ABI:
 *   1. Set vtable to derived class vtable (fsmMachine @ 0x8204DD14)
 *   2. Free owned resources (m_pStates at +0x08)
 *   3. Set vtable to base class vtable (rage::datBase @ 0x820276C4)
 * 
 * The function is called from subclass destructors before they free
 * their own memory.
 */
void fsmMachine_Destroy(fsmMachine* pMachine)
{
    /* Set vtable to fsmMachine (derived class cleanup phase) */
    pMachine->m_pVtable = (void**)&fsmMachine_vtable;
    
    /* Free state data if allocated */
    if (pMachine->m_pStates != NULL) {
        rage_free(pMachine->m_pStates);
        pMachine->m_pStates = NULL;
    }
    
    /* Set vtable to rage::datBase (base class cleanup phase) */
    pMachine->m_pVtable = (void**)&rage_datBase_vtable;
}

/* The next two exist for render_loop.c, which is C code. */

/** fsmMachine_Start @ 0x82222930 | size: 0x90 */
void fsmMachine_Start(void* pSelf, void* pArgument)
{
    typedef void (*MachineMethod)(fsmMachine*);
    typedef void (*CreateState)(void* pState, fsmMachine* pMachine, void* pArgument);
    fsmMachine* const pMachine = (fsmMachine*)pSelf;

    pMachine->m_requestedState = -1;
    ((MachineMethod)pMachine->m_pVtable[8])(pMachine); /* CreateStates */
    for (int32_t i = 0; i < pMachine->m_numStates; ++i) {
        void* const pState = pMachine->m_pStates[i];
        ((CreateState)(*(void***)pState)[1])(pState, pMachine, pArgument);
    }
    ((MachineMethod)pMachine->m_pVtable[3])(pMachine); /* Reset */
}

/** fsmMachine_Stop @ 0x822229C0 | size: 0xB4 */
void fsmMachine_Stop(void* pSelf)
{
    typedef void (*MachineMethod)(fsmMachine*);
    typedef void (*StateMethod)(void* pState);
    typedef void (*ExitState)(void* pState, int32_t nextState);
    fsmMachine* const pMachine = (fsmMachine*)pSelf;

    if (pMachine->m_numStates != 0 && pMachine->m_pStates != NULL && pMachine->m_currentState != -1) {
        void* const pState = pMachine->m_pStates[pMachine->m_currentState];
        ((ExitState)(*(void***)pState)[6])(pState, -1);
    }
    for (int32_t i = 0; i < pMachine->m_numStates; ++i) {
        void* const pState = pMachine->m_pStates[i];
        ((StateMethod)(*(void***)pState)[2])(pState);
    }
    ((MachineMethod)pMachine->m_pVtable[9])(pMachine); /* DestroyStates */
}
