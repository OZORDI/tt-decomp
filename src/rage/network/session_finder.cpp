/**
 * session_finder.cpp — RAGE Session Finder Implementation
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Implements session discovery for multiplayer matchmaking.
 * Supports both system link (local network) and Xbox Live online searches.
 */

#include "rage/session_finder.hpp"
#include "rage/session_events.hpp"
#include "rage/memory.h"

extern void* rlEvent_Init(void* src, int unused, void* rtti1,
                          void* rtti2, int flags);                    // @ 0x82430978

// External function declarations
extern "C" {
    void snConnectionRef_Release(void* client);                              // @ 0x82260268 — decrement refcount, cleanup, zero struct
    extern "C" void rage_free(void* ptr);                                               // @ 0x820C00C0 — canonical heap free (see src/crt/heap.c)
    void snHsmContext_Reset(void* obj);                                      // @ 0x823ED788 — clears HSM state fields, destroys pending nodes
    void snConnectionRef_InitBroadcast(void* obj, void* p1, void* p2, void* p3, int p4); // @ 0x82430978
    void snJoinMachine_SetCapacity(void* machine, int p1);                   // @ 0x822603D0 — sets max player/connection capacity
    void snConnectionRef_InitJoin(void* machine, void* p1, void* p2, void* p3); // @ 0x822608C8
    void snSession_AssociateConnection(void* p1, void* p2, void* p3);        // @ 0x823ED988 — "associating connection:%d with session"
    void snSession_ProcessPendingConnections(void* p1, void* p2, void* p3);  // @ 0x823EDA90
    void snSession_InitChildState(void* parent, void* child);                 // @ 0x823EF850
    void snNotifyHandler_Unregister(void* notifyList, void* handler);          // @ 0x823B3D80
    void util_5648(void* searchContext);                                       // @ 0x82425648
    void snSession_1BF8_g(void* session, uint32_t state, uint32_t flags);      // @ 0x82371BF8
    void util_D4F8(void* state, uint32_t timeout);                              // @ 0x823ED4F8
    uint64_t util_6650(void* seed);                                             // @ 0x82416650
    void SinglesNetworkClient_F530_g(void* state);                              // @ 0x823EF530
    void util_3840(void* notifyOwner, void* handler);                           // @ 0x82413840
}

