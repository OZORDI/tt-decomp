/**
 * net_io_hsm_context.cpp — hierarchical state machine used by network sessions
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * rage::hsmContext owns a tree of states and runs the transitions between
 * them: leave every state up to the common ancestor, enter every state down to
 * the target, then descend into initial children. The original logs
 * "Leaving: %s" and "Entering: %s" on the way.
 *
 * The exported names predate this understanding. "AssociateConnections" is the
 * leaving half of a transition and "ProcessPendingConnections" the entering
 * half; their last argument is the target state, not a list of connections.
 */
#include <cstdint>

namespace rage {

struct hsmContext;
struct hsmStateBase;
struct hsmEventNode;
struct snLinkedList;

namespace {

// Offsets are those of the original; the structures use host pointers, like
// the ones in snSessionStates.cpp that they are shared with.

struct ListLink {
    void*     m_pVtable;  // +0x00
    ListLink* m_pPrev;    // +0x04
    ListLink* m_pNext;    // +0x08
    uint8_t   m_flags;    // +0x0C  kNotLinked; not present in event nodes

    static constexpr uint8_t kNotLinked = 0x80;
};

struct LinkList {
    ListLink* m_pHead;   // +0x00
    ListLink* m_pTail;   // +0x04
    int32_t   m_nCount;  // +0x08
};

struct State {
    void**  m_pVtable;    // +0x00
    void*   m_unk04;      // +0x04
    State*  m_pParent;    // +0x08
    State*  m_pChild;     // +0x0C  child on the path to the current state

    template <typename Result = void>
    Result Call(int slot) {
        return reinterpret_cast<Result (*)(State*)>(m_pVtable[slot])(this);
    }

    // Virtual slots used by the context
    const char* GetName()        { return Call<const char*>(2); }
    int         EntersChild()    { return Call<int>(7); }
    ListLink*   GetActiveLink()  { return Call<ListLink*>(8); }
    void*       GetContext()     { return Call<void*>(11); }
    void        OnInitialEntry() { Call(13); }
    void        OnEnter()        { Call(14); }
    void        OnExit()         { Call(15); }
};

struct EventAllocator {
    void** m_pVtable;  // +0x00  slot 1: Allocate(size, alignment)
};

struct EventQueue {
    void*           m_pVtable;     // +0x00
    EventAllocator* m_pAllocator;  // +0x04
    LinkList        m_events;      // +0x08
};

struct Context {
    void*       m_pVtable;          // +0x00
    void*       m_unk04;            // +0x04
    State*      m_pCurrentState;    // +0x08
    uint8_t     m_pad0C[44];        // +0x0C
    EventQueue* m_pEventQueue;      // +0x38
    uint8_t     m_pad3C[24];        // +0x3C
    int32_t     m_transitionDepth;  // +0x54
    int32_t     m_initialDepth;     // +0x58  depth at which OnInitialEntry runs, 0 if none
    LinkList    m_activeLinks;      // +0x5C  links returned by GetActiveLink of entered states
    uint8_t     m_flags;            // +0x68  bit 7 is cleared by every exit

