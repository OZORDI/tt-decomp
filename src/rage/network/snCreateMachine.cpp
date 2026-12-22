/**
 * snCreateMachine.cpp — Session Network Create Machine Implementation
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Implementation of hierarchical state machine for session creation.
 * Manages the complex flow of creating, configuring, and starting network sessions.
 */

#include "rage/snCreateMachine.hpp"
#include "rage/memory.h"
#include <cstring>

extern void* rlEvent_Init(void* src, int unused, void* rtti1,
                          void* rtti2, int flags);                    // @ 0x82430978

namespace rage {

struct hsmEventRecord {
    void* vtable;
};

static uint32_t GetSessionStateType(void* session) {
    void** sessionVtable = *static_cast<void***>(session);
    using GetTypeFn = uint32_t (*)(void*);
    return reinterpret_cast<GetTypeFn>(sessionVtable[1])(session);
}

// Forward declarations for HSM / session utility functions
extern void snSession_AssociateConnection(void* context, void* state,
                                          void* connection);           // @ 0x823ED988
extern void snSession_ProcessPendingConnections(void* context, void* state,
                                                 void* connection);    // @ 0x823EDA90
extern void snHsmState_Init(void* ctx, void* base);                     // @ 0x823DDA08 — init HSM state, set vtables
extern void snHsmState_QueueTransition(void* ctx, void* base);          // @ 0x823E93D0 — allocates + links child node into session list
extern void snHsmContext_SetMaxTransitions(void* ctx, void* base);      // @ 0x823ED4F8 — sets max transition count + flag
extern void snMachine_DestroyNotifyHandlers(void* ctx, void* base);     // @ 0x823E53A8 — tears down notify handlers
extern void snLinkedList_InsertNode(void* ctx, void* base);             // @ 0x823DD170 — doubly-linked list insert
extern uint64_t snSession_GetSessionHandle(void* seed);                 // @ 0x82416650 — returns session handle
extern void snSession_InitChildState(void* machine, void* childState);  // @ 0x823EF850 — init child state with parent context
extern void snNotifyHandler_Unregister(void* notifyList, void* callback); // @ 0x823B3D80 — unregister notification handler
extern bool xamSession_Start(void* xamContext);                          // @ 0x8236E6C0 — XAM session start
extern bool xamSession_Delete(void* xamContext);                         // @ 0x8236EAB8 — XAM session delete
extern bool xamSession_Register(void* xamContext, uint32_t sessionId,
                                void* arg16, uint32_t arg272);           // @ 0x8236DD68
extern void snSession_ForwardStartFailed(void* state, void* event);     // @ 0x823E95D8 — forward event to session (start variant)
extern void snSession_ForwardApplyFailed(void* state, void* event);     // @ 0x823E9530 — forward event to session (apply variant)

// External functions
extern "C" void rage_free(void* ptr);                                       // @ 0x820C00C0 — canonical heap free (see src/crt/heap.c)
extern void snSession_QueryConfigStatus(void* ctx, void* base);         // @ 0x823DA940
extern void* snSession_RetrieveConfig(void* tree, void* key);           // @ 0x823DC2B0
extern bool snSession_ProcessJoinRequest(void* machine);                // @ 0x823F2178
extern void nop_DebugLog(void* ctx, void* base);                        // @ 0x8240E6D0 — 4-byte no-op (stripped debug logging)
extern void snSession_AddNode(void* ctx, void* base);                   // @ 0x823EC068
extern bool xamSession_CreateHost(void* xamContext, uint32_t sessionId,
                                  uint32_t arg16, uint32_t arg20,
                                  uint32_t arg24, void* arg28,
                                  uint32_t arg284);                     // @ 0x8236D758
extern bool xamSession_CreateGuest(void* xamContext, uint32_t sessionId,
                                   uint32_t arg16, void* arg20,
                                   uint32_t arg116,
                                   uint32_t privateFlag);               // @ 0x8236D900
extern bool xamSession_ApplyConfig(void* xamContext, void* config);      // @ 0x8236DAB8

// Global state type identifiers
extern uint32_t g_stateType_CreatingHost;       // @ 0x825D1888
extern uint32_t g_stateType_CreatingGuest;      // @ 0x825D1894
extern uint32_t g_stateType_CreatingOffline;    // @ 0x825D187C
extern uint32_t g_stateType_StartingSession;    // @ 0x825D1AA4
extern uint32_t g_stateType_DestroyingSession;  // @ 0x825D1A8C

// Session configuration data blocks
extern uint8_t g_offlineSessionConfig[];        // @ 0x825E51B0 — offline session config (36 bytes)
extern uint8_t g_sessionType[];                 // @ 0x825E5448 — session type descriptor (28 bytes)
extern uint8_t g_applyConfigData[];             // @ 0x825E57FC — apply config data (40 bytes)

// Named vtable pointers (RTTI-verified)
extern void* g_vtbl_EvtCreateFailed;            // @ 0x82072A28 — rage::EvtCreateFailed
extern void* g_vtbl_EvtApplyConfigFailed;       // @ 0x82072A64 — rage::EvtApplyConfigFailed
extern void* g_vtbl_EvtStartSessionFailed;      // @ 0x82072A8C — rage::EvtStartSessionFailed

// State completion callback thunks (function pointers stored in m_pStateVtable)
extern void snHsmCreatingOffline_OnComplete();   // @ 0x823EB0D0 — thunk for CreatingOffline completion
extern void snHsmApplyingConfig_OnComplete();    // @ 0x823EB0E0 — thunk for ApplyingConfig completion
extern void snHsmStartingSession_OnComplete();   // @ 0x823EB0E8 — thunk for StartingSession completion
extern void snHsmDestroyingSession_OnComplete(); // @ 0x823EB0F0 — thunk for DestroyingSession completion

// ────────────────────────────────────────────────────────────────────────────
// snCreateMachine Base Implementation
// ────────────────────────────────────────────────────────────────────────────

/**
 * snCreateMachine::~snCreateMachine @ 0x823E5CC0 | size: 0x50
 * 
 * Destructor - cleans up state machine resources.
 * Calls base cleanup and optionally frees memory.
 */
snCreateMachine::~snCreateMachine() {
    // Call base state cleanup
    snMachine_DestroyNotifyHandlers(this, nullptr);
    
    // Note: Memory freeing handled by caller based on flags
    // If delete flag is set, rage_free is called
}

/**
 * snCreateMachine::GetStateName @ 0x823DDA60 | size: 0xC
 * 
 * Returns the state machine name string.
 */
const char* snCreateMachine::GetStateName() const {
    // @ 0x82074160 — "CreateMachine"
    extern const char g_str_snCreateMachine[];
    return g_str_snCreateMachine;
}

/**
 * snCreateMachine::OnUpdate @ 0x823DDA70 | size: 0x3C
 * 
 * Called each frame to update the state machine.
 * Initializes state context and clears session data.
 */
void snCreateMachine::OnUpdate() {
    // Clear state context pointers
    m_pCurrentHsmState = nullptr;
    m_pStateVtable = nullptr;
    
    // Clear session data
    m_sessionId = 0;
    m_sessionHandle = 0;
    m_field_120 = 0;
    m_retryCount = 0;
    
    // Clear flags (preserve upper bits)
    m_flags = m_flags & 0x7F;
    
    // Initialize state context with network client
    void* stateContext = m_pStateContext;
    (void)stateContext;
    if (m_pNetworkClient) {
        // Call network client initialization
        snLinkedList_InsertNode(this, nullptr);
    }
}

/**
 * snCreateMachine::OnEnter @ 0x823DDAB0 | size: 0x194
 * 
 * Called when entering the create machine state.
 * Determines which sub-state to transition to based on current session state.
 */
void snCreateMachine::OnEnter() {
    // Get current state from state machine
    hsmState* currentState = GetCurrentState();
    if (!currentState) return;
    
    // Get session from current state (+0x0C = m_pChildState)
    void* session = reinterpret_cast<void*>(currentState->GetChildState());
    if (!session) return;

    // Get state type identifier via virtual call (slot 1).
    const uint32_t stateType = GetSessionStateType(session);

    // Check if we're creating as host
    if (stateType == g_stateType_CreatingHost) {
        hsmState* hostState = GetStateByType();
        if (hostState) {
            // Transition to CreatingHost child state (+0x54)
            snSession_AssociateConnection(hostState, this, &m_creatingHost);
            snSession_ProcessPendingConnections(hostState, this, &m_creatingHost);
        }
        return;
    }

    // Check if we're creating as guest
    if (stateType == g_stateType_CreatingGuest) {
        hsmState* guestState = GetStateByType();
        if (guestState) {
            // Transition to CreatingGuest child state (+0x6C)
            snSession_AssociateConnection(guestState, this, &m_creatingGuest);
            snSession_ProcessPendingConnections(guestState, this, &m_creatingGuest);
        }
        return;
    }

    // Check if we're creating offline
    if (stateType == g_stateType_CreatingOffline) {
        hsmState* offlineState = GetStateByType();
        if (offlineState) {
            // Transition to CreatingOffline child state (+0x84)
            snSession_AssociateConnection(offlineState, this, &m_creatingOffline);
            snSession_ProcessPendingConnections(offlineState, this, &m_creatingOffline);
        }
        return;
    }
    
    // Unknown state type - create error notification
    snHsmState_Init(this, nullptr);
    snHsmState_QueueTransition(this, nullptr);
}

/**
 * snCreateMachine::InitializeChildStates @ 0x823DEBC0 | size: 0x78
 *
 * Initializes all child HSM states by linking them to this machine's
 * session context and network client. Each child state at a fixed offset
 * is registered via snSession_InitChildState.
 */
void snCreateMachine::InitializeChildStates() {
    // All 7 embedded child HSM states within snCreateMachine
    hsmState* childStates[] = {
        &m_creatingHost,       // +0x54 (84)
        &m_creatingGuest,      // +0x6C (108)
        &m_creatingOffline,    // +0x84 (132)
        &m_requestingConfig,   // +0x9C (156)
        &m_applyingConfig,     // +0xCC (204)
        &m_startingSession,    // +0xE4 (228)
        &m_destroyingSession,  // +0xFC (252)
    };

    for (int i = 0; i < 7; i++) {
        snSession_InitChildState(this, childStates[i]);
    }
}

/**
 * snCreateMachine::ShutdownChildStates @ 0x823DEC38 | size: 0x130
 *
 * Shuts down all child HSM states. For each child state that has a
 * non-null parent reference (offset +8), clears the parent and calls
 * the virtual shutdown method (vtable slot 4).
 */
void snCreateMachine::ShutdownChildStates() {
    // Same 7 embedded child states as InitializeChildStates
    hsmState* childStates[] = {
        &m_creatingHost,       // +0x54 (84)
        &m_creatingGuest,      // +0x6C (108)
        &m_creatingOffline,    // +0x84 (132)
        &m_requestingConfig,   // +0x9C (156)
        &m_applyingConfig,     // +0xCC (204)
        &m_startingSession,    // +0xE4 (228)
        &m_destroyingSession,  // +0xFC (252)
    };

    for (int i = 0; i < 7; i++) {
        hsmState* childState = childStates[i];
        // Check if child has a parent reference (+0x08 = m_pParentState)
        if (childState->GetParentState() != nullptr) {
            childState->ClearParentState();
            // Call virtual shutdown (slot 4)
            childState->Reset();
        }
    }
}

/**
 * snCreateMachine::UnregisterNotifyHandler @ 0x823F27E8 | size: 0x40
 *
 * Unregisters the notification handler from the network client's
 * notify list, then clears the local callback pointer.
 */
void snCreateMachine::UnregisterNotifyHandler() {
    // Get the network client from the parent machine context
    SinglesNetworkClient* client = m_pNetworkClient;
    // Access the notify handler list at client+0xF0
    void* notifyList = (void*)((char*)client + 0xF0);  // m_notifyHandlerList
    // Unregister the notification callback embedded at this+0x18 (m_pStateContext)
    snNotifyHandler_Unregister(notifyList, m_pStateContext);
    // Clear the callback data pointer at m_pStateContext+0x14
    *(uint32_t*)((char*)m_pStateContext + 0x14) = 0;
}

// ────────────────────────────────────────────────────────────────────────────
// snHsmCreatingHost Implementation
// ────────────────────────────────────────────────────────────────────────────

/**
 * snHsmCreatingHost::~snHsmCreatingHost @ 0x823E5FC8 | size: 0x50
 * 
 * Destructor for host creation state.
 */
snHsmCreatingHost::~snHsmCreatingHost() {
    // Cleanup handled by base class
}

/**
 * snHsmCreatingHost::GetStateName @ 0x823DDC48 | size: 0xC
 * 
 * Returns state name string.
 */
const char* snHsmCreatingHost::GetStateName() const {
    // @ 0x82074170 — "CreatingHost"
    extern const char g_str_snHsmCreatingHost[];
    return g_str_snHsmCreatingHost;
}

/**
 * snHsmCreatingHost::OnUpdate @ 0x823DDC58 | size: 0x100
 * 
 * Updates host creation state.
 * Creates session as host and initiates network setup.
 */
void snHsmCreatingHost::OnUpdate() {
    snCreateMachine* machine = reinterpret_cast<snCreateMachine*>(
        static_cast<uintptr_t>(m_field_14));
    extern uint8_t g_hostSessionConfig[];  // @ 0x825E51F8

    hsmState* currentState = GetCurrentState();
    void* session = ::rlEvent_Init(currentState->GetChildState(), 0,
                                   g_sessionType, g_hostSessionConfig, 0);
    uint8_t* sessionBytes = static_cast<uint8_t*>(session);
    machine->m_sessionId = *reinterpret_cast<uint32_t*>(sessionBytes + 12);
    machine->m_sessionHandle = snSession_GetSessionHandle(session);

    currentState = machine->GetCurrentState();
    session = ::rlEvent_Init(currentState->GetChildState(), 0,
                             g_sessionType, g_hostSessionConfig, 0);
    sessionBytes = static_cast<uint8_t*>(session);

    void* networkClient = reinterpret_cast<void*>(
        static_cast<uintptr_t>(machine->GetField10()));
    void* xamContext = static_cast<uint8_t*>(networkClient) + 232;
    const bool success = xamSession_CreateHost(
        xamContext,
        *reinterpret_cast<uint32_t*>(sessionBytes + 12),
        *reinterpret_cast<uint32_t*>(sessionBytes + 16),
        *reinterpret_cast<uint32_t*>(sessionBytes + 20),
        *reinterpret_cast<uint32_t*>(sessionBytes + 24),
        sessionBytes + 28,
        *reinterpret_cast<uint32_t*>(sessionBytes + 284));
    if (!success) {
        hsmEventRecord failEvent;
        snHsmState_Init(&failEvent, nullptr);
        failEvent.vtable = &g_vtbl_EvtCreateFailed;
        snHsmState_QueueTransition(this, &failEvent);
    }

    extern void snHsmCreatingHost_OnComplete(); // @ 0x82031B10
    machine->m_pCurrentHsmState = this;
    machine->m_pStateVtable = reinterpret_cast<void*>(&snHsmCreatingHost_OnComplete);
}

/**
 * snHsmCreatingHost::OnExit @ 0x823DDD58 | size: 0x14
 *
 * Called when exiting the host creation state.
 * Clears the parent machine's current state context pointers.
 */
void snHsmCreatingHost::OnExit() {
    // hsmState +0x14 = m_field_14, used as parent machine backpointer
    snCreateMachine* machine = reinterpret_cast<snCreateMachine*>(m_field_14);
    machine->m_pCurrentHsmState = nullptr;
    machine->m_pStateVtable = nullptr;
}

// ────────────────────────────────────────────────────────────────────────────
// snHsmCreatingGuest Implementation
// ────────────────────────────────────────────────────────────────────────────

/**
 * snHsmCreatingGuest::GetStateName @ 0x823DDDF8 | size: 0xC
 * 
 * Returns state name string.
 */
const char* snHsmCreatingGuest::GetStateName() const {
    // @ 0x82074180 — "CreatingGuest"
    extern const char g_str_snHsmCreatingGuest[];
    return g_str_snHsmCreatingGuest;
}

/**
 * snHsmCreatingGuest::OnUpdate @ 0x823DDE08 | size: 0x100
 * 
 * Updates guest creation state.
 * Joins existing session as guest.
 */
void snHsmCreatingGuest::OnUpdate() {
    snCreateMachine* machine = reinterpret_cast<snCreateMachine*>(
        static_cast<uintptr_t>(m_field_14));
    extern uint8_t g_guestSessionConfig[];  // @ 0x825E51D4

    hsmState* currentState = GetCurrentState();
    void* session = ::rlEvent_Init(currentState->GetChildState(), 0,
                                   g_sessionType, g_guestSessionConfig, 0);
    uint8_t* sessionBytes = static_cast<uint8_t*>(session);
    machine->m_sessionId = *reinterpret_cast<uint32_t*>(sessionBytes + 12);
    machine->m_sessionHandle = 0;

    currentState = machine->GetCurrentState();
    session = ::rlEvent_Init(currentState->GetChildState(), 0,
                             g_sessionType, g_guestSessionConfig, 0);
    sessionBytes = static_cast<uint8_t*>(session);

    void* networkClient = reinterpret_cast<void*>(
        static_cast<uintptr_t>(machine->GetField10()));
    void* xamContext = static_cast<uint8_t*>(networkClient) + 232;
    const uint32_t privateFlag = static_cast<uint32_t>(sessionBytes[120] >> 7U);
    const bool success = xamSession_CreateGuest(
        xamContext,
        *reinterpret_cast<uint32_t*>(sessionBytes + 12),
        *reinterpret_cast<uint32_t*>(sessionBytes + 16),
        sessionBytes + 20,
        *reinterpret_cast<uint32_t*>(sessionBytes + 116),
        privateFlag);
    if (!success) {
        hsmEventRecord failEvent;
        snHsmState_Init(&failEvent, nullptr);
        failEvent.vtable = &g_vtbl_EvtCreateFailed;
        snHsmState_QueueTransition(this, &failEvent);
    }

    extern void snHsmCreatingGuest_OnComplete(); // @ 0x82031B08
    machine->m_pCurrentHsmState = this;
    machine->m_pStateVtable = reinterpret_cast<void*>(&snHsmCreatingGuest_OnComplete);
}

/**
 * snHsmCreatingGuest::OnTick @ 0x823DDFF0 | size: 0xA4
 *
 * Tick handler for guest creation state.
 * Checks if the current session state type matches CreatingOffline (type at 0x825D1A74).
 * If so, transitions to the offline creation sub-state at parent+156.
 * Otherwise, sets the handled flag to false.
 */
void snHsmCreatingGuest::OnTick(void* event, bool* handled) {
    (void)event;
    *handled = true;

    // Get current state via virtual call (slot 10)
    hsmState* currentState = GetCurrentState();
    void* session = reinterpret_cast<void*>(currentState->GetChildState());

    // Get session state type via virtual call (slot 1)
    void** sessionVtbl = *(void***)session;
    uint32_t (*getType)(void*) = (uint32_t (*)(void*))sessionVtbl[1];
    uint32_t stateType = getType(session);

    // Compare with CreatingOffline state type @ 0x825D1A74
    if (stateType == g_stateType_CreatingOffline) {
        // Get parent session and transition to the offline state
        hsmState* nextState = GetStateByType();
        snCreateMachine* machine = reinterpret_cast<snCreateMachine*>(m_field_14);
        // RequestingConfig child state at parent+0x9C (156)
        void* offlineState = reinterpret_cast<void*>(&machine->m_requestingConfig);
        snSession_AssociateConnection(nextState, this, offlineState);
        snSession_ProcessPendingConnections(nextState, this, offlineState);
        return;
    }

    *handled = false;
}

// ────────────────────────────────────────────────────────────────────────────
// snHsmCreatingOffline Implementation
// ────────────────────────────────────────────────────────────────────────────

/**
 * snHsmCreatingOffline::GetStateName @ 0x823DE098 | size: 0xC
 * 
 * Returns state name string.
 */
const char* snHsmCreatingOffline::GetStateName() const {
    // @ 0x82074190 — "CreatingOffline"
    extern const char g_str_snHsmCreatingOffline[];
    return g_str_snHsmCreatingOffline;
}

/**
 * snHsmCreatingOffline::OnUpdate @ 0x823DE0A8 | size: 0xF4
 *
 * Creates an offline session by calling the connection reference initializer
 * twice — once for the parent machine and once for the parent's own parent.
 * Stores session ID and handle, then attempts XAM session registration.
 * On failure, raises an EvtCreateFailed event.
 * Finally, sets the parent machine's state context to point to this state.
 */
void snHsmCreatingOffline::OnUpdate() {
    // Get current state to access session
    hsmState* currentState = GetCurrentState();
    void* session = reinterpret_cast<void*>(currentState->GetChildState());

    // Initialize connection for offline session
    session = ::rlEvent_Init(session, 0, g_sessionType,
                             g_offlineSessionConfig, 0);

    // Store session ID from result (+0x0C = m_pChildState, repurposed as session ID)
    snCreateMachine* machine = reinterpret_cast<snCreateMachine*>(m_field_14);
    uint32_t sessionId = *(uint32_t*)((char*)session + 0x0C);  // m_sessionId
    machine->m_sessionId = sessionId;

    // Get session handle
    machine->m_sessionHandle = snSession_GetSessionHandle(session);

    // Get parent machine's parent and do second init
    snCreateMachine* parentMachine = reinterpret_cast<snCreateMachine*>(
        static_cast<uintptr_t>(machine->GetField14()));
    hsmState* parentCurrentState = parentMachine->GetCurrentState();
    void* parentSession = parentCurrentState->GetChildState();
    parentSession = ::rlEvent_Init(parentSession, 0, g_sessionType,
                                   g_offlineSessionConfig, 0);

    // Register with XAM session subsystem
    // Network client at parentMachine+0x10 (m_field_10)
    void* networkClient = reinterpret_cast<void*>(
        static_cast<uintptr_t>(parentMachine->GetField10()));
    void* xamContext = static_cast<uint8_t*>(networkClient) + 232;
    uint8_t* parentSessionBytes = static_cast<uint8_t*>(parentSession);
    bool success = xamSession_Register(
        xamContext,
        *reinterpret_cast<uint32_t*>(parentSessionBytes + 12),
        parentSessionBytes + 16,
        *reinterpret_cast<uint32_t*>(parentSessionBytes + 272));
    if (!success) {
        // Raise EvtCreateFailed event
        hsmEventRecord failEvent;
        snHsmState_Init(&failEvent, nullptr);
        // Set vtable to EvtCreateFailed @ 0x82072A28
        failEvent.vtable = &g_vtbl_EvtCreateFailed;
        snHsmState_QueueTransition(this, &failEvent);
    }

    // Set parent machine state context to point to this state
    machine->m_pCurrentHsmState = this;
    machine->m_pStateVtable = reinterpret_cast<void*>(&snHsmCreatingOffline_OnComplete);
}

// ────────────────────────────────────────────────────────────────────────────
// snHsmRequestingConfig Implementation
// ────────────────────────────────────────────────────────────────────────────

// Shared base-state cleanup helper (teardown for snHsm*Config/Session destructors).
// @ 0x823E5D10 | size: 0x68 — clears notify-handler list, then falls through to
// hsmState::Reset. Used by every snHsm* leaf destructor in this translation unit.
extern void snHsmState_BaseCleanup(hsmState* self);  // @ 0x823E5D10

// Request-config failure event vtable (rage::EvtRequestConfigFailed).
extern void* g_vtbl_EvtRequestConfigFailed;  // @ 0x82072A50 — vtable<rage::EvtRequestConfigFailed>

// Timeout-probe helper: logs the retry count and primes the next poll.
// Called with (formatBuf, formatString, retryCount) — debug logging stripped to a 4-byte nop.
extern void snHsm_LogTimeoutProbe(void* scratchBuf, const char* fmt, uint32_t retryCount);  // @ 0x8240E6D0

// Retry-probe format string: "...request to %d" family
extern const char g_str_RequestConfigProbe[];  // @ 0x820721B4

/**
 * snHsmRequestingConfig::~snHsmRequestingConfig @ 0x823E6018 | size: 0x50
 *
 * Destructor. Runs the shared leaf-state cleanup, then — if the
 * heap-owned flag (bit 0 of the delete argument) is set — frees the
 * object via the canonical rage_free path. MSVC's Xbox 360 ABI emits
 * the "delete" flag as a second hidden parameter, which the recomp
 * decodes via `r4 & 1`. In the source form we inherit that contract
 * from the unified delete destructor synthesized by the compiler, so
 * we only need to mirror the cleanup call itself — the heap free is
 * emitted by the language runtime when `delete` is used.
 */
snHsmRequestingConfig::~snHsmRequestingConfig() {
    snHsmState_BaseCleanup(this);
}

/**
 * snHsmRequestingConfig::GetStateName @ 0x823DE228 | size: 0xC
 *
 * Returns the state name string for debugging and logging.
 */
const char* snHsmRequestingConfig::GetStateName() const {
    // @ 0x820741A0 (corrected) — "RequestingConfig"
    extern const char g_str_snHsmRequestingConfig[];
    return g_str_snHsmRequestingConfig;
}

/**
 * snHsmRequestingConfig::OnTick @ 0x823DE450 | size: 0x18C
 *
 * Tick handler. Examines the current sibling state's sub-state type and,
 * if it matches one of the three terminal "Creating*" flavours, advances
 * the create-machine by associating the sibling's embedded connection
 * block with the session and draining its pending-connection queue.
 * Three dispatch targets exist, each at a fixed offset inside the parent
 * machine's member layout:
 *   - CreatingHost    → parent + 0xCC (m_applyingConfig    at offset 204)
 *   - CreatingGuest   → parent + 0xFC (m_destroyingSession at offset 252)
 *   - CreatingOffline → parent + 0x9C (m_requestingConfig  at offset 156)
 * `handled` is written true on any successful dispatch and false if the
 * sub-state type does not match any of the three.
 */
void snHsmRequestingConfig::OnTick(void* event, bool* handled) {
    (void)event;
    *handled = true;

    // vfn_10 on self → current state (sibling HSM descendant).
    hsmState* currentState = GetCurrentState();
    // state +12 → the active child/session object whose type we probe.
    void* session = reinterpret_cast<void*>(currentState->GetChildState());

    // session->GetStateType() via slot 1 (byte +4). Type tag is a plain uint32_t.
    void** sessionVtbl = *reinterpret_cast<void***>(session);
    using GetTypeFn = uint32_t (*)(void*);
    GetTypeFn getType = reinterpret_cast<GetTypeFn>(sessionVtbl[1]);
    const uint32_t stateType = getType(session);

    // Parent create-machine backpointer lives at hsmState +20 (m_field_14 in this layout).
    snCreateMachine* machine = reinterpret_cast<snCreateMachine*>(m_field_14);

    auto dispatch = [&](void* targetConnection) {
        hsmState* resolvedState = GetStateByType();  // vfn_11, slot 11
        snSession_AssociateConnection(resolvedState, this, targetConnection);
        snSession_ProcessPendingConnections(resolvedState, this, targetConnection);
    };

    if (stateType == g_stateType_CreatingHost) {
        // Host branch targets the embedded ApplyingConfig state at +0xCC (204).
        dispatch(&machine->m_applyingConfig);
        return;
    }

    if (stateType == g_stateType_CreatingGuest) {
        // Guest branch targets the embedded DestroyingSession state at +0xFC (252).
        dispatch(&machine->m_destroyingSession);
        return;
    }

    if (stateType == 0) {
        // Offline branch (zero-type / null-literal compare in recomp) targets
        // the RequestingConfig slot itself at +0x9C (156) — see vfn_12 recomp.
        dispatch(&machine->m_requestingConfig);
        return;
    }

    *handled = false;
}

/**
 * snHsmRequestingConfig::OnUpdate @ 0x823DE238 | size: 0x1CC
 *
 * Per-frame poll of the session configuration fetcher. The state owns a
 * small embedded snNotifyHandler-adjacent record at (this + 0x18) which
 * it points at the session's configuration probe (client +164, field
 * +636) twice per tick: once to ask, once to read the answer. A ready
 * probe has m_result (offset +84) ≥ 0. If the probe is still pending we
 * increment the retry counter (m_retryCount at +296): 10 consecutive
 * misses (or an already-ready probe with 20+ retries) raises an
 * EvtRequestConfigFailed event via the parent session's event allocator;
 * otherwise the call schedules another wait window of 500 ticks.
 *
 * Offsets referenced here are against the snCreateMachine embedded
 * m_requestingConfig block — `var_r30` in the recomp is `&machine` — so
 * +48 maps to machine->m_requestingConfig (our sibling anchor) and +296
 * maps to machine->m_retryCount.
 */
void snHsmRequestingConfig::OnUpdate() {
    // (this + 0x18) = the notify-probe context record. Slots +0x1C and +0x20
    // hold the owning hsmState pointer and a vtable-thunk for async dispatch
    // (resolved below to a .rdata function pointer in rage::sn namespace).
    extern void* g_snConfigProbeVtable;  // @ 0x823EB0D8 — thunk_fn_823F23E8 trampoline
    void* probeCtx = reinterpret_cast<uint8_t*>(this) + 24;
    (void)probeCtx;  // address taken for the notify call below
    *reinterpret_cast<hsmState**>(reinterpret_cast<uint8_t*>(this) + 28) = this;
    *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(this) + 32)    = &g_snConfigProbeVtable;