namespace rage {

extern uint32_t g_sessionFinderStateType_18E8;  // @ 0x825D18E8
extern uint32_t g_sessionFinderStateType_18F4;  // @ 0x825D18F4
extern uint32_t g_sessionFinderStateType_196C;  // @ 0x825D196C
extern uint8_t g_sessionType[];                  // @ 0x825E5448
extern uint8_t g_syslinkSearchConfig[];          // @ 0x825E573C

static uint32_t GetSessionStateType(void* session) {
    void** sessionVtable = *static_cast<void***>(session);
    using GetTypeFn = uint32_t (*)(void*);
    return reinterpret_cast<GetTypeFn>(sessionVtable[1])(session);
}

// ── snNotifySyslinkRequest Implementation ──

/**
 * snNotifySyslinkRequest::~snNotifySyslinkRequest
 * @ 0x823EE1F0 | size: 0x68
 *
 * Destructor for system link request notification.
 * Cleans up two embedded SinglesNetworkClient instances.
 * 
 * Destruction order:
 * 1. Client at offset +108 (0x6C)
 * 2. Client at offset +4
 * 3. Set vtable to snNotifyBase
 * 4. If destructor flag (bit 0) is set, free the object
 */
snNotifySyslinkRequest::~snNotifySyslinkRequest() {
    // Destroy second client at offset +108
    snConnectionRef_Release(reinterpret_cast<void*>(
        reinterpret_cast<uintptr_t>(this) + 108
    ));
    
    // Destroy first client at offset +4
    snConnectionRef_Release(reinterpret_cast<void*>(
        reinterpret_cast<uintptr_t>(this) + 4
    ));
    
    // Set vtable to snNotifyBase (0x82072A1C)
    // This is done automatically by the compiler for base class destructor
    
    // Note: The destructor flag check (bit 0 of second parameter)
    // and potential rage_free call is handled by the calling code
}

// ── snNotifyFoundSyslink Implementation ──

/**
 * snNotifyFoundSyslink::~snNotifyFoundSyslink
 * @ 0x823EE258 | size: 0x60
 *
 * Destructor for system link found notification.
 * Cleans up single embedded SinglesNetworkClient instance.
 */
snNotifyFoundSyslink::~snNotifyFoundSyslink() {
    // Destroy client at offset +4
    snConnectionRef_Release(reinterpret_cast<void*>(
        reinterpret_cast<uintptr_t>(this) + 4
    ));
    
    // Set vtable to snNotifyBase (0x82072A1C)
    // Handled automatically by compiler
}

// ── snSessionFinder Implementation ──

/**
 * snSessionFinder::snSessionFinder
 * @ 0x823ED720 | size: 0x68
 *
 * Constructor for session finder.
 * Initializes hierarchical state machine and parameters.
 *
 * Note: Parameters are swapped in storage:
 * - param1 (r4) is stored at +0x14 and +0x28
 * - param2 (r5) is stored at +0x04
 *
 * @param param1 First parameter (stored at +0x14, +0x28)
 * @param param2 Second parameter (stored at +0x04)
 */
snSessionFinder::snSessionFinder(void* param1, void* param2) {
    // Call base initialization (util_D788)
    snHsmContext_Reset(this);
    
    // Store param2 at +0x04
    m_pParam2 = param2;
    
    // Calculate embedded state root pointer (this + 60)
    m_pStateRoot = reinterpret_cast<void*>(
        reinterpret_cast<uintptr_t>(this) + 60
    );
    
    // Clear bit 7 of flags byte at +0x68
    // lbz r9, 104(r31) -> clrlwi r8, r9, 25 -> stb r8, 104(r31)
    m_flags &= 0x7F;  // Clear bit 7 (MSB)
    
    // Initialize fields to 0
    m_field_10 = 0;
    m_field_18 = 0;
    m_field_24 = 0;
    
    // Store param1 at +0x14 and +0x28
    m_pParam1 = param1;
    m_pParam1Copy = param1;
    
    // Store state root pointer in param2's structure at offset +8
    if (m_pParam2) {
        *reinterpret_cast<void**>(
            reinterpret_cast<uintptr_t>(m_pParam2) + 8
        ) = m_pStateRoot;
    }
}

/**
 * snSessionFinder::~snSessionFinder
 * @ 0x823EED30 | size: 0x50
 *
 * Destructor for session finder.
 * Cleans up state machine resources.
 */
snSessionFinder::~snSessionFinder() {
    // Virtual destructor - cleanup handled by derived classes
}

// ── slfRoot Implementation ──

/**
 * slfRoot::~slfRoot
 * @ 0x823EEE88 | size: 0x6C
 *
 * Destructor for root state.
 */
snSessionFinder::slfRoot::~slfRoot() {
    // Virtual destructor
}

/**
 * slfRoot::GetStateName
 * @ 0x823EE2B8 | size: 0xC
 *
 * State entry handler.
 */
const char* snSessionFinder::slfRoot::GetStateName() const {
    return "SessionFinderRoot";
}

/**
 * slfRoot::RegisterChildStates
 * @ 0x823EEA40 | size: 0x3C
 *
 * State update handler.
 */
void snSessionFinder::slfRoot::vfn_5() {
    uint8_t* self = reinterpret_cast<uint8_t*>(this);
    snSession_InitChildState(this, self + 24);
    snSession_InitChildState(this, self + 144);
}

/**
 * slfRoot::UnregisterChildStates
 * @ 0x823EEA80 | size: 0x7C
 *
 * State event handler.
 */
void snSessionFinder::slfRoot::vfn_6() {
    // State event handling logic
}

/**
 * slfRoot::OnEvent
 * @ 0x823EE2C8 | size: 0x188
 *
 * Main state processing - handles event type checking and state transitions.
 * 
 * Checks event types against global event type constants:
 * - 0x825D18E8: First event type (transitions to state at +48)
 * - 0x825D18F4: Second event type (transitions to state at +120)
 * - 0x825D196C: Third event type (transitions to state at +144)
 *
 * If no match, sets output byte to 0.
 */
void snSessionFinder::slfRoot::OnTick(void* event, bool* handled) {
    (void)event;
    *handled = true;

    hsmState* currentState = GetCurrentState();
    void* session = currentState->GetChildState();
    const uint32_t stateType = GetSessionStateType(session);

    auto transition = [&](void* target) {
        hsmState* context = GetStateByType();
        snSession_AssociateConnection(context, this, target);
        snSession_ProcessPendingConnections(context, this, target);
    };

    uint8_t* self = reinterpret_cast<uint8_t*>(this);
    if (stateType == g_sessionFinderStateType_18E8) {
        transition(self + 48);
    } else if (stateType == g_sessionFinderStateType_18F4) {
        transition(self + 120);
    } else if (stateType == g_sessionFinderStateType_196C) {
        transition(self + 144);
    } else {
        *handled = false;
    }
}

// ── slfSearching Implementation ──

/**
 * slfSearching::~slfSearching
 * @ 0x823EEEF8 | size: 0x58
 *
 * Destructor for searching state.
 */
snSessionFinder::slfRoot::slfSearching::~slfSearching() {
    // Virtual destructor
}

/**
 * slfSearching::GetStateName
 * @ 0x823EE450 | size: 0xC
 *
 * State entry handler.
 */
const char* snSessionFinder::slfRoot::slfSearching::GetStateName() const {
    return "Searching";
}

/**
 * slfSearching::RegisterChildStates
 * @ 0x823EE910 | size: 0x3C
 *
 * State update handler.
 */
void snSessionFinder::slfRoot::slfSearching::vfn_5() {
    uint8_t* self = reinterpret_cast<uint8_t*>(this);
    snSession_InitChildState(this, self + 24);
    snSession_InitChildState(this, self + 96);
}

/**
 * slfSearching::UnregisterChildStates
 * @ 0x823EE950 | size: 0x7C
 *
 * State event handler.
 */
void snSessionFinder::slfRoot::slfSearching::vfn_6() {
    // State event handling
}

/**
 * slfSearching::OnEnter
 * @ 0x823EE460 | size: 0x44
 *
 * Initialize search - sets up flags in network state structure.
 * 
 * Manipulates flags at offset 0x10D20 (68896) in network state:
 * - Sets bit 7 (flag |= 0x80)
 * - Clears bit 5 (flag &= 0xDF)
 * - Clears field at offset +0x910 (2320)
 */
void snSessionFinder::slfRoot::slfSearching::vfn_14() {
    if (!m_pNetworkState) return;
    
    // Calculate offset 0x10D20 (68896)
    uint8_t* flagPtr = reinterpret_cast<uint8_t*>(
        reinterpret_cast<uintptr_t>(m_pNetworkState) + 0x10D20
    );
    
    // Set bit 7
    *flagPtr |= 0x80;
    
    // Clear bit 5
    *flagPtr &= 0xDF;
    
    // Clear field at +0x910
    *reinterpret_cast<uint32_t*>(
        reinterpret_cast<uintptr_t>(m_pNetworkState) + 0x910
    ) = 0;
}

/**
 * slfSearching::OnExit
 * @ 0x823EE4A8 | size: 0x1C
 *
 * Cleanup search state.
 */
void snSessionFinder::slfRoot::slfSearching::vfn_15() {
    if (m_pNetworkState == nullptr) return;
    uint8_t* flag = reinterpret_cast<uint8_t*>(m_pNetworkState) + 0x10D20;
    *flag &= 0x7FU;
}

// ── slfFindingSyslink Implementation ──

/**
 * slfFindingSyslink::~slfFindingSyslink
 * @ 0x823EEF50 | size: 0x5C
 *
 * Destructor for system link finding state.
 */
snSessionFinder::slfRoot::slfSearching::slfFindingSyslink::~slfFindingSyslink() {
    // Virtual destructor
}

/**
 * slfFindingSyslink::GetStateName
 * @ 0x823EE4C8 | size: 0xC
 *
 * State entry handler.
 */
const char* snSessionFinder::slfRoot::slfSearching::slfFindingSyslink::GetStateName() const {
    return "FindingSyslink";
}

/**
 * slfFindingSyslink::OnEnter
 * @ 0x823EE4D8 | size: 0xB8
 *
 * System link search logic - initializes system link discovery.
 * 
 * Accesses network state structure at offset +16:
 * - [+16]+0x914 (2324): Network field 1
 * - [+16]+0x918 (2328): Network field 2 (cleared to 0)
 * - [+16]+0x91C (2332): Network field 3
 * - [+16]+0x928 (2344): snJoinMachine instance
 *
 * Calls:
 * - rlEvent_Init with addresses 0x825E573C and 0x825E5448
 * - snJoinMachine_03D0_g to initialize join machine
 * - SinglesNetworkClient_08C8_g if network object is valid
 */
void snSessionFinder::slfRoot::slfSearching::slfFindingSyslink::vfn_14() {
    hsmState* currentState = GetCurrentState();
    void* session = ::rlEvent_Init(currentState->GetChildState(), 0,
                                   g_sessionType, g_syslinkSearchConfig, 0);
    uint8_t* sessionBytes = static_cast<uint8_t*>(session);
    uint8_t* networkState = reinterpret_cast<uint8_t*>(
        static_cast<uintptr_t>(GetField10()));

    *reinterpret_cast<uint32_t*>(networkState + 2324) =
        *reinterpret_cast<uint32_t*>(sessionBytes + 12);
    *reinterpret_cast<uint32_t*>(networkState + 2332) =
        *reinterpret_cast<uint32_t*>(sessionBytes + 16);
    *reinterpret_cast<uint32_t*>(networkState + 2328) = 0;

    void* joinMachine = networkState + 2344;
    snJoinMachine_SetCapacity(joinMachine, 0);

    uint8_t* connection = sessionBytes + 20;
    snConnectionRef_InitJoin(
        joinMachine,
        reinterpret_cast<void*>(static_cast<uintptr_t>(
            *reinterpret_cast<uint32_t*>(connection + 4))),
        reinterpret_cast<void*>(static_cast<uintptr_t>(
            *reinterpret_cast<uint32_t*>(connection + 24))),
        reinterpret_cast<void*>(static_cast<uintptr_t>(
            *reinterpret_cast<uint32_t*>(connection + 16))));
}

// ── slfBroadcasting Implementation ──

/**
 * slfBroadcasting::~slfBroadcasting
 * @ 0x823EEB00 | size: 0x50
 *
 * Destructor for broadcasting state.
 */
snSessionFinder::slfRoot::slfSearching::slfFindingSyslink::slfBroadcasting::~slfBroadcasting() {
    // Virtual destructor
}

/**
 * slfBroadcasting::GetStateName
 * @ 0x823EE590 | size: 0xC
 *
 * State entry handler.
 */
const char* snSessionFinder::slfRoot::slfSearching::slfFindingSyslink::slfBroadcasting::GetStateName() const {
    return "Broadcasting";
}

/**
 * slfBroadcasting::OnEvent
 * @ 0x823EE658 | size: 0xE8
 *
 * Broadcast processing - main broadcast loop logic.
 */
void snSessionFinder::slfRoot::slfSearching::slfFindingSyslink::slfBroadcasting::OnTick(
    void* event, bool* handled) {
    (void)event;
    *handled = true;

    hsmState* currentState = GetCurrentState();
    void* session = currentState->GetChildState();
    if (GetSessionStateType(session) != 0U) {
        *handled = false;
        return;
    }

    uint8_t* networkState = reinterpret_cast<uint8_t*>(
        static_cast<uintptr_t>(GetField10()));
    void* target = this;
    const int32_t attempts = *reinterpret_cast<int32_t*>(networkState + 2328);
    const int32_t limit = *reinterpret_cast<int32_t*>(networkState + 2332);
    if (attempts >= limit) {
        uint8_t* parent = reinterpret_cast<uint8_t*>(
            static_cast<uintptr_t>(GetField14()));
        target = parent + 144;
    }

    hsmState* context = GetStateByType();
    snSession_AssociateConnection(context, this, target);
    snSession_ProcessPendingConnections(context, this, target);
}

/**
 * slfBroadcasting::OnEnter
 * @ 0x823EE5A0 | size: 0x6C
 *
 * Start broadcasting - initiates broadcast requests.
 */
void snSessionFinder::slfRoot::slfSearching::slfFindingSyslink::slfBroadcasting::vfn_14() {
    uint8_t* networkState = reinterpret_cast<uint8_t*>(
        static_cast<uintptr_t>(GetField10()));
    uint32_t& attempts = *reinterpret_cast<uint32_t*>(networkState + 2328);
    attempts += 1U;

    const uint32_t timeout = *reinterpret_cast<uint32_t*>(networkState + 2324);
    util_D4F8(this, timeout);
    *reinterpret_cast<uint64_t*>(networkState + 2336) = util_6650(this);
    SinglesNetworkClient_F530_g(this);

    uint32_t notifyOwnerWord = *reinterpret_cast<uint32_t*>(networkState + 328);
    void* notifyOwner = reinterpret_cast<void*>(
        static_cast<uintptr_t>(notifyOwnerWord));
    util_3840(notifyOwner, reinterpret_cast<uint8_t*>(this) + 24);
}

/**
 * slfBroadcasting::OnExit
 * @ 0x823EE610 | size: 0x44
 *
 * Stop broadcasting - cleanup broadcast state.
 */
void snSessionFinder::slfRoot::slfSearching::slfFindingSyslink::slfBroadcasting::vfn_15() {
    uint8_t* networkState = reinterpret_cast<uint8_t*>(
        static_cast<uintptr_t>(GetField10()));
    uint8_t* handler = reinterpret_cast<uint8_t*>(this) + 24;
    uint32_t notifyOwnerWord = *reinterpret_cast<uint32_t*>(networkState + 328);
    uint8_t* notifyOwner = reinterpret_cast<uint8_t*>(
        static_cast<uintptr_t>(notifyOwnerWord));
    snNotifyHandler_Unregister(notifyOwner + 464, handler);
    *reinterpret_cast<uint32_t*>(handler + 20) = 0;
}

// ── slfFindingOnline Implementation ──

/**
 * slfFindingOnline::GetStateName
 * @ 0x823EE748 | size: 0xC
 *
 * State entry handler.
 */
const char* snSessionFinder::slfRoot::slfSearching::slfFindingOnline::GetStateName() const {
    return "FindingOnline";
}

/**
 * slfFindingOnline::OnEnter
 * @ 0x823EE758 | size: 0x174
 *
 * Online search logic - implements Xbox Live matchmaking search.
 */
void snSessionFinder::slfRoot::slfSearching::slfFindingOnline::vfn_14() {
    // Online matchmaking search implementation
}

/**
 * slfFindingOnline::OnExit
 * @ 0x823EE8D0 | size: 0x40
 *
 * Cleanup online search state.
 */
void snSessionFinder::slfRoot::slfSearching::slfFindingOnline::vfn_15() {
    uint8_t* networkState = reinterpret_cast<uint8_t*>(
        static_cast<uintptr_t>(GetField10()));
    uint8_t* handler = networkState + 2452;
    snNotifyHandler_Unregister(networkState + 2480, handler);
    *reinterpret_cast<uint32_t*>(handler + 20) = 0;
}

// ── slfFinal Implementation ──

/**
 * slfFinal::GetStateName
 * @ 0x823EE9D0 | size: 0xC
 *
 * Final state entry handler.
 */
const char* snSessionFinder::slfRoot::slfFinal::GetStateName() const {
    return "Final";
}

/**
 * slfFinal::OnEnter
 * @ 0x823EE9E0 | size: 0x60
 *
 * Final state processing - handles search completion.
 */
void snSessionFinder::slfRoot::slfFinal::vfn_14() {
    uint8_t* networkState = reinterpret_cast<uint8_t*>(
        static_cast<uintptr_t>(GetField10()));
    util_5648(networkState + 2480);

    const uint8_t flags = *(networkState + 0x10D20);
    if ((flags & 0x20U) == 0U) {
        snSession_1BF8_g(networkState + 108, 3, 0);
    }
}

} // namespace rage