    static constexpr uint8_t kFlag80 = 0x80;
};

constexpr uint32_t kVtblAcceptJoinRequestFailed = 0x82072DA8;  // rage::EvtAcceptJoinRequestFailed

bool IsSelfOrAncestor(const State* candidate, const State* state) {
    for (; state != nullptr; state = state->m_pParent) {
        if (state == candidate) {
            return true;
        }
    }
    return false;
}

void AppendLink(LinkList& list, ListLink* link) {
    if (list.m_pHead != nullptr) {
        ListLink* tail = list.m_pTail;
        link->m_pNext = tail->m_pNext;
        if (tail->m_pNext != nullptr) {
            tail->m_pNext->m_pPrev = link;
        } else {
            list.m_pTail = link;
        }
        tail->m_pNext = link;
        link->m_pPrev = tail;
    } else {
        list.m_pHead = link;
        list.m_pTail = link;
        link->m_pPrev = nullptr;
        link->m_pNext = nullptr;
    }
    ++list.m_nCount;
}

void RemoveLink(LinkList& list, ListLink* link) {
    ListLink* next = link->m_pNext;
    if (link->m_pPrev == nullptr) {
        list.m_pHead = next;
        if (next != nullptr) {
            next->m_pPrev = nullptr;
        } else {
            list.m_pTail = nullptr;
        }
    } else {
        link->m_pPrev->m_pNext = next;
        if (next != nullptr) {
            next->m_pPrev = link->m_pPrev;
        } else {
            list.m_pTail = link->m_pPrev;
        }
    }
    link->m_pNext = nullptr;
    link->m_pPrev = nullptr;
    --list.m_nCount;
}

/**
 * FindCommonParent @ 0x823ED418 | size: 0xDC
 *
 * State at which a transition from `source` to `target` stops leaving and
 * starts entering. A state that is the source itself or contains it is left
 * and entered again. Null when the two have no ancestor in common.
 */
State* FindCommonParent(State* source, State* target) {
    if (source == target) {
        return source->m_pParent;
    }
    if (IsSelfOrAncestor(target, source->m_pParent)) {
        return target->m_pParent;
    }
    if (IsSelfOrAncestor(source, target->m_pParent)) {
        return source->m_pParent;
    }
    State* ancestor = source->m_pParent;
    while (ancestor != nullptr && !IsSelfOrAncestor(ancestor, target->m_pParent)) {
        ancestor = ancestor->m_pParent;
    }
    return ancestor;
}

/** AddActiveLink @ 0x823EDD10 | size: 0xA4 */
void AddActiveLink(Context* context, ListLink* link) {
    if (link == nullptr || (link->m_flags & ListLink::kNotLinked) == 0) {
        return;
    }
    AppendLink(context->m_activeLinks, link);
    link->m_flags &= static_cast<uint8_t>(~ListLink::kNotLinked);
}

/** RemoveActiveLink @ 0x823EDDB8 | size: 0xA8 */
void RemoveActiveLink(Context* context, ListLink* link) {
    if (link == nullptr || (link->m_flags & ListLink::kNotLinked) != 0) {
        return;
    }
    RemoveLink(context->m_activeLinks, link);
    link->m_flags |= ListLink::kNotLinked;
}

// Moves the context one level down and enters that state.
void EnterChild(Context* context) {
    State* state = context->m_pCurrentState->m_pChild;
    context->m_pCurrentState = state;
    state->GetName();  // only used for the "Entering: %s" log line
    context->m_pCurrentState->OnEnter();
    AddActiveLink(context, context->m_pCurrentState->GetActiveLink());
}

} // namespace

/**
 * snSession_AddNode @ 0x823EC068 | size: 0x70 — appends to the end of a list
 */
void snSession_AddNode(snLinkedList* list, hsmEventNode* node) {
    AppendLink(*reinterpret_cast<LinkList*>(list), reinterpret_cast<ListLink*>(node));
}

/**
 * snSession_AssociateConnections @ 0x823ED988 | size: 0x104
 *
 * First half of a transition: leaves the current state and its parents up to
 * the common ancestor of `source` and `target`. Nothing is left when there is
 * no source, or when called from OnInitialEntry of the running transition.
 */
void snSession_AssociateConnections(hsmContext* contextPtr, hsmStateBase* source, void* target) {
    auto* context = reinterpret_cast<Context*>(contextPtr);
    const bool isInitialEntry =
        context->m_initialDepth > 0 && context->m_initialDepth == context->m_transitionDepth;

    if (source != nullptr && !isInitialEntry) {
        State* ancestor =
            FindCommonParent(reinterpret_cast<State*>(source), static_cast<State*>(target));
        while (context->m_pCurrentState != ancestor) {
            context->m_pCurrentState->GetName();  // only used for the "Leaving: %s" log line
            context->m_pCurrentState->OnExit();
            RemoveActiveLink(context, context->m_pCurrentState->GetActiveLink());
            State* state = context->m_pCurrentState;
            state->m_pParent->m_pChild = state;
            context->m_pCurrentState = state->m_pParent;
        }
    }

    ++context->m_transitionDepth;
    context->m_flags &= static_cast<uint8_t>(~Context::kFlag80);
}

/**
 * snSession_ProcessPendingConnections @ 0x823EDA90 | size: 0x1AC
 *
 * Second half of a transition: enters the states between the current one and
 * `target`, then follows child states for as long as they ask for it. The
 * state where that ends gets OnInitialEntry, which may start a transition of
 * its own. The second argument is not used.
 */
void snSession_ProcessPendingConnections(hsmContext* contextPtr, hsmStateBase* /*source*/,
                                         void* targetPtr) {
    auto* context = reinterpret_cast<Context*>(contextPtr);
    auto* target = static_cast<State*>(targetPtr);

    // Point every ancestor at the child that leads to the target.
    State* state = target;
    do {
        state->m_pParent->m_pChild = state;
        state = state->m_pParent;
    } while (state != context->m_pCurrentState);

    while (context->m_pCurrentState != target) {
        EnterChild(context);
    }

    for (;;) {
        State* entered = context->m_pCurrentState;
        const bool entersChild = entered->EntersChild() == 1;
        if (!entersChild || context->m_pCurrentState->m_pChild == nullptr) {
            break;
        }
        EnterChild(context);
        if (context->m_pCurrentState == entered) {
            --context->m_transitionDepth;
            return;
        }
    }

    const int32_t savedDepth = context->m_initialDepth;
    context->m_initialDepth = context->m_transitionDepth;
    context->m_pCurrentState->OnInitialEntry();
    context->m_initialDepth = savedDepth;
    --context->m_transitionDepth;
}

// Untyped forms used by the other session machines.

void snSession_AddNode(void* list, void* node) {
    snSession_AddNode(static_cast<snLinkedList*>(list), static_cast<hsmEventNode*>(node));
}

void snSession_AssociateConnections(void* context, void* source, void* target) {
    snSession_AssociateConnections(static_cast<hsmContext*>(context),
                                   static_cast<hsmStateBase*>(source), target);
}

void snSession_ProcessPendingConnections(void* context, void* source, void* target) {
    snSession_ProcessPendingConnections(static_cast<hsmContext*>(context),
                                        static_cast<hsmStateBase*>(source), target);
}

} // namespace rage