    snCreateMachine* machine = reinterpret_cast<snCreateMachine*>(m_field_14);
    SinglesNetworkClient* client = machine->m_pNetworkClient;

    // First probe: dispatch an async "is config ready?" request.
    // Client +164 is the session-manager sub-object; the probe lives at +636.
    void* sessionManager = *reinterpret_cast<void**>(
        reinterpret_cast<uint8_t*>(client) + 164);
    snSession_QueryConfigStatus(
        reinterpret_cast<uint8_t*>(sessionManager),
        reinterpret_cast<uint8_t*>(this) + 24);

    // Second probe: fetch the result. Returns a pointer to the probe record
    // or null if no outstanding probe is registered.
    sessionManager = *reinterpret_cast<void**>(
        reinterpret_cast<uint8_t*>(client) + 164);
    void* probeResult = snSession_RetrieveConfig(
        reinterpret_cast<uint8_t*>(sessionManager) + 636,
        reinterpret_cast<uint8_t*>(machine) + 48);

    // A probe is "ready" when it exists AND m_result (+0x54 = 84) is non-negative.
    auto probeReady = [](void* probe) -> bool {
        if (probe == nullptr) return false;
        int32_t result = *reinterpret_cast<int32_t*>(
            reinterpret_cast<uint8_t*>(probe) + 84);
        return result >= 0;
    };

