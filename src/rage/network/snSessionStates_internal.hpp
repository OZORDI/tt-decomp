/**
 * snSessionStates_internal.hpp — types and helpers of the session's states
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets are those of the original. The structures use host pointers, so
 * embedded objects are only found at the right place in a 32-bit build.
 */
#pragma once

#include <initializer_list>
#include <stdint.h>
#include "rage/heap.hpp"

namespace rage {

// ---- Forward declarations / Struct layouts ----

class SinglesNetworkClient;
struct hsmStateBase;
struct snListNode;
struct snSessionData;
struct hsmStateBase;
struct hsmEventNode;
struct hsmEventData;

// Doubly-linked list used for event queues and connection lists
struct snLinkedList {
    snListNode* m_pHead;  // +0x00
    snListNode* m_pTail;  // +0x04
    int32_t m_nCount;     // +0x08
};

// Node in a doubly-linked list
struct snListNode {
    void*       m_pVtable;  // +0x00
    snListNode* m_pPrev;    // +0x04
    snListNode* m_pNext;    // +0x08
    uint8_t     m_flags;    // +0x0C  (bit 7 = dequeued marker)
};

// HSM event base: 12-byte allocatable node (vtable + 8 bytes payload)
// When queued in a linked list, m_nEventParam1/m_nEventParam2 are reused as prev/next pointers.
struct hsmEventNode {
    void* m_pVtable;              // +0x00
    union {
        uint32_t       m_nEventParam1;  // +0x04 (payload when not queued)
        hsmEventNode*  m_pPrev;         // +0x04 (link when queued)
    };
    union {
        uint32_t       m_nEventParam2;  // +0x08 (payload when not queued)
        hsmEventNode*  m_pNext;         // +0x08 (link when queued)
    };
};

// HSM event data passed on the stack (24 bytes, larger than the allocated node)
struct hsmEventData {
    void*    m_pVtable;       // +0x00
    uint32_t m_nEventParam1;  // +0x04
    uint32_t m_nEventParam2;  // +0x08
    uint32_t m_nSessionId;    // +0x0C
    uint64_t m_sessionHandle; // +0x10
    // padding to 24 bytes
};

// Notification handler embedded in a state (at state+24 in Joining, Destroying,
// ...). While registered it is a node of the notifying object's list.
struct snNotifier {
    void**        m_pVtable;    // +0x00
    hsmStateBase* m_pOwner;     // +0x04  back-pointer to owning state
    void*         m_pCallback;  // +0x08  function called on a notification
    snNotifier*   m_pPrev;      // +0x0C
    snNotifier*   m_pNext;      // +0x10
    void*         m_pSource;    // +0x14  object it is registered with
};

// hsmState base layout (24-byte header)
struct hsmStateBase {
    void**         m_pVtable;        // +0x00
    snSessionData* m_pSessionCtx;    // +0x04  session context pointer
    hsmStateBase*  m_pParent;        // +0x08  parent state
    void*          m_field_0x0C;     // +0x0C
    snSessionData* m_pSession;       // +0x10  session back-pointer
    hsmStateBase*  m_pSelf;          // +0x14  root state, copied from parent to child
};

// snSession layout (partial -- only offsets used in this file)
struct snSessionData {
    void**                 m_pVtable;          // +0x0000
    uint8_t                _pad0[160];         // +0x0004 .. +0x00A3
    SinglesNetworkClient*  m_pNetworkClient;   // +0x00A4 = offset 164
    uint8_t                _pad3[64];          // +0x00A8 .. +0x00E7
    uint8_t                m_xamSession[44];    // +0x00E8 .. +0x0113  start of the XAM session object
    uint32_t               m_nSessionId;       // +0x0114 = offset 276
    uint64_t               m_sessionHandle;    // +0x0118 = offset 280
    uint8_t                _pad5[3456];        // +0x0120 .. +0x0E9F
    uint8_t                m_sessionFlags;     // +0x0EA0 = offset 3744
    uint8_t                _pad6[31];          // +0x0EA1 .. +0x0EBF
    int32_t                m_nRepliesExpected; // +0x0EC0 = offset 3776  WaitingForReplies is done at this many replies
    uint8_t                _pad6b[4];          // +0x0EC4
    uint32_t               m_field_0xEC8;      // +0x0EC8 = offset 3784
    uint8_t                _pad7[5884];        // +0x0ECC .. +0x25C7
    int32_t                m_nJoinRefCount;    // +0x25C8 = offset 9672
};

// HSM event queue context: has vtable, allocator ptr, and linked list
struct hsmEventAllocator {
    void** m_pVtable;   // +0x00  vtable with alloc at slot 1
};

struct hsmEventQueue {
    void*             m_pVtable;     // +0x00
    hsmEventAllocator* m_pAllocator; // +0x04  allocator object
    snLinkedList       m_list;       // +0x08
};

// HSM context returned by vfn_11 (partial)
struct hsmContext {
    uint8_t         _pad00[56];     // +0x00
    hsmEventQueue*  m_pEventQueue;  // +0x38
    uint8_t         _pad3C[16];     // +0x3C
    int32_t         m_nTimeoutAt;   // +0x4C  ms
    int32_t         m_nTime;        // +0x50  ms, current time
    uint8_t         _pad54[20];     // +0x54
    uint8_t         m_flags;        // +0x68