void snSession_AddNode(void* list, void* node) {
    rage::snSession_AddNode(list, node);
}

void snSession_AssociateConnections(void* context, void* source, void* target) {
    rage::snSession_AssociateConnections(context, source, target);
}

void snSession_ProcessPendingConnections(void* context, void* source, void* target) {
    rage::snSession_ProcessPendingConnections(context, source, target);
}

/**
 * snHsmAcceptingJoinRequest_RaiseAcceptJoinRequestFailed @ 0x823E9A70 (was snHsmAcceptingJoinRequest_9A70) | size: 0xA4
 *
 * Posts a heap copy of an EvtAcceptJoinRequestFailed event to the context of
 * `state`. The event is dropped when the allocation fails.
 */
void snHsmAcceptingJoinRequest_RaiseAcceptJoinRequestFailed(void* state, void* event) {
    auto* context = static_cast<rage::Context*>(static_cast<rage::State*>(state)->GetContext());
    rage::EventQueue* queue = context->m_pEventQueue;

    using AllocateFn = void* (*)(rage::EventAllocator*, uint32_t size, uint32_t alignment);
    const auto allocate = reinterpret_cast<AllocateFn>(queue->m_pAllocator->m_pVtable[1]);
    auto* copy = static_cast<rage::ListLink*>(
        allocate(queue->m_pAllocator, sizeof(rage::ListLink), 0));
    if (copy == nullptr) {
        return;
    }
    const auto* source = static_cast<const rage::ListLink*>(event);
    copy->m_pPrev = source->m_pPrev;
    copy->m_pNext = source->m_pNext;
    copy->m_pVtable = reinterpret_cast<void*>(
        static_cast<uintptr_t>(rage::kVtblAcceptJoinRequestFailed));
    rage::AppendLink(queue->m_events, copy);
}