    const bool firstReady = probeReady(probeResult);
    const uint32_t retries = machine->m_retryCount;
    bool timedOut = firstReady && retries >= 20;

    if (!timedOut) {
        // Second evaluation pass — mirrors the recomp's duplicated check.
        sessionManager = *reinterpret_cast<void**>(
            reinterpret_cast<uint8_t*>(client) + 164);
        void* probeResult2 = snSession_RetrieveConfig(
            reinterpret_cast<uint8_t*>(sessionManager) + 636,
            reinterpret_cast<uint8_t*>(machine) + 48);

        const bool secondReady = probeReady(probeResult2);
        if (!secondReady && machine->m_retryCount >= 10) {
            timedOut = true;
        }
    }

    if (!timedOut) {
        // Probe still pending — run the join-request pump, log the retry,
        // bump the counter, and rearm the 500-tick timeout.
        const bool joinPending = snSession_ProcessJoinRequest(machine);
        if (joinPending) {
            // Debug-log "Requester: Sending request to %d" (stripped to 4-byte nop).
            uint8_t scratch[32];
            snHsm_LogTimeoutProbe(
                scratch,
                g_str_RequestConfigProbe,
                machine->m_retryCount);
            machine->m_retryCount += 1;
            snHsmContext_SetMaxTransitions(this, reinterpret_cast<void*>(500));
        }
        return;
    }

