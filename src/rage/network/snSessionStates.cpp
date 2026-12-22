/**
 * snSessionStates.cpp — states of a network session's state machine
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * rage::snSession::snRoot and the states below it: joining, leaving, creating,
 * destroying, migrating, changing presence and active. A handler reacts to an
 * event by starting a transition (snSession_AssociateConnections leaves the old
 * states, snSession_ProcessPendingConnections enters the new ones; the names
 * predate that understanding) or by queueing another event.
 */

#include "snSessionStates_internal.hpp"

#include <initializer_list>

namespace rage {

// --------------------------------------------------------------------------
// snSession_snRoot_snChangingPresence State Machine
// --------------------------------------------------------------------------

/**
 * snSession_snRoot_snChangingPresence::vfn_13 @ 0x823E3040 | size: 0x50
 *
 * Initial entry: goes on to the Changing state (root+0x167C is this state,
 * and Changing is 24 bytes into it).
 */
void snSession_snRoot_snChangingPresence_vfn_13(hsmStateBase* thisPtr) { // @ 0x823E3040
    hsmContext* (*vfn_11)(hsmStateBase*) = (hsmContext* (*)(hsmStateBase*))thisPtr->m_pVtable[11];
    hsmContext* context = vfn_11(thisPtr);

    void* targetState = (char*)thisPtr->m_pSelf + 5780;  // +0x1694 Changing

    snSession_AssociateConnections(context, thisPtr, targetState);
    snSession_ProcessPendingConnections(context, thisPtr, targetState);
}

// --------------------------------------------------------------------------
// snSession HSM State Names (15 GetStateName functions, 12B each)
// All return a const char* from .rdata pointing to the state's display name.
// --------------------------------------------------------------------------

// State name string addresses (verified from binary)
static const char* const s_snRoot              = "snRoot";              // @ 0x820726D4
static const char* const s_snJoining           = "Joining";             // @ 0x820726DC
static const char* const s_snLeaving           = "Leaving";             // @ 0x820726E4
static const char* const s_snDormant           = "Dormant";             // @ 0x820726EC
static const char* const s_snCreating          = "Creating";            // @ 0x820726F4
static const char* const s_snDestroying        = "Destroying";          // @ 0x82072700
static const char* const s_snChangingPresence  = "ChangingPresence";    // @ 0x8207270C
static const char* const s_snChanging          = "Changing";            // @ 0x82072720
static const char* const s_snWaitingForReplies = "WaitingForReplies";   // @ 0x8207272C
static const char* const s_snActive            = "Active";              // @ 0x82072740
static const char* const s_snArbGuestReg       = "ArbGuestRegistering"; // @ 0x82072748
static const char* const s_snInProgress        = "InProgress";          // @ 0x8207275C
static const char* const s_snStarting          = "Starting";            // @ 0x82072768
static const char* const s_snArbHostReg        = "ArbHostRegistering";  // @ 0x82072774
static const char* const s_snEnding            = "Ending";              // @ 0x82072788

namespace snSession_States {

const char* snRoot_GetName()              { return s_snRoot; }              // @ 0x823E2580 vfn_2
const char* snJoining_GetName()           { return s_snJoining; }           // @ 0x823E2650 vfn_2
const char* snLeaving_GetName()           { return s_snLeaving; }           // @ 0x823E2800 vfn_2
const char* snDormant_GetName()           { return s_snDormant; }           // @ 0x823E2960 vfn_2
const char* snCreating_GetName()          { return s_snCreating; }          // @ 0x823E2B18 vfn_2
const char* snDestroying_GetName()        { return s_snDestroying; }        // @ 0x823E2D38 vfn_2
const char* snChangingPresence_GetName()  { return s_snChangingPresence; }  // @ 0x823E3030 vfn_2
const char* snChanging_GetName()          { return s_snChanging; }          // @ 0x823E3258 vfn_2
const char* snWaitingForReplies_GetName() { return s_snWaitingForReplies; } // @ 0x823E3520 vfn_2
const char* snActive_GetName()            { return s_snActive; }            // @ 0x823E3850 vfn_2
const char* snArbGuestReg_GetName()       { return s_snArbGuestReg; }       // @ 0x823E3DE0 vfn_2
const char* snInProgress_GetName()        { return s_snInProgress; }        // @ 0x823E3FB0 vfn_2
const char* snStarting_GetName()          { return s_snStarting; }          // @ 0x823E4068 vfn_2
const char* snArbHostReg_GetName()        { return s_snArbHostReg; }        // @ 0x823E4100 vfn_2
const char* snEnding_GetName()            { return s_snEnding; }            // @ 0x823E45A0 vfn_2

// --------------------------------------------------------------------------
// snSession HSM OnEnter / OnExit Handlers
// --------------------------------------------------------------------------

/**
 * snJoining::OnEnter @ 0x823E2660 | size: 0x14 | vfn_14
 * Increments the join reference count at session+0x25C8.
 */
void snJoining_OnEnter(hsmStateBase* thisPtr) { // @ 0x823E2660
    snSessionData* session = (snSessionData*)thisPtr->m_pSession;
    session->m_nJoinRefCount++;
}

/**
 * snJoining::OnExit @ 0x823E2678 | size: 0x14 | vfn_15
 * Decrements the join reference count at session+0x25C8.
 */
void snJoining_OnExit_DecrementRef(hsmStateBase* thisPtr) { // @ 0x823E2678
    snSessionData* session = (snSessionData*)thisPtr->m_pSession;
    session->m_nJoinRefCount--;
}

/** Clears a notifier's callback and calls its vtable slot 4 if it was set. */
static void CancelNotifier(snNotifier* notifier) {
    if (notifier->m_pCallback != nullptr) {
        notifier->m_pCallback = nullptr;
        reinterpret_cast<void (*)(snNotifier*)>(notifier->m_pVtable[4])(notifier);
    }
}

/**
 * snJoining::OnExit @ 0x823E2930 | size: 0x2C | vfn_6
 *
 * Exit handler for the Joining state. Cancels the notifier at this+24.
 */
void snJoining_OnExit(hsmStateBase* thisPtr) { // @ 0x823E2930
    snNotifier* notifier = (snNotifier*)((char*)thisPtr + 24);
    CancelNotifier(notifier);
}

/**
 * snDormant::OnEnter @ 0x823E2970 | size: 0x10 | vfn_14
 * Clears the field at session+0xEC8 to 0 on entering dormant state.
 */
void snDormant_OnEnter(hsmStateBase* thisPtr) { // @ 0x823E2970
    snSessionData* session = (snSessionData*)thisPtr->m_pSession;
    session->m_field_0xEC8 = 0;
}

/**
 * snIdle::OnExit @ 0x823EE740 | size: 0x8 | vfn_5
 *
 * Exit handler for the Active::Idle state.
 * Detaches the child state at this+24 via hsmState_AttachChild (AttachChildState).
 */
void snIdle_OnExit(hsmStateBase* thisPtr) { // @ 0x823EE740
    hsmState_AttachChild(thisPtr, (hsmStateBase*)((char*)thisPtr + 24));
}

/**
 * snStarting::OnExit @ 0x823E44E0 | size: 0x3C | vfn_5
 *
 * Exit handler for the Active::Starting state.
 * Detaches two child states at this+24 and this+1412 via hsmState_AttachChild.
 */
void snStarting_OnExit(hsmStateBase* thisPtr) { // @ 0x823E44E0
    hsmState_AttachChild(thisPtr, (hsmStateBase*)((char*)thisPtr + 24));
    hsmState_AttachChild(thisPtr, (hsmStateBase*)((char*)thisPtr + 1412));
}

// --------------------------------------------------------------------------
// snSession Utility Functions
// --------------------------------------------------------------------------

/**
 * snSession::HasPendingJoins @ 0x823E71F0 | size: 0x1C
 * Returns true if the join reference count (session+0x25C8) is > 0.
 */
bool snSession_HasPendingJoins(snSessionData* session) { // @ 0x823E71F0
    return session->m_nJoinRefCount > 0;
}

/**
 * snSession::FindListTail @ 0x823EA980 | size: 0x34
 * Walks a linked list (next pointer at +20) to find the last node.
 * Returns nullptr if the initial node pointer (at +0) is null.
 */
snListNode* snSession_FindListTail(snListNode** listHead) { // @ 0x823EA980
    snListNode* node = *listHead;
    if (!node) return nullptr;

    // Walk via next pointer at +20 (different list node layout with 20-byte stride)
    while (*(snListNode**)((char*)node + 20) != nullptr) {
        node = *(snListNode**)((char*)node + 20);
    }
    return node;
}

// --------------------------------------------------------------------------
// snSession HSM State Destructors -- Batch 2
// --------------------------------------------------------------------------

/**
 * snJoining::~snJoining @ 0x823E5498 | size: 0x5C | vfn_0
 *
 * Destructor for the Joining state. Tears down the embedded rlNotifier
 * at this+24 via snJoinMachine_DestroyNotifier, then calls hsmState base destructor.
 */
void snJoining_Destructor(hsmStateBase* thisPtr, uint32_t flags) { // @ 0x823E5498
    snJoinMachine_DestroyNotifier((snNotifier*)((char*)thisPtr + 24));
    hsmState_DestroySession(thisPtr);
    if (flags & 1) {
        rage_free(thisPtr);
    }
}

/**
 * snLeaving::~snLeaving @ 0x823E5788 | size: 0x5C | vfn_0
 *
 * Destructor for the Leaving state. Tears down the embedded leave machine
 * state at this+24 via snLeaveMachine_DestroyBody, then calls hsmState base destructor.
 */
void snLeaving_Destructor(hsmStateBase* thisPtr, uint32_t flags) { // @ 0x823E5788
    snLeaveMachine_DestroyBody((hsmStateBase*)((char*)thisPtr + 24));
    hsmState_DestroySession(thisPtr);
    if (flags & 1) {
        rage_free(thisPtr);
    }
}

// --------------------------------------------------------------------------
// snSession HSM OnEnter Handlers -- Batch 2
// --------------------------------------------------------------------------

// Not decompiled yet
extern bool snLeaveMachine_TryLeave(hsmStateBase* thisPtr);  // @ 0x823E8558
extern bool xamSession_StartSession(void* xamSession);       // @ 0x8236E6C0
extern bool xamSession_EndSession(void* xamSession);         // @ 0x8236E920

/**
 * snSession_3268 @ 0x823E3268 | size: 0x128
 *
 * Result of changing the presence of the session (22 succeeded, 23 failed),
 * for the Changing state. A host whose guests have to follow queues
 * EvtHostChangePresenceSucceeded, which leads to WaitingForReplies.
 */
void snSession_3268(hsmStateBase* state, void* /*unused*/, int32_t resultCode) {
    hsmEventData event;
    if (resultCode == 22) {
        const snSessionData* session = state->m_pSession;
        hsmEvent_Init(&event);
        if ((session->m_sessionFlags & 0x80) != 0 && session->m_nRepliesExpected > 0) {
            snSession_EnqueueTypedEvent(state, &event, VTBL_EVT_HOST_CHANGE_PRESENCE_SUCCEEDED);
        } else {
            event.m_pVtable = GuestVtable(VTBL_EVT_CHANGE_PRESENCE_SUCCEEDED);
            snSession_EnqueueEvtChangePresenceSucceeded(state, &event);
        }
    } else if (resultCode == 23) {
        hsmEvent_Init(&event);
        event.m_pVtable = GuestVtable(VTBL_EVT_CHANGE_PRESENCE_FAILED);
        snSession_TransitionChanging(state, &event);
    }
}

/**
 * Notification callback of the WaitingForReplies state (0x823EB118, a branch to
 * 0x823E88F8). Not decompiled yet: counts the replies and queues
 * EvtChangePresenceSucceeded or EvtChangePresenceFailed.
 */
constexpr uint32_t CALLBACK_WAITING_FOR_REPLIES = 0x823EB118;

/**
 * snSession_2D48 @ 0x823E2D48 | size: 0xE8 — result of destroying the session
 * (14 succeeded, 15 failed). Registered through the branch at 0x823EB108.
 */
static void snSession_2D48(hsmStateBase* state, void* /*unused*/, int32_t resultCode) {
    hsmEventData event;
    if (resultCode == 14) {
        hsmEvent_Init(&event);
        snSession_EnqueueTypedEvent(state, &event, VTBL_EVT_DESTROY_SUCCEEDED);
    } else if (resultCode == 15) {
        hsmEvent_Init(&event);
        event.m_pVtable = GuestVtable(VTBL_EVT_DESTROY_FAILED);
        snSession_TransitionDestroying(state, &event);
    }
}

/**
 * snSession_4110 @ 0x823E4110 | size: 0xE8 — result of starting the session
 * (10 succeeded, 11 failed). Registered through the branch at 0x823EB120.
 */
static void snSession_4110(hsmStateBase* state, void* /*unused*/, int32_t resultCode) {
    hsmEventData event;
    if (resultCode == 10) {
        hsmEvent_Init(&event);
        snSession_EnqueueTypedEvent(state, &event, VTBL_EVT_START_SUCCEEDED);
    } else if (resultCode == 11) {
        hsmEvent_Init(&event);
        event.m_pVtable = GuestVtable(VTBL_EVT_START_FAILED);
        snSession_TransitionStarting(state, &event);
    }
}

/**
 * snSession_45B0 @ 0x823E45B0 | size: 0xE8 — result of ending the session
 * (12 succeeded, 13 failed). Registered through the branch at 0x823EB128.
 */
static void snSession_45B0(hsmStateBase* state, void* /*unused*/, int32_t resultCode) {
    hsmEventData event;
    if (resultCode == 12) {
        hsmEvent_Init(&event);
        snSession_EnqueueTypedEvent(state, &event, VTBL_EVT_END_SUCCEEDED);
    } else if (resultCode == 13) {
        hsmEvent_Init(&event);
        event.m_pVtable = GuestVtable(VTBL_EVT_END_FAILED);
        snSession_TransitionEnding(state, &event);
    }
}

/**
 * snRoot::OnEnter @ 0x823E49E0 | size: 0x84 | vfn_5
 *
 * Entry handler for the root session state. Attaches eight child sub-states
 * at fixed offsets within the root state structure via hsmState_AttachChild.
 *   - this+24    (Dormant)
 *   - this+48    (Creating)
 *   - this+376   (Destroying)
 *   - this+424   (Active)
 *   - this+3392  (Joining)
 *   - this+4048  (Leaving)
 *   - this+4292  (Migrating)
 *   - this+5756  (ChangingPresence)
 */
void snRoot_OnEnter(hsmStateBase* thisPtr) { // @ 0x823E49E0
    char* base = (char*)thisPtr;
    hsmState_AttachChild(thisPtr, (hsmStateBase*)(base + 24));    // Dormant
    hsmState_AttachChild(thisPtr, (hsmStateBase*)(base + 48));    // Creating
    hsmState_AttachChild(thisPtr, (hsmStateBase*)(base + 376));   // Destroying
    hsmState_AttachChild(thisPtr, (hsmStateBase*)(base + 424));   // Active
    hsmState_AttachChild(thisPtr, (hsmStateBase*)(base + 3392));  // Joining
    hsmState_AttachChild(thisPtr, (hsmStateBase*)(base + 4048));  // Leaving
    hsmState_AttachChild(thisPtr, (hsmStateBase*)(base + 4292));  // Migrating
    hsmState_AttachChild(thisPtr, (hsmStateBase*)(base + 5756));  // ChangingPresence
}

/**
 * snJoining::OnEnter @ 0x823E3F50 | size: 0x5C | vfn_5
 *
 * Entry handler for the Joining state. Initializes the embedded child
 * state at this+24 by copying the session pointer from this+16 into
 * the child's fields, then calls the child's OnEnter (vfn_5) and sets
 * the child's parent pointer to this.
 */
void snJoining_OnEnterState(hsmStateBase* thisPtr) { // @ 0x823E3F50
    hsmStateBase* child = (hsmStateBase*)((char*)thisPtr + 24);

    // Initialize child state fields
    child->m_pSelf       = child;               // self-reference
    child->m_pSessionCtx = thisPtr->m_pSession;  // session pointer
    child->m_pSession    = thisPtr->m_pSession;  // session pointer (parent context)

    // Call child's OnEnter via vtable slot 5
    void (*childOnEnter)(hsmStateBase*) = (void (*)(hsmStateBase*))child->m_pVtable[5];
    childOnEnter(child);

    // Set child's parent to this state
    child->m_pParent = thisPtr;
}

/**
 * snDestroying::OnEnter @ 0x823E2E30 | size: 0x8C | vfn_14
 *
 * Entry handler for the Destroying state. Increments join reference count,
 * sets up notification callback for destroy completion, registers with
 * the session's linked list, then initiates leave machine. If leave
 * fails immediately, creates an event to transition to Destroying.
 */
void snDestroying_OnEnter(hsmStateBase* thisPtr) { // @ 0x823E2E30
    snNotifier* notifier = (snNotifier*)((char*)thisPtr + 24);
    snSessionData* session = (snSessionData*)thisPtr->m_pSession;

    // Increment join reference count
    session->m_nJoinRefCount++;

    // Set up notification callback
    notifier->m_pCallback = reinterpret_cast<void*>(&snSession_2D48);
    notifier->m_pOwner = thisPtr;

    // Register the notifier with the XAM session object
    snLinkedList_InsertNode(session->m_xamSession, notifier);

    // Attempt to leave the session
    bool leaveResult = snLeaveMachine_TryLeave(thisPtr);
    if (!leaveResult) {
        // Leave failed immediately -- create event and transition
        hsmEventData evtState;
        hsmEvent_Init(&evtState);
        evtState.m_pVtable = GuestVtable(VTBL_EVT_DESTROY_FAILED);
        snSession_TransitionDestroying(thisPtr, &evtState);
    }
}

/**
 * snWaitingForReplies::OnEnter @ 0x823E3530 | size: 0x58 | vfn_14
 *
 * Entry handler for the WaitingForReplies sub-state. Clears the reply
 * counter at this+48, sets the max transition count to 10000, sets up
 * the notification callback, and registers with the network client's
 * notification list.
 */
void snWaitingForReplies_OnEnter(hsmStateBase* thisPtr) { // @ 0x823E3530
    snNotifier* notifier = (snNotifier*)((char*)thisPtr + 24);

    // Clear reply counter at this+48
    *(uint32_t*)((char*)thisPtr + 48) = 0;

    // Set max transition count
    snHsmContext_SetMaxTransitions(thisPtr, 10000);

    // Set up notification callback
    notifier->m_pOwner = thisPtr;
    notifier->m_pCallback = reinterpret_cast<void*>(static_cast<uintptr_t>(CALLBACK_WAITING_FOR_REPLIES));

    // Register with network client's notification list
    snSessionData* session = thisPtr->m_pSession;
    SinglesNetworkClient_RegisterNotify(session->m_pNetworkClient, notifier);
}

/**
 * snStartingSession::OnEnter @ 0x823E41F8 | size: 0x80 | vfn_14
 *
 * Entry handler for the StartingSession sub-state within Active::Starting.
 * Sets up notification callback, registers with session's linked list,
 * then calls xamSession_StartSession. If start returns immediately,
 * creates an event to transition.
 */
void snStartingSession_OnEnter(hsmStateBase* thisPtr) { // @ 0x823E41F8
    snNotifier* notifier = (snNotifier*)((char*)thisPtr + 24);
    snSessionData* session = (snSessionData*)thisPtr->m_pSession;

    // Set up notification callback
    notifier->m_pOwner = thisPtr;
    notifier->m_pCallback = reinterpret_cast<void*>(&snSession_4110);

    // Register the notifier with the XAM session object
    snLinkedList_InsertNode(session->m_xamSession, notifier);

    // Attempt to start session via XAM
    bool result = xamSession_StartSession(session->m_xamSession);
    if (!result) {
        // Start completed immediately -- create event and transition
        hsmEventData evtState;
        hsmEvent_Init(&evtState);
        evtState.m_pVtable = GuestVtable(VTBL_EVT_START_FAILED);
        snSession_TransitionStarting(thisPtr, &evtState);
    }
}

/**
 * snEnding::OnEnter @ 0x823E4698 | size: 0x90 | vfn_14
 *
 * Entry handler for the Ending sub-state within Active. Increments
 * join reference count, sets up notification callback, registers with
 * session's linked list, then calls xamSession_EndSession. If end
 * returns immediately, creates an event to transition.
 */
void snEnding_OnEnter(hsmStateBase* thisPtr) { // @ 0x823E4698
    snNotifier* notifier = (snNotifier*)((char*)thisPtr + 24);
    snSessionData* session = (snSessionData*)thisPtr->m_pSession;

    // Increment join reference count
    session->m_nJoinRefCount++;

    // Set up notification callback
    notifier->m_pCallback = reinterpret_cast<void*>(&snSession_45B0);
    notifier->m_pOwner = thisPtr;

    // Register the notifier with the XAM session object
    snLinkedList_InsertNode(session->m_xamSession, notifier);

    // Attempt to end session via XAM
    bool result = xamSession_EndSession(session->m_xamSession);
    if (!result) {
        // End completed immediately -- create event and transition
        hsmEventData evtState;
        hsmEvent_Init(&evtState);
        evtState.m_pVtable = GuestVtable(VTBL_EVT_END_FAILED);
        snSession_TransitionEnding(thisPtr, &evtState);
    }
}

// --------------------------------------------------------------------------
// snSession HSM OnExit Handlers -- Batch 2
// --------------------------------------------------------------------------

/**
 * snActive::OnExit_Full @ 0x823E4918 | size: 0xC4 | vfn_6
 *
 * Exit handler for the Active state. Cancels the notifiers at this+24,
 * this+1436, this+1460 and this+2920.
 */
void snActive_OnExit_Full(hsmStateBase* thisPtr) { // @ 0x823E4918
    for (const int offset : {24, 1436, 1460, 2920}) {
        CancelNotifier((snNotifier*)((char*)thisPtr + offset));
    }
}

/**
 * snStarting::OnExit_Full @ 0x823E4520 | size: 0x7C | vfn_6
 *
 * Exit handler for the Starting sub-state within Active. Cancels the
 * notifiers at this+24 and this+1412.
 */
void snStarting_OnExit_Full(hsmStateBase* thisPtr) { // @ 0x823E4520
    for (const int offset : {24, 1412}) {
        CancelNotifier((snNotifier*)((char*)thisPtr + offset));
    }
}

// --------------------------------------------------------------------------
// snSession HSM OnTick / Event Handlers -- Batch 2
// --------------------------------------------------------------------------

// Type ids of events, as returned by the event's vtable slot 1. Set at startup.
uint32_t g_evtType_HostChangePresenceSucceeded = 0xFFFFFFFF;  // @ 0x825D18AC
uint32_t g_evtType_End = 0xFFFFFFFF;                          // @ 0x825D1924
uint32_t g_evtType_DroppedConnection = 0xFFFFFFFF;            // @ 0x825D1978
uint32_t g_evtType_ClosedConnection = 0xFFFFFFFF;             // @ 0x825D1984

// Not decompiled yet
extern void snSession_HandleClose(hsmStateBase* thisPtr);               // @ 0x823E8BB0
extern void SinglesNetworkClient_ProcessChange(hsmStateBase* thisPtr);  // @ 0x823E87F8

/**
 * snRoot::OnTick @ 0x823E2590 | size: 0xBC | vfn_12
 *
 * Tick handler for the root state. Checks the event queue for
 * EvtDroppedConnection or EvtClosedConnection. If either matches,
 * calls snSession_HandleClose to process session shutdown.
 * Otherwise sets the consumed flag to false.
 */
void snRoot_OnTick(hsmStateBase* thisPtr, void* event, uint8_t* consumed) { // @ 0x823E2590
    *consumed = 1;

    // Get event via vfn_10 (GetCurrentEvent)
    void* (*getEvent)(hsmStateBase*) = (void* (*)(hsmStateBase*))thisPtr->m_pVtable[10];
    void* evtObj = getEvent(thisPtr);

    // Get event type via vfn_1
    hsmEventNode* evtData = *(hsmEventNode**)((char*)evtObj + 12);
    void** evtVtable = *(void***)evtData;
    int32_t (*getType)(hsmEventNode*) = (int32_t (*)(hsmEventNode*))evtVtable[1];
    int32_t evtType = getType(evtData);

    // Check for EvtDroppedConnection
    if (evtType == (int32_t)g_evtType_DroppedConnection) {
        snSession_HandleClose(thisPtr);
        return;
    }

    // Check for EvtClosedConnection
    getEvent = (void* (*)(hsmStateBase*))thisPtr->m_pVtable[10];
    evtObj = getEvent(thisPtr);
    evtData = *(hsmEventNode**)((char*)evtObj + 12);
    evtVtable = *(void***)evtData;
    getType = (int32_t (*)(hsmEventNode*))evtVtable[1];
    evtType = getType(evtData);

    if (evtType == (int32_t)g_evtType_ClosedConnection) {
        snSession_HandleClose(thisPtr);
        return;
    }

    // Event not consumed
    *consumed = 0;
}

/**
 * snChanging::OnTick @ 0x823E3470 | size: 0xAC | vfn_12
 *
 * Tick handler for the Changing sub-state within ChangingPresence.
 * On EvtHostChangePresenceSucceeded, tells the guests about it
 * (SinglesNetworkClient_ProcessChange) and goes on to WaitingForReplies.
 */
void snChanging_OnTick(hsmStateBase* thisPtr, void* event, uint8_t* consumed) { // @ 0x823E3470
    *consumed = 1;

    // Get event type
    void* (*getEvent)(hsmStateBase*) = (void* (*)(hsmStateBase*))thisPtr->m_pVtable[10];
    void* evtObj = getEvent(thisPtr);
    hsmEventNode* evtData = *(hsmEventNode**)((char*)evtObj + 12);
    void** evtVtable = *(void***)evtData;
    int32_t (*getType)(hsmEventNode*) = (int32_t (*)(hsmEventNode*))evtVtable[1];
    int32_t evtType = getType(evtData);

    if (evtType != (int32_t)g_evtType_HostChangePresenceSucceeded) {
        *consumed = 0;
        return;
    }

    // Get context via vfn_11
    hsmContext* (*getContext)(hsmStateBase*) = (hsmContext* (*)(hsmStateBase*))thisPtr->m_pVtable[11];
    hsmContext* context = getContext(thisPtr);

    void* targetState = (char*)thisPtr->m_pSelf + 5828;  // +0x16C4 WaitingForReplies

    // Leave the current states
    snSession_AssociateConnections(context, thisPtr, targetState);

    SinglesNetworkClient_ProcessChange(thisPtr);

    // Enter the new ones
    snSession_ProcessPendingConnections(context, thisPtr, targetState);
}

/**
 * snWaitingForReplies::OnTick @ 0x823E35D0 | size: 0x94 | vfn_12
 *
 * Tick handler for the WaitingForReplies sub-state. Gets the event via
 * vfn_10, checks its type via vfn_1. On type 0 (the timeout event, going by
 * the timer set on entry) queues EvtChangePresenceFailed. Otherwise clears the
 * consumed flag.
 */
void snWaitingForReplies_OnTick(hsmStateBase* thisPtr, void* event, uint8_t* consumed) { // @ 0x823E35D0
    *consumed = 1;

    // Get event type
    void* (*getEvent)(hsmStateBase*) = (void* (*)(hsmStateBase*))thisPtr->m_pVtable[10];
    void* evtObj = getEvent(thisPtr);
    hsmEventNode* evtData = *(hsmEventNode**)((char*)evtObj + 12);
    void** evtVtable = *(void***)evtData;
    int32_t (*getType)(hsmEventNode*) = (int32_t (*)(hsmEventNode*))evtVtable[1];
    int32_t result = getType(evtData);

    if (result == 0) {
        hsmEventData evtState;
        hsmEvent_Init(&evtState);
        evtState.m_pVtable = GuestVtable(VTBL_EVT_CHANGE_PRESENCE_FAILED);
        snSession_TransitionChanging(thisPtr, &evtState);
    } else {
        *consumed = 0;
    }
}

/**
 * snInProgress::OnTick @ 0x823E3FC0 | size: 0xA4 | vfn_12
 *
 * Tick handler for the InProgress sub-state within Active. Checks the
 * event queue for EvtEnd and goes on to Ending when it is there.
 */
void snInProgress_OnTick(hsmStateBase* thisPtr, void* event, uint8_t* consumed) { // @ 0x823E3FC0
    *consumed = 1;

    // Get event type
    void* (*getEvent)(hsmStateBase*) = (void* (*)(hsmStateBase*))thisPtr->m_pVtable[10];
    void* evtObj = getEvent(thisPtr);
    hsmEventNode* evtData = *(hsmEventNode**)((char*)evtObj + 12);
    void** evtVtable = *(void***)evtData;
    int32_t (*getType)(hsmEventNode*) = (int32_t (*)(hsmEventNode*))evtVtable[1];
    int32_t evtType = getType(evtData);

    if (evtType != (int32_t)g_evtType_End) {
        *consumed = 0;
        return;
    }

    // Get context via vfn_11
    hsmContext* (*getContext)(hsmStateBase*) = (hsmContext* (*)(hsmStateBase*))thisPtr->m_pVtable[11];
    hsmContext* context = getContext(thisPtr);

    void* targetState = (char*)thisPtr->m_pSelf + 3344;  // +0xD10 Ending

    snSession_AssociateConnections(context, thisPtr, targetState);
    snSession_ProcessPendingConnections(context, thisPtr, targetState);
}

/**
 * snStarting::OnUpdate @ 0x823E4078 | size: 0x88 | vfn_13
 *
 * Update handler for the Starting sub-state. Checks session flags at
 * session+0xEA0. If bits 3 and 7 are both set (masks 0x08 and 0x80),
 * selects the child at this+24 (ArbHostRegistering). Otherwise selects
 * the child at this+1412 (StartingSession). Then calls vfn_11 to get
 * context and makes the transition to the selected child.
 */
void snStarting_OnUpdate(hsmStateBase* thisPtr) { // @ 0x823E4078
    snSessionData* session = thisPtr->m_pSession;
    uint8_t flags = session->m_sessionFlags;

    hsmContext* context;
    hsmStateBase* selectedChild;

    hsmContext* (*getContext)(hsmStateBase*) = (hsmContext* (*)(hsmStateBase*))thisPtr->m_pVtable[11];

    if ((flags & 0x08) != 0 && (flags & 0x80) != 0) {
        // Use ArbHostRegistering child
        context = getContext(thisPtr);
        selectedChild = (hsmStateBase*)((char*)thisPtr + 24);
    } else {
        // Use StartingSession child
        context = getContext(thisPtr);
        selectedChild = (hsmStateBase*)((char*)thisPtr + 1412);
    }

    snSession_AssociateConnections(context, thisPtr, selectedChild);
    snSession_ProcessPendingConnections(context, thisPtr, selectedChild);
}

// --------------------------------------------------------------------------
// snSession HSM State Destructors -- Batch 3
// --------------------------------------------------------------------------

/**
 * snMigrating::~snMigrating @ 0x823E5998 | size: 0x5C | vfn_0
 *
 * Destructor for the Migrating state. Destroys the embedded migrate machine
 * child at this+24 via snMigrateMachine_DestroyBody, then calls hsmState base destructor.
 * Conditionally frees memory if flags bit 0 is set.
 */
void snMigrating_Destructor(hsmStateBase* thisPtr, uint32_t flags) { // @ 0x823E5998
    snMigrateMachine_DestroyBody((hsmStateBase*)((char*)thisPtr + 24));
    hsmState_DestroySession(thisPtr);
    if (flags & 1) {
        rage_free(thisPtr);
    }
}

/**
 * snChangingPresence::~snChangingPresence @ 0x823E5BF0 | size: 0x64 | vfn_0
 *
 * Destructor for the ChangingPresence state. Destroys the embedded
 * WaitingForReplies child at this+72 via hsmChildState_Destroy_5C58, then destroys the
 * Changing notifier at this+24 via snSession_5E20_gen, then calls hsmState
 * base destructor. Conditionally frees memory.
 */
void snChangingPresence_Destructor(hsmStateBase* thisPtr, uint32_t flags) { // @ 0x823E5BF0
    hsmChildState_Destroy_5C58((hsmStateBase*)((char*)thisPtr + 72));
    hsmNotifyState_Destroy((hsmStateBase*)((char*)thisPtr + 24));
    hsmState_DestroySession(thisPtr);
    if (flags & 1) {
        rage_free(thisPtr);
    }
}

/**
 * snArbGuestRegistering::~snArbGuestRegistering @ 0x823E6068 | size: 0x5C | vfn_0
 *
 * Destructor for the ArbGuestRegistering sub-state within Active::Idle.
 * Destroys the embedded child at this+24 via hsmChildState_Destroy_6178, then calls hsmState
 * base destructor. Conditionally frees memory.
 */
void snArbGuestRegistering_Destructor(hsmStateBase* thisPtr, uint32_t flags) { // @ 0x823E6068
    hsmChildState_Destroy_6178((hsmStateBase*)((char*)thisPtr + 24));
    hsmState_DestroySession(thisPtr);
    if (flags & 1) {
        rage_free(thisPtr);
    }
}

// --------------------------------------------------------------------------
// snSession Notification Callback Handlers -- Batch 3
//
// These handle async operation results. Each checks the result code (r5),
// and on success creates an EvtCreateSucceeded event with session data,
// or on failure creates an EvtCreateFailed event. Both are dispatched
// via snSession_DispatchEventWithData or snSession_DispatchSimpleEvent.
// --------------------------------------------------------------------------

/**
 * snSession_DD70_w @ 0x823DDD70 | size: 0x84
 *
 * Notification callback for create-guest operations (result codes 2/3).
 * On result=2 (success): constructs EvtCreateSucceeded event with session
 * data from session+0x114/0x118, dispatches via snSession_DispatchEventWithData.
 * On result=3 (failure): constructs EvtCreateFailed event, dispatches via
 * snSession_DispatchSimpleEvent.
 */
void snSession_DD70_w(hsmStateBase* thisPtr, void* /*unused*/, int32_t resultCode) { // @ 0x823DDD70
    if (resultCode == 2) {
        // Success -- build EvtCreateSucceeded with session data
        snSessionData* session = (snSessionData*)thisPtr->m_pSelf;

        hsmEventData eventData;
        hsmEvent_Init(&eventData);
        eventData.m_nSessionId = session->m_nSessionId;
        eventData.m_sessionHandle = session->m_sessionHandle;
        // Set vtable to EvtCreateSucceeded
        eventData.m_pVtable = GuestVtable(VTBL_EVT_CREATE_SUCCEEDED);

        snSession_DispatchEventWithData(thisPtr, &eventData);
        return;
    }

    if (resultCode == 3) {
        // Failure -- build EvtCreateFailed
        hsmEventData eventData;
        hsmEvent_Init(&eventData);
        eventData.m_pVtable = GuestVtable(VTBL_EVT_CREATE_FAILED);
        snSession_DispatchSimpleEvent(thisPtr, &eventData);
    }
}

/**
 * snSession_E1A0_w @ 0x823DE1A0 | size: 0x84
 *
 * Notification callback for config-request operations (result codes 8/9).
 * Same pattern as DD70_w: on result=8 (success), creates EvtCreateSucceeded;
 * on result=9 (failure), creates EvtCreateFailed.
 */
void snSession_E1A0_w(hsmStateBase* thisPtr, void* /*unused*/, int32_t resultCode) { // @ 0x823DE1A0
    if (resultCode == 8) {
        snSessionData* session = (snSessionData*)thisPtr->m_pSelf;

        hsmEventData eventData;
        hsmEvent_Init(&eventData);
        eventData.m_nSessionId = session->m_nSessionId;
        eventData.m_sessionHandle = session->m_sessionHandle;
        eventData.m_pVtable = GuestVtable(VTBL_EVT_CREATE_SUCCEEDED);

        snSession_DispatchEventWithData(thisPtr, &eventData);
        return;
    }

    if (resultCode == 9) {
        hsmEventData eventData;
        hsmEvent_Init(&eventData);
        eventData.m_pVtable = GuestVtable(VTBL_EVT_CREATE_FAILED);
        snSession_DispatchSimpleEvent(thisPtr, &eventData);
    }
}

/**
 * snSession_E990 @ 0x823DE990 | size: 0x84
 *
 * Notification callback for start-session operations (result codes 10/11).
 * On result=10 (success), creates EvtCreateSucceeded with session data.
 * On result=11 (failure), creates EvtStartSessionFailed event and
 * dispatches via snSession_EnqueueEvtStartSessionFailed.
 */
void snSession_E990(hsmStateBase* thisPtr, void* /*unused*/, int32_t resultCode) { // @ 0x823DE990
    if (resultCode == 10) {
        snSessionData* session = (snSessionData*)thisPtr->m_pSelf;

        hsmEventData eventData;
        hsmEvent_Init(&eventData);
        eventData.m_nSessionId = session->m_nSessionId;
        eventData.m_sessionHandle = session->m_sessionHandle;
        eventData.m_pVtable = GuestVtable(VTBL_EVT_CREATE_SUCCEEDED);

        snSession_DispatchEventWithData(thisPtr, &eventData);
        return;
    }

    if (resultCode == 11) {
        hsmEventData eventData;
        hsmEvent_Init(&eventData);
        eventData.m_pVtable = GuestVtable(VTBL_EVT_START_SESSION_FAILED);
        snSession_EnqueueEvtStartSessionFailed(thisPtr, &eventData);
    }
}

/**
 * snSession_EB48_w @ 0x823DEB48 | size: 0x74
 *
 * Notification callback for simple event pairs (result codes 14/15).
 * Both success (14) and failure (15) create an EvtCreateFailed event
 * and dispatch via snSession_DispatchSimpleEvent. Returns early if
 * neither code matches.
 */
void snSession_EB48_w(hsmStateBase* thisPtr, void* /*unused*/, int32_t resultCode) { // @ 0x823DEB48
    if (resultCode == 14) {
        hsmEventData eventData;
        hsmEvent_Init(&eventData);
        eventData.m_pVtable = GuestVtable(VTBL_EVT_CREATE_FAILED);
        snSession_DispatchSimpleEvent(thisPtr, &eventData);
        return;
    }

    if (resultCode == 15) {
        hsmEventData eventData;
        hsmEvent_Init(&eventData);
        eventData.m_pVtable = GuestVtable(VTBL_EVT_CREATE_FAILED);
        snSession_DispatchSimpleEvent(thisPtr, &eventData);
    }
}

// --------------------------------------------------------------------------
// snSession Event Queue and Utility Functions -- Batch 3
// --------------------------------------------------------------------------

/**
 * snSession::EnqueueDestroyEvent @ 0x823E6D68 | size: 0xAC
 *
 * Creates and enqueues an EvtDestroy event into the session's event queue.
 * Gets the event queue from context+56 (via vfn_11 on the session offset+212),
 * allocates a 12-byte event node via the queue's allocator (vfn_1 at +4),
 * copies the EvtDestroy data into it, and inserts it into the queue via
 * snSession_AddNode.
 *
 * Returns true if the event was successfully enqueued, false if allocation failed.
 */
bool snSession_EnqueueDestroyEvent(snSessionData* thisPtr) { // @ 0x823E6D68
    hsmEventQueue* queue = (hsmEventQueue*)((char*)thisPtr + 212);

    // Initialize event data on stack with EvtDestroy vtable
    hsmEventData eventData;
    hsmEvent_Init(&eventData);
    eventData.m_pVtable = GuestVtable(VTBL_EVT_DESTROY);

    // Allocate event node: call allocator (vfn_1) with size=12, flags=0
    hsmEventAllocator* allocator = queue->m_pAllocator;
    hsmEventNode* (*allocFn)(hsmEventAllocator*, int32_t, int32_t) =
        (hsmEventNode* (*)(hsmEventAllocator*, int32_t, int32_t))allocator->m_pVtable[1];
    hsmEventNode* eventNode = allocFn(allocator, 12, 0);

    if (eventNode == nullptr) {
        return false;
    }

    // Set hsmEvent base vtable then overwrite with EvtDestroy
    eventNode->m_pVtable = GuestVtable(VTBL_HSM_EVENT);
    eventNode->m_pVtable = GuestVtable(VTBL_EVT_DESTROY);

    // Copy payload fields from stack event data to allocated node
    eventNode->m_nEventParam1 = eventData.m_nEventParam1;
    eventNode->m_nEventParam2 = eventData.m_nEventParam2;

    // Insert into event queue
    snSession_AddNode(&queue->m_list, eventNode);

    return true;
}

/**
 * snSession::ResetHsmState @ 0x823E8EE0 | size: 0x64
 *
 * Destructor body of a state, like hsmState_DestroySession but compiled for
 * another class.
 */
void snSession_ResetHsmState(hsmStateBase* thisPtr) { // @ 0x823E8EE0
    ResetStateBase(thisPtr);
}

// --------------------------------------------------------------------------
// snSession Event Dispatch Forwarders -- Batch 4 (8 functions, 164B each)
//
// All follow the same pattern:
//   1. Get HSM context via vfn_11, read event queue at context+56
//   2. Allocate a 12-byte event node from the queue's allocator (vfn_1)
//   3. If allocation succeeds, set up hsmEvent base vtable, copy 8 bytes
//      of event data from the caller's event struct (at +4), then set the
//      specific event subclass vtable, and enqueue via snSession_AddNode
// --------------------------------------------------------------------------

/**
 * snSession::EnqueueEvtApplyConfigFailed @ 0x823E9530 | size: 0xA4
 * Enqueues an EvtApplyConfigFailed event into the session event queue.
 */
void snSession_EnqueueEvtApplyConfigFailed(hsmStateBase* thisPtr, hsmEventData* eventData) { // @ 0x823E9530
    snSession_EnqueueTypedEvent(thisPtr, eventData, VTBL_EVT_APPLY_CONFIG_FAILED);
}

/**
 * snSession::EnqueueEvtStartSessionFailed @ 0x823E95D8 | size: 0xA4
 * Enqueues an EvtStartSessionFailed event into the session event queue.
 */
void snSession_EnqueueEvtStartSessionFailed(hsmStateBase* thisPtr, hsmEventData* eventData) { // @ 0x823E95D8
    snSession_EnqueueTypedEvent(thisPtr, eventData, VTBL_EVT_START_SESSION_FAILED);
}

/**
 * snSession::EnqueueEvtSessionJoinFailed @ 0x823E9680 | size: 0xA4
 * Enqueues an EvtSessionJoinFailed event into the session event queue.
 */
void snSession_EnqueueEvtSessionJoinFailed(hsmStateBase* thisPtr, hsmEventData* eventData) { // @ 0x823E9680
    snSession_EnqueueTypedEvent(thisPtr, eventData, VTBL_EVT_SESSION_JOIN_FAILED);
}

/**
 * snSession::EnqueueEvtJoinSucceeded @ 0x823E9728 | size: 0xA4
 * Enqueues an EvtJoinSucceeded event into the session event queue.
 */
void snSession_EnqueueEvtJoinSucceeded(hsmStateBase* thisPtr, hsmEventData* eventData) { // @ 0x823E9728
    snSession_EnqueueTypedEvent(thisPtr, eventData, VTBL_EVT_JOIN_SUCCEEDED);
}

/**
 * snSession::EnqueueEvtLeaveSucceeded @ 0x823E9B18 | size: 0xA4
 * Enqueues an EvtLeaveSucceeded event into the session event queue.
 */
void snSession_EnqueueEvtLeaveSucceeded(hsmStateBase* thisPtr, hsmEventData* eventData) { // @ 0x823E9B18
    snSession_EnqueueTypedEvent(thisPtr, eventData, VTBL_EVT_LEAVE_SUCCEEDED);
}

/**
 * snSession::EnqueueEvtMigrateSucceeded @ 0x823E9F08 | size: 0xA4
 * Enqueues an EvtMigrateSucceeded event into the session event queue.
 */
void snSession_EnqueueEvtMigrateSucceeded(hsmStateBase* thisPtr, hsmEventData* eventData) { // @ 0x823E9F08
    snSession_EnqueueTypedEvent(thisPtr, eventData, VTBL_EVT_MIGRATE_SUCCEEDED);
}

/**
 * snSession::EnqueueEvtMigrateFailed @ 0x823E9FB0 | size: 0xA4
 * Enqueues an EvtMigrateFailed event into the session event queue.
 */
void snSession_EnqueueEvtMigrateFailed(hsmStateBase* thisPtr, hsmEventData* eventData) { // @ 0x823E9FB0
    snSession_EnqueueTypedEvent(thisPtr, eventData, VTBL_EVT_MIGRATE_FAILED);
}

/**
 * snSession::EnqueueEvtChangePresenceSucceeded @ 0x823EAAC8 | size: 0xA4
 * Enqueues an EvtChangePresenceSucceeded event into the session event queue.
 */
void snSession_EnqueueEvtChangePresenceSucceeded(hsmStateBase* thisPtr, hsmEventData* eventData) { // @ 0x823EAAC8
    snSession_EnqueueTypedEvent(thisPtr, eventData, VTBL_EVT_CHANGE_PRESENCE_SUCCEEDED);
}

} // namespace snSession_States

} // namespace rage
