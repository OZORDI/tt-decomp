/**
 * snSessionHelpers.cpp — what the states of a network session are built from
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Events, notification handlers, timeouts and the destructor bodies that the
 * original repeats for several state classes.
 */

#include "snSessionStates_internal.hpp"

#include <cstdio>
#include <cstring>

namespace rage {

/**
 * hsmEvent_Init @ 0x823DDA08 | size: 0x58
 *
 * Constructor of rage::snEvent, a rage::hsmEvent without data of its own. The
 * original first runs the resource-pointer constructor on both fields, which
 * has no effect because they are cleared right after.
 */
void hsmEvent_Init(hsmEventData* event) {
    event->m_pVtable = GuestVtable(VTBL_SN_EVENT);
    event->m_nEventParam1 = 0;
    event->m_nEventParam2 = 0;
}

/** Slot 2 of a state that has no name of its own @ 0x823ED280 | size: 0xC */
const char* hsmState_GetName(const hsmStateBase* /*state*/) {
    return "**NONAME**";
}

/**
 * hsmState_GetPath @ 0x823ED290 | size: 0xF8
 *
 * Slot 3: writes the names of the state and of all its parents, the outermost
 * first, with dots between them. Returns the buffer.
 */
char* hsmState_GetPath(hsmStateBase* state, char* buffer, int32_t size) {
    using GetNameFn = const char* (*)(hsmStateBase*);
    using GetPathFn = char* (*)(hsmStateBase*, char*, int32_t);
    const auto getName = reinterpret_cast<GetNameFn>(state->m_pVtable[2]);

    hsmStateBase* const parent = state->m_pParent;
    if (parent != nullptr) {
        reinterpret_cast<GetPathFn>(parent->m_pVtable[3])(parent, buffer, size);
        const int32_t length = static_cast<int32_t>(std::strlen(buffer));
        if (length < size) {
            std::snprintf(buffer + length, size - length, ".%s", getName(state));
        }
        return buffer;
    }

    const char* name = getName(state);
    char* out = buffer;
    for (int32_t left = size - 1; left > 0 && *name != '\0'; --left) {
        *out++ = *name++;
    }
    *out = '\0';
    return buffer;
}

/** hsmState_Reset @ 0x823E8D58 | size: 0x50 — slot 4: calls slot 6 and clears all links. */
void hsmState_Reset(hsmStateBase* state) {
    reinterpret_cast<void (*)(hsmStateBase*)>(state->m_pVtable[6])(state);
    state->m_pSession = nullptr;
    state->m_pSelf = nullptr;
    state->m_pSessionCtx = nullptr;
    state->m_pParent = nullptr;
    state->m_field_0x0C = nullptr;
}

/** hsmStateBase_Reset @ 0x823ED388 | size: 0x14 — slot 4 of the base class. */
void hsmStateBase_Reset(hsmStateBase* state) {
    state->m_pSessionCtx = nullptr;
    state->m_pParent = nullptr;
    state->m_field_0x0C = nullptr;
}

/**
 * hsmState_AttachChild @ 0x823EF850 | size: 0x60
 *
 * Gives a child state the context and root of its parent, lets it initialise
 * (vtable slot 5) and links it to the parent.
 */
void hsmState_AttachChild(hsmStateBase* parent, hsmStateBase* childState) {
    childState->m_pSessionCtx = parent->m_pSession;
    childState->m_pSession = parent->m_pSession;
    childState->m_pSelf = parent->m_pSelf;
    reinterpret_cast<void (*)(hsmStateBase*)>(childState->m_pVtable[5])(childState);
    childState->m_pParent = parent;
}

/**
 * snHsmContext_SetMaxTransitions @ 0x823ED4F8 | size: 0x78
 *
 * Despite its name, sets a timeout: "Setting timeout:%d ms at:%d". The
 * original also passes that to the debug print that is empty in this build.
 */
void snHsmContext_SetMaxTransitions(hsmStateBase* state, int32_t milliseconds) {
    auto getContext = reinterpret_cast<hsmContext* (*)(hsmStateBase*)>(state->m_pVtable[11]);
    hsmContext* context = getContext(state);
    context->m_flags |= hsmContext::kTimeoutSet;
    context->m_nTimeoutAt = context->m_nTime + milliseconds;
}

/**
 * snLinkedList_InsertNode @ 0x823DD170 | size: 0x80 — registers a handler with
 * a XAM session object, after the others
 */
void snLinkedList_InsertNode(void* xamSession, snNotifier* node) {
    snNotifierList* list = XamSessionHandlers(xamSession);
    if (snNotifier* tail = list->m_pTail; list->m_pHead != nullptr) {
        node->m_pNext = tail->m_pNext;
        if (tail->m_pNext != nullptr) {
            tail->m_pNext->m_pPrev = node;
        } else {
            list->m_pTail = node;
        }
        tail->m_pNext = node;
        node->m_pPrev = tail;
    } else {
        list->m_pHead = node;
        list->m_pTail = node;
        node->m_pNext = nullptr;
        node->m_pPrev = nullptr;
    }
    ++list->m_nCount;
    node->m_pSource = list;
}

/**
 * SinglesNetworkClient_RegisterNotify @ 0x823DA940 | size: 0x78 — registers a
 * message handler with a connection manager, before the others
 */
void SinglesNetworkClient_RegisterNotify(void* connectionManager, snNotifier* node) {
    snNotifierList* list = MessageHandlers(connectionManager);
    if (snNotifier* head = list->m_pHead) {
        node->m_pPrev = head->m_pPrev;
        if (head->m_pPrev != nullptr) {
            head->m_pPrev->m_pNext = node;
        } else {
            list->m_pHead = node;
        }
        head->m_pPrev = node;
        node->m_pNext = head;
    } else {
        list->m_pHead = node;
        list->m_pTail = node;
        node->m_pNext = nullptr;
        node->m_pPrev = nullptr;
    }
    ++list->m_nCount;
    node->m_pSource = connectionManager;
}

}  // namespace rage