    // Timed out: raise rage::EvtRequestConfigFailed on the parent session.
    hsmEventRecord failEvent;
    snHsmState_Init(&failEvent, nullptr);
    failEvent.vtable = &g_vtbl_EvtRequestConfigFailed;

    hsmState* session = GetStateByType();  // vfn_11 — parent session slot.
    void* sessionAllocator = *reinterpret_cast<void**>(
        reinterpret_cast<uint8_t*>(session) + 56);

    // vfn_1(allocator, 12, 0) → allocate 12 bytes for the event payload.
    void** allocVtbl = *reinterpret_cast<void***>(sessionAllocator);
    using AllocFn = void* (*)(void*, uint32_t, uint32_t);
    AllocFn allocate = reinterpret_cast<AllocFn>(allocVtbl[1]);
    void* payload = allocate(sessionAllocator, 12, 0);
    if (payload == nullptr) return;

    // Payload layout:
    //   +0x00: event vtable (rage::EvtRequestConfigFailed @ 0x82072A50)
    //   +0x04: 64-bit session handle (copied from stack frame +84/+88)
    *reinterpret_cast<void**>(payload) = &g_vtbl_EvtRequestConfigFailed;
    *reinterpret_cast<uint64_t*>(reinterpret_cast<uint8_t*>(payload) + 4) =
        machine->m_sessionHandle;