    static constexpr uint8_t kTimeoutSet = 0x80;
};

// Position of a loop over a notifier list. Linked so that removing a node
// moves the loops that stand on it.
struct snNotifierCursor {
    snNotifier*       m_pCurrent;  // +0x00
    uint32_t          m_unk04;     // +0x04
    uint32_t          m_unk08;     // +0x08
    snNotifierCursor* m_pNext;     // +0x0C
    uint8_t           m_flags;     // +0x10

    static constexpr uint8_t kFlag80 = 0x80;  // cleared when the current node is removed
};

// List of registered notification handlers, embedded in the notifying object
struct snNotifierList {
    uint32_t          m_unk00;     // +0x00
    snNotifier*       m_pHead;     // +0x04
    snNotifier*       m_pTail;     // +0x08
    int32_t           m_nCount;    // +0x0C
    snNotifierCursor* m_pCursors;  // +0x10
};

// Defined in src/game/network/net_io_hsm_context.cpp
extern void snSession_AddNode(snLinkedList* list, hsmEventNode* node); // @ 0x823EC068, appends
extern void snSession_AssociateConnections(hsmContext* context, hsmStateBase* state, void* targetState); // @ 0x823ED988
extern void snSession_ProcessPendingConnections(hsmContext* context, hsmStateBase* state, void* targetState); // @ 0x823EDA90

// Destructor bodies, not decompiled yet
extern void snJoinMachine_DestroyNotifier(snNotifier* machine);   // @ 0x823E56C0
extern void snLeaveMachine_DestroyBody(hsmStateBase* machine);    // @ 0x823E5900
extern void snMigrateMachine_DestroyBody(hsmStateBase* machine);  // @ 0x823E5B50

/** Vtable of the original image. */
inline void** GuestVtable(uint32_t address) {
    return reinterpret_cast<void**>(static_cast<uintptr_t>(address));
}

constexpr uint32_t VTBL_HSM_EVENT = 0x82072864;                      // rage::hsmEvent
constexpr uint32_t VTBL_SN_EVENT = 0x82072878;                       // rage::snEvent
constexpr uint32_t VTBL_EVT_HOST_CHANGE_PRESENCE_SUCCEEDED = 0x8207288C;  // rage::EvtHostChangePresenceSucceeded
constexpr uint32_t VTBL_EVT_CHANGE_PRESENCE_SUCCEEDED = 0x820728A0;  // rage::EvtChangePresenceSucceeded
constexpr uint32_t VTBL_EVT_CHANGE_PRESENCE_FAILED = 0x820728B4;     // rage::EvtChangePresenceFailed
constexpr uint32_t VTBL_EVT_MIGRATE_SUCCEEDED = 0x820728C8;          // rage::EvtMigrateSucceeded
constexpr uint32_t VTBL_EVT_MIGRATE_FAILED = 0x820728DC;             // rage::EvtMigrateFailed
constexpr uint32_t VTBL_EVT_START_SUCCEEDED = 0x82072904;            // rage::EvtStartSucceeded
constexpr uint32_t VTBL_EVT_START_FAILED = 0x82072918;               // rage::EvtStartFailed
constexpr uint32_t VTBL_EVT_END_SUCCEEDED = 0x82072940;              // rage::EvtEndSucceeded
constexpr uint32_t VTBL_EVT_END_FAILED = 0x82072954;                 // rage::EvtEndFailed
constexpr uint32_t VTBL_EVT_DESTROY = 0x82072968;                    // rage::EvtDestroy
constexpr uint32_t VTBL_EVT_DESTROY_SUCCEEDED = 0x8207297C;          // rage::EvtDestroySucceeded
constexpr uint32_t VTBL_EVT_DESTROY_FAILED = 0x82072990;             // rage::EvtDestroyFailed
constexpr uint32_t VTBL_EVT_CREATE_FAILED = 0x82072A28;              // rage::EvtCreateFailed
constexpr uint32_t VTBL_EVT_APPLY_CONFIG_FAILED = 0x82072A64;        // rage::EvtApplyConfigFailed
constexpr uint32_t VTBL_EVT_START_SESSION_FAILED = 0x82072A8C;       // rage::EvtStartSessionFailed
constexpr uint32_t VTBL_EVT_CREATE_SUCCEEDED = 0x82072AA0;           // rage::EvtCreateSucceeded
constexpr uint32_t VTBL_EVT_JOIN_SUCCEEDED = 0x82072CF4;             // rage::EvtJoinSucceeded
constexpr uint32_t VTBL_EVT_SESSION_JOIN_FAILED = 0x82072DD0;        // rage::EvtSessionJoinFailed
constexpr uint32_t VTBL_EVT_LEAVE_SUCCEEDED = 0x820730BC;            // rage::EvtLeaveSucceeded
constexpr uint32_t VTBL_XAM_NOTIFY_HANDLER = 0x82073BC4;             // rlNotifier<rlSession>::NotifyHandler
constexpr uint32_t VTBL_MESSAGE_HANDLER = 0x8205C750;                // rage::snConnectionManager::MessageHandler
constexpr uint32_t VTBL_HSM_STATE_BASE = 0x82073F1C;                 // rage::hsmStateBase

/** Back to rage::hsmStateBase with all links cleared (inlined in each hsmState destructor). */
inline void ResetStateBase(hsmStateBase* state) {
    state->m_pVtable = GuestVtable(VTBL_HSM_STATE_BASE);
    state->m_pSession = nullptr;
    state->m_pSelf = nullptr;
    state->m_pSessionCtx = nullptr;
    state->m_pParent = nullptr;
    state->m_field_0x0C = nullptr;
}

/** List of the message handlers registered with a connection manager. */
inline snNotifierList* MessageHandlers(void* connectionManager) {
    return reinterpret_cast<snNotifierList*>(static_cast<uint8_t*>(connectionManager) + 0x2A0);
}

/** List of the notification handlers of a XAM session object. */
inline snNotifierList* XamSessionHandlers(void* xamSession) {
    return reinterpret_cast<snNotifierList*>(static_cast<uint8_t*>(xamSession) + 8);
}

// Defined in snSessionHelpers.cpp
void hsmEvent_Init(hsmEventData* event);
const char* hsmState_GetName(const hsmStateBase* state);
char* hsmState_GetPath(hsmStateBase* state, char* buffer, int32_t size);
void hsmState_Reset(hsmStateBase* state);
void hsmStateBase_Reset(hsmStateBase* state);
void hsmState_AttachChild(hsmStateBase* parent, hsmStateBase* childState);
void snHsmContext_SetMaxTransitions(hsmStateBase* state, int32_t milliseconds);
void snLinkedList_InsertNode(void* xamSession, snNotifier* node);
void SinglesNetworkClient_RegisterNotify(void* connectionManager, snNotifier* node);
void hsmState_DestroySession(hsmStateBase* state);
void hsmNotifyState_Destroy(hsmStateBase* state);
void hsmChildState_Destroy_5C58(hsmStateBase* state);
void hsmChildState_Destroy_6178(hsmStateBase* state);
void snSession_EnqueueTypedEvent(hsmStateBase* thisPtr, hsmEventData* eventData, uint32_t eventVtable);
void snSession_DispatchSimpleEvent(hsmStateBase* thisPtr, hsmEventData* eventData);
void snSession_TransitionDestroying(hsmStateBase* thisPtr, hsmEventData* eventData);
void snSession_TransitionChanging(hsmStateBase* thisPtr, hsmEventData* eventData);
void snSession_TransitionStarting(hsmStateBase* thisPtr, hsmEventData* eventData);
void snSession_TransitionEnding(hsmStateBase* thisPtr, hsmEventData* eventData);
void snSession_DispatchEventWithData(hsmStateBase* thisPtr, hsmEventData* eventData);

namespace snSession_States {
void snSession_ResetHsmState(hsmStateBase* thisPtr);
void snSession_EnqueueEvtStartSessionFailed(hsmStateBase* thisPtr, hsmEventData* eventData);
void snSession_EnqueueEvtChangePresenceSucceeded(hsmStateBase* thisPtr, hsmEventData* eventData);
}

}  // namespace rage

void snNotifyHandler_Unregister(void* notifyList, void* handler);  // @ 0x823B3D80