/**
 * snNotifyHandler_Unregister @ 0x823B3D80 | size: 0xD8 — removes a handler from a
 * list; loops that stand on it move to the next one
 */
void snNotifyHandler_Unregister(void* notifyList, void* handler) {
    auto* list = static_cast<rage::snNotifierList*>(notifyList);
    auto* node = static_cast<rage::snNotifier*>(handler);
    for (rage::snNotifierCursor* cursor = list->m_pCursors; cursor != nullptr; cursor = cursor->m_pNext) {
        if (cursor->m_pCurrent == node) {
            if (node != nullptr) {
                cursor->m_pCurrent = node->m_pNext;
            }
            cursor->m_flags &= static_cast<uint8_t>(~rage::snNotifierCursor::kFlag80);
        }
    }

    if (node->m_pPrev != nullptr) {
        node->m_pPrev->m_pNext = node->m_pNext;
    } else {
        list->m_pHead = node->m_pNext;
    }
    if (node->m_pNext != nullptr) {
        node->m_pNext->m_pPrev = node->m_pPrev;
    } else {
        list->m_pTail = node->m_pPrev;
    }
    node->m_pNext = nullptr;
    node->m_pPrev = nullptr;
    --list->m_nCount;
}

namespace rage {

/** Destructor of a XAM notification handler: unregisters it. */
static void DestroyXamNotifyHandler(snNotifier* handler) {
    auto* list = static_cast<snNotifierList*>(handler->m_pSource);
    handler->m_pVtable = GuestVtable(VTBL_XAM_NOTIFY_HANDLER);
    if (list != nullptr) {
        snNotifyHandler_Unregister(list, handler);
        handler->m_pSource = nullptr;
    }
}

/** Destructor of a connection manager's message handler: unregisters it. */
static void DestroyMessageHandler(snNotifier* handler) {
    handler->m_pVtable = GuestVtable(VTBL_MESSAGE_HANDLER);
    if (handler->m_pSource != nullptr) {
        snNotifyHandler_Unregister(MessageHandlers(handler->m_pSource), handler);
        handler->m_pSource = nullptr;
    }
}

/**
 * hsmState_DestroySession @ 0x823E9010 | size: 0x68
 *
 * Destructor body of a state. The original also calls vtable slot 6 of the
 * class being destroyed, which is an empty function.
 */
void hsmState_DestroySession(hsmStateBase* state) {
    ResetStateBase(state);
}

/** hsmNotifyState_Destroy @ 0x823E5E20 | size: 0x68 — a state with a XAM notification handler */
void hsmNotifyState_Destroy(hsmStateBase* state) {
    DestroyXamNotifyHandler(reinterpret_cast<snNotifier*>(reinterpret_cast<uint8_t*>(state) + 0x18));
    hsmState_DestroySession(state);
}

/** hsmChildState_Destroy_5C58 @ 0x823E5C58 | size: 0x68 — a state with a message handler */
void hsmChildState_Destroy_5C58(hsmStateBase* state) {
    DestroyMessageHandler(reinterpret_cast<snNotifier*>(reinterpret_cast<uint8_t*>(state) + 0x18));
    hsmState_DestroySession(state);
}

/** hsmChildState_Destroy_6178 @ 0x823E6178 | size: 0x78 — a state with one handler of each kind */
void hsmChildState_Destroy_6178(hsmStateBase* state) {
    DestroyXamNotifyHandler(reinterpret_cast<snNotifier*>(reinterpret_cast<uint8_t*>(state) + 0x53C));
    DestroyMessageHandler(reinterpret_cast<snNotifier*>(reinterpret_cast<uint8_t*>(state) + 0x18));
    snSession_States::snSession_ResetHsmState(state);
}

/**
 * Helper: enqueues a typed HSM event into the session's event queue.
 * The original repeats this code for each event class; only the final
 * vtable differs.
 */
void snSession_EnqueueTypedEvent(hsmStateBase* thisPtr, hsmEventData* eventData, uint32_t eventVtable) {
    // Get HSM context via vfn_11
    hsmContext* (*getContext)(hsmStateBase*) = (hsmContext* (*)(hsmStateBase*))thisPtr->m_pVtable[11];
    hsmContext* context = getContext(thisPtr);

    // Get event queue at context+56
    hsmEventQueue* eventQueue = context->m_pEventQueue;

    // Allocate 12-byte event node via queue allocator (vfn_1)
    hsmEventAllocator* allocator = eventQueue->m_pAllocator;
    hsmEventNode* (*allocNode)(hsmEventAllocator*, uint32_t, uint32_t) =
        (hsmEventNode* (*)(hsmEventAllocator*, uint32_t, uint32_t))allocator->m_pVtable[1];
    hsmEventNode* node = allocNode(allocator, 12, 0);

    if (node == nullptr) return;

    // Set hsmEvent base vtable
    node->m_pVtable = GuestVtable(VTBL_HSM_EVENT);

    // Copy 8 bytes of event payload
    node->m_nEventParam1 = eventData->m_nEventParam1;
    node->m_nEventParam2 = eventData->m_nEventParam2;

    // Set specific event subclass vtable
    node->m_pVtable = GuestVtable(eventVtable);

    // Enqueue into event queue list
    snSession_AddNode(&eventQueue->m_list, node);
}

/** snSession_DispatchSimpleEvent @ 0x823E93D0 | size: 0xA8 — queues an EvtCreateFailed */
void snSession_DispatchSimpleEvent(hsmStateBase* thisPtr, hsmEventData* eventData) {
    snSession_EnqueueTypedEvent(thisPtr, eventData, VTBL_EVT_CREATE_FAILED);
}

/** snSession_TransitionDestroying @ 0x823EAA20 | size: 0xA8 — queues an EvtDestroyFailed */
void snSession_TransitionDestroying(hsmStateBase* thisPtr, hsmEventData* eventData) {
    snSession_EnqueueTypedEvent(thisPtr, eventData, VTBL_EVT_DESTROY_FAILED);
}

/** snSession_TransitionChanging @ 0x823EAB70 | size: 0xA8 — queues an EvtChangePresenceFailed */
void snSession_TransitionChanging(hsmStateBase* thisPtr, hsmEventData* eventData) {
    snSession_EnqueueTypedEvent(thisPtr, eventData, VTBL_EVT_CHANGE_PRESENCE_FAILED);
}

/** snSession_TransitionStarting @ 0x823EAC18 | size: 0xA8 — queues an EvtStartFailed */
void snSession_TransitionStarting(hsmStateBase* thisPtr, hsmEventData* eventData) {
    snSession_EnqueueTypedEvent(thisPtr, eventData, VTBL_EVT_START_FAILED);
}

/** snSession_TransitionEnding @ 0x823EACC0 | size: 0xA8 — queues an EvtEndFailed */
void snSession_TransitionEnding(hsmStateBase* thisPtr, hsmEventData* eventData) {
    snSession_EnqueueTypedEvent(thisPtr, eventData, VTBL_EVT_END_FAILED);
}

/**
 * snSession_DispatchEventWithData @ 0x823E9478 | size: 0xB8
 *
 * Queues an EvtCreateSucceeded, which carries the session id and handle.
 */
void snSession_DispatchEventWithData(hsmStateBase* thisPtr, hsmEventData* eventData) {
    auto getContext = reinterpret_cast<hsmContext* (*)(hsmStateBase*)>(thisPtr->m_pVtable[11]);
    hsmEventQueue* eventQueue = getContext(thisPtr)->m_pEventQueue;

    using Allocate = hsmEventData* (*)(hsmEventAllocator*, uint32_t size, uint32_t alignment);
    hsmEventAllocator* allocator = eventQueue->m_pAllocator;
    hsmEventData* event = reinterpret_cast<Allocate>(allocator->m_pVtable[1])(allocator, 24, 0);
    if (event == nullptr) {
        return;
    }
    event->m_nEventParam1 = eventData->m_nEventParam1;
    event->m_nEventParam2 = eventData->m_nEventParam2;
    event->m_pVtable = GuestVtable(VTBL_EVT_CREATE_SUCCEEDED);
    event->m_nSessionId = eventData->m_nSessionId;
    event->m_sessionHandle = eventData->m_sessionHandle;
    snSession_AddNode(&eventQueue->m_list, reinterpret_cast<hsmEventNode*>(event));
}

}  // namespace rage