    // Splice into the session's pending-event list.
    snSession_AddNode(reinterpret_cast<uint8_t*>(sessionAllocator) + 8, payload);
}

/**
 * snHsmRequestingConfig::OnExit @ 0x823DE408 | size: 0x48
 *
 * Exit hook. Unregisters this state's notify-probe context from the
 * network client's config-probe notifier list, then clears the
 * probe-owner backpointer so the destructor is a no-op if the state is
 * re-entered.
 *
 * Offsets: client +164 → session manager, +672 inside that →
 * config-probe notifier head. The probe context we pass is (this + 24)
 * — the same record written in OnUpdate. The final write clears slot
 * (this + 24 + 20) == (this + 44), which is the probe's owner field.
 */
void snHsmRequestingConfig::OnExit() {
    snCreateMachine* machine = reinterpret_cast<snCreateMachine*>(m_field_14);
    SinglesNetworkClient* client = machine->m_pNetworkClient;

    void* sessionManager = *reinterpret_cast<void**>(
        reinterpret_cast<uint8_t*>(client) + 164);
    void* notifierHead = reinterpret_cast<uint8_t*>(sessionManager) + 672;
    void* probeCtx = reinterpret_cast<uint8_t*>(this) + 24;

    snNotifyHandler_Unregister(notifierHead, probeCtx);

    // Clear probe owner (this + 44) so the destructor skips its cleanup branch.
    *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(this) + 44) = 0;
}



// ────────────────────────────────────────────────────────────────────────────
// snHsmApplyingConfig Implementation
// ────────────────────────────────────────────────────────────────────────────

/**
 * snHsmApplyingConfig::GetStateName @ 0x823DE5E0 | size: 0xC
 * 
 * Returns state name string.
 */
const char* snHsmApplyingConfig::GetStateName() const {
    // @ 0x820741E4 — "ApplyingConfig"
    extern const char g_str_snHsmApplyingConfig[];
    return g_str_snHsmApplyingConfig;
}

/**
 * snHsmApplyingConfig::OnUpdate @ 0x823DE5F0 | size: 0xD4
 *
 * Applies session configuration by initializing the connection reference
 * with session config data, storing the session handle, updating session
 * flags, and calling the XAM session modification wrapper.
 * On failure, raises an EvtApplyConfigFailed event.
 * Sets the parent machine's state context to ApplyingConfig thunk.
 */
void snHsmApplyingConfig::OnUpdate() {
    snCreateMachine* machine = reinterpret_cast<snCreateMachine*>(m_field_14);

    // Get current state and session from parent machine
    hsmState* currentState = machine->GetCurrentState();
    void* session = reinterpret_cast<void*>(currentState->GetChildState());

    // Initialize connection with session config data
    session = ::rlEvent_Init(session, 0, g_sessionType,
                             g_applyConfigData, 0);

    // Store session handle from result (+0x18)
    uint64_t sessionHandle = *(uint64_t*)((char*)session + 0x18);  // m_sessionHandle
    snCreateMachine* parentMachine = reinterpret_cast<snCreateMachine*>(
        static_cast<uintptr_t>(machine->GetField14()));
    parentMachine->m_sessionHandle = sessionHandle;

    // Update session flags with public/private bit from config (+0x138 = 312)
    uint8_t configFlag = *(uint8_t*)((char*)session + 0x138);  // m_publicPrivateFlag
    uint8_t currentFlags = parentMachine->m_flags;
    // Insert configFlag bit 0 into flags bit 7 (rlwimi r6,r7,7,0,24)
    parentMachine->m_flags = static_cast<uint8_t>(
        (currentFlags & 0x7FU) | ((configFlag & 1U) << 7U));

    // Call XAM session modification
    // Network client at parentMachine+0x10 (m_field_10)
    void* networkClient = reinterpret_cast<void*>(
        static_cast<uintptr_t>(parentMachine->GetField10()));
    // xam_DAB8 receives the embedded XAM context and config block at session+32.
    void* xamContext = static_cast<uint8_t*>(networkClient) + 232;
    bool success = xamSession_ApplyConfig(
        xamContext, static_cast<uint8_t*>(session) + 32);
    if (!success) {
        // Raise EvtApplyConfigFailed event
        hsmEventRecord failEvent;
        snHsmState_Init(&failEvent, nullptr);
        failEvent.vtable = &g_vtbl_EvtApplyConfigFailed;
        snSession_ForwardApplyFailed(this, &failEvent);
    }

    // Set parent machine state context
    machine->m_pCurrentHsmState = this;
    machine->m_pStateVtable = reinterpret_cast<void*>(&snHsmApplyingConfig_OnComplete);
}

/**
 * snHsmApplyingConfig::OnTick @ 0x823DE7E8 | size: 0x11C
 *
 * Tick handler for the ApplyingConfig state.
 * Checks the session state type:
 *   - If StartingSession type (0x825D1AA4): transitions to StartingSession sub-state at parent+228.
 *   - If DestroyingSession type (0x825D1A8C): transitions to DestroyingSession sub-state at parent+252.
 *   - Otherwise: sets handled flag to false.
 */
void snHsmApplyingConfig::OnTick(void* event, bool* handled) {
    (void)event;
    *handled = true;

    // Get current state and session type
    hsmState* currentState = GetCurrentState();
    void* session = reinterpret_cast<void*>(currentState->GetChildState());
    uint32_t stateType = GetSessionStateType(session);

    snCreateMachine* machine = reinterpret_cast<snCreateMachine*>(m_field_14);

    // Check for StartingSession state type @ 0x825D1AA4
    if (stateType == g_stateType_StartingSession) {
        hsmState* nextState = GetStateByType();
        // StartingSession child state at parent+0xE4 (228)
        snSession_AssociateConnection(nextState, this, &machine->m_startingSession);
        snSession_ProcessPendingConnections(nextState, this, &machine->m_startingSession);
        return;
    }

    // Check for DestroyingSession state type @ 0x825D1A8C
    // Re-query state type (same pattern as scaffold - second VCALL)
    currentState = GetCurrentState();
    session = currentState->GetChildState();
    stateType = GetSessionStateType(session);

    if (stateType == g_stateType_DestroyingSession) {
        hsmState* nextState = GetStateByType();
        // DestroyingSession child state at parent+0xFC (252)
        snSession_AssociateConnection(nextState, this, &machine->m_destroyingSession);
        snSession_ProcessPendingConnections(nextState, this, &machine->m_destroyingSession);
        return;
    }

    *handled = false;
}

// ────────────────────────────────────────────────────────────────────────────
// snHsmStartingSession Implementation
// ────────────────────────────────────────────────────────────────────────────

/**
 * snHsmStartingSession::GetStateName @ 0x823DE908 | size: 0xC
 * 
 * Returns state name string.
 */
const char* snHsmStartingSession::GetStateName() const {
    // @ 0x820741F4 — "StartingSession"
    extern const char g_str_snHsmStartingSession[];
    return g_str_snHsmStartingSession;
}

/**
 * snHsmStartingSession::OnUpdate @ 0x823DE918 | size: 0x78
 *
 * Finalizes session startup by calling the XAM session start function.
 * On failure, raises an EvtStartSessionFailed event.
 * Sets the parent machine's state context to the StartingSession thunk.
 */
void snHsmStartingSession::OnUpdate() {
    snCreateMachine* machine = reinterpret_cast<snCreateMachine*>(m_field_14);

    // Get network client's XAM context at offset +232
    // Network client at machine+0x10 (m_field_10)
    void* networkClient = reinterpret_cast<void*>(
        static_cast<uintptr_t>(machine->GetField10()));
    void* xamContext = static_cast<uint8_t*>(networkClient) + 232;

    // Call XAM session start
    bool success = xamSession_Start(xamContext);
    if (!success) {
        // Raise EvtStartSessionFailed event
        hsmEventRecord failEvent;
        snHsmState_Init(&failEvent, nullptr);
        failEvent.vtable = &g_vtbl_EvtStartSessionFailed;
        snSession_ForwardStartFailed(this, &failEvent);
    }

    // Set parent machine state context
    machine->m_pCurrentHsmState = this;
    machine->m_pStateVtable = reinterpret_cast<void*>(&snHsmStartingSession_OnComplete);
}

/**
 * snHsmStartingSession::OnTick @ 0x823DEA18 | size: 0xA4
 *
 * Tick handler for StartingSession state.
 * Checks if the session state type matches DestroyingSession (type at 0x825D1AB0).
 * If so, transitions to the DestroyingSession sub-state at parent+252.
 * Otherwise, sets handled to false.
 */
void snHsmStartingSession::OnTick(void* event, bool* handled) {
    (void)event;
    *handled = true;

    // Get current state and session type
    hsmState* currentState = GetCurrentState();
    void* session = reinterpret_cast<void*>(currentState->GetChildState());
    uint32_t stateType = GetSessionStateType(session);

    // Compare with DestroyingSession state type @ 0x825D1AB0
    if (stateType == g_stateType_DestroyingSession) {
        hsmState* nextState = GetStateByType();
        snCreateMachine* machine = reinterpret_cast<snCreateMachine*>(m_field_14);
        // DestroyingSession child state at parent+0xFC (252)
        snSession_AssociateConnection(nextState, this, &machine->m_destroyingSession);
        snSession_ProcessPendingConnections(nextState, this, &machine->m_destroyingSession);
        return;
    }

    *handled = false;
}

// ────────────────────────────────────────────────────────────────────────────
// snHsmDestroyingSession Implementation
// ────────────────────────────────────────────────────────────────────────────

/**
 * snHsmDestroyingSession::GetStateName @ 0x823DEAC0 | size: 0xC
 * 
 * Returns state name string.
 */
const char* snHsmDestroyingSession::GetStateName() const {
    // @ 0x82074204 — "DestroyingSession"
    extern const char g_str_snHsmDestroyingSession[];
    return g_str_snHsmDestroyingSession;
}

/**
 * snHsmDestroyingSession::OnUpdate @ 0x823DEAD0 | size: 0x78
 *
 * Initiates session destruction by calling the XAM session delete function.
 * On failure, raises an EvtCreateFailed event (reuses the create-failed
 * event type to signal teardown failure).
 * Sets the parent machine's state context to the DestroyingSession thunk.
 */
void snHsmDestroyingSession::OnUpdate() {
    snCreateMachine* machine = reinterpret_cast<snCreateMachine*>(m_field_14);

    // Get network client's XAM context at offset +232
    // Network client at machine+0x10 (m_field_10)
    void* networkClient = reinterpret_cast<void*>(
        static_cast<uintptr_t>(machine->GetField10()));
    void* xamContext = static_cast<uint8_t*>(networkClient) + 232;

    // Call XAM session delete
    bool success = xamSession_Delete(xamContext);
    if (!success) {
        // Raise EvtCreateFailed event (reused for teardown failure)
        hsmEventRecord failEvent;
        snHsmState_Init(&failEvent, nullptr);
        failEvent.vtable = &g_vtbl_EvtCreateFailed;  // EvtCreateFailed
        snHsmState_QueueTransition(this, &failEvent);
    }

    // Set parent machine state context
    machine->m_pCurrentHsmState = this;
    machine->m_pStateVtable = reinterpret_cast<void*>(&snHsmDestroyingSession_OnComplete);
}

} // namespace rage
