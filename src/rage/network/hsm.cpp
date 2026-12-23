/**
 * hsm.cpp — hierarchical state machine
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/hsm.hpp"

#include <cstring>

extern "C" void nop_8240E6D0(const char* format, ...);   // debug output, empty in the shipped game
extern "C" char* rage_snprintf(char* text, size_t size, const char* format, ...);   // @ 0x820C0B40

namespace rage {

/** hsmEventQueue::Pop @ 0x823ED188 | size: 0xF8 */
hsmEvent* hsmEventQueue::Pop() {
    if (m_pCurrent != nullptr) {
        m_pCurrent->~hsmEvent();
        m_pAllocator->vtable->Free(m_pAllocator, m_pCurrent);
    }
    m_pCurrent = m_events.First();
    if (m_pCurrent != nullptr) {
        m_events.Remove(m_pCurrent);
    }
    return m_pCurrent;
}

// ── states ──────────────────────────────────────────────────────────────────

/** hsmStateBase::GetPath [vtable slot 3] @ 0x823ED290 | size: 0xF8 */
char* hsmStateBase::GetPath(char* buffer, int size) const {
    if (m_pParent != nullptr) {
        m_pParent->GetPath(buffer, size);
        const int length = static_cast<int>(std::strlen(buffer));
        if (length < size) {
            rage_snprintf(buffer + length, static_cast<size_t>(size - length), ".%s", GetName());
        }
        return buffer;
    }

    const char* name = GetName();
    char* end = buffer;
    for (int room = size - 1; room > 0 && *name != '\0'; --room) {
        *end++ = *name++;
    }
    *end = '\0';
    return buffer;
}

/** hsmStateBase::OnEvent [vtable slot 12] @ 0x823ED3A0 | size: 0xC */
void hsmStateBase::OnEvent(const hsmEvent& /*event*/, bool& isHandled) {
    isHandled = false;
}

/** hsmStateBase::StopUpdates @ 0x823ED3B0 | size: 0x60 */
void hsmStateBase::StopUpdates() {
    hsmActiveLink* link = GetActiveLink();
    GetContext()->RemoveActiveLink(link);
}

/** hsmStateBase::SetTimeout @ 0x823ED4F8 | size: 0x78 */
void hsmStateBase::SetTimeout(int milliseconds) {
    GetContext()->SetTimeout(milliseconds);
}

void hsmContext::SetTimeout(int milliseconds) {
    nop_8240E6D0("Setting timeout:%d ms at:%d", milliseconds, m_time);
    m_timeoutTime = m_time + milliseconds;
    m_isTimeoutSet = 1;
}

void hsmStateBase::GoTo(hsmStateBase& target) {
    hsmContext* context = GetContext();
    context->Leave(this, &target);
    context->Enter(this, &target);
}

// ── context ─────────────────────────────────────────────────────────────────

/** hsmContext::hsmContext @ 0x823ED570 | size: 0x90 */
hsmContext::hsmContext() = default;

/** hsmContext::~hsmContext [vtable slot 0] body @ 0x823ED6A8 | size: 0x78 */
hsmContext::~hsmContext() {
    Shutdown();
}

/** hsmContext::Start @ 0x823ED720 | size: 0x68 */
void hsmContext::Start(rageAllocator* allocator, hsmStateBase* root) {
    Shutdown();
    m_pRoot = root;
    m_timeoutTime = 0;
    m_time = 0;
    m_transitionDepth = 0;
    m_initialEntryDepth = 0;
    m_isTimeoutSet = 0;
    m_pCurrent = &m_top;
    m_queues[0].Init(allocator);
    m_queues[1].Init(allocator);
    m_pRoot->m_pParent = &m_top;
}

/** hsmContext::Shutdown @ 0x823ED788 | size: 0x98 */
void hsmContext::Shutdown() {
    if (m_pRoot != nullptr) {
        m_pRoot->Reset();
    }
    m_pRoot = nullptr;
    m_pCurrent = nullptr;
    m_timeoutTime = 0;
    m_time = 0;
    m_transitionDepth = 0;
    m_initialEntryDepth = 0;
    m_isTimeoutSet = 0;
    for (hsmEventQueue& queue : m_queues) {
        queue.Clear();
        queue.Init(nullptr);
    }
}

/** hsmContext::Update [vtable slot 1] @ 0x823ED820 | size: 0x168 */
void hsmContext::Update(int time) {
    // Events that are posted from now on are handled in the next frame.
    hsmEventQueue* queue = m_pQueue;
    m_pQueue = queue == &m_queues[0] ? &m_queues[1] : &m_queues[0];
    while (const hsmEvent* event = queue->Pop()) {
        if (!IsInTransition()) {
            Dispatch(event);
        }
    }

    m_time = time;
    if (m_isTimeoutSet && time - m_timeoutTime >= 0) {
        nop_8240E6D0("Timing out at:%d", time);
        m_isTimeoutSet = 0;
        const hsmEventTimeout event;
        if (!IsInTransition()) {
            Dispatch(&event);
        }
    }

    for (hsmActiveLink* link = m_activeLinks.First(); link != nullptr; link = link->m_links.m_pNext) {
        link->m_pState->Update(time);
    }
}

/** hsmContext::Dispatch @ 0x823EDC40 | size: 0xD0 */
void hsmContext::Dispatch(const hsmEvent* event) {
    const int type = event != nullptr ? event->GetType() : -1;
    const char* name = event != nullptr ? event->GetName() : "NIL";
    nop_8240E6D0("[%s:%d]", name, type);

    bool isHandled = false;
    hsmStateBase* state = m_pCurrent;
    m_pEvent = event;
    while (state != &m_top && !isHandled) {
        state->OnEvent(*event, isHandled);
        state = state->m_pParent;
    }
    m_pEvent = nullptr;
}

/** True if a state is `ancestor` or below it. */
static bool IsWithin(const hsmStateBase* state, const hsmStateBase* ancestor) {
    for (; state != nullptr; state = state->m_pParent) {
        if (state == ancestor) {
            return true;
        }
    }
    return false;
}

/** hsmContext::FindCommonParent @ 0x823ED418 | size: 0xE0 */
hsmStateBase* hsmContext::FindCommonParent(hsmStateBase* a, hsmStateBase* b) {
    if (a == b) {
        return a->m_pParent;
    }
    if (IsWithin(a, b)) {
        return b->m_pParent;
    }
    if (IsWithin(b->m_pParent, a)) {
        return a->m_pParent;
    }
    hsmStateBase* parent = a->m_pParent;
    while (parent != nullptr && !IsWithin(b->m_pParent, parent)) {
        parent = parent->m_pParent;
    }
    return parent;
}

/** hsmContext::Leave @ 0x823ED988 | size: 0x108 */
void hsmContext::Leave(hsmStateBase* source, hsmStateBase* target) {
    // A transition that starts in OnInitialEntry only goes further down.
    const bool isInitialEntry = m_initialEntryDepth > 0 && m_initialEntryDepth == m_transitionDepth;
    if (source != nullptr && !isInitialEntry) {
        const hsmStateBase* parent = FindCommonParent(source, target);
        while (m_pCurrent != parent) {
            nop_8240E6D0("Leaving: %s", m_pCurrent->GetName());
            m_pCurrent->OnExit();
            RemoveActiveLink(m_pCurrent->GetActiveLink());
            m_pCurrent->m_pParent->m_pChild = m_pCurrent;
            m_pCurrent = m_pCurrent->m_pParent;
        }
    }
    ++m_transitionDepth;
    m_isTimeoutSet = 0;
}

/** Enters the active child of the current state. Inlined in the original. */
void hsmContext::EnterChild() {
    m_pCurrent = m_pCurrent->m_pChild;
    nop_8240E6D0("Entering: %s", m_pCurrent->GetName());
    m_pCurrent->OnEnter();
    AddActiveLink(m_pCurrent->GetActiveLink());
}

/** hsmContext::Enter @ 0x823EDA90 | size: 0x1B0 */
void hsmContext::Enter(hsmStateBase* /*source*/, hsmStateBase* target) {
    hsmStateBase* state = target;
    do {
        state->m_pParent->m_pChild = state;
        state = state->m_pParent;
    } while (state != m_pCurrent);

    while (m_pCurrent != target) {
        EnterChild();
    }
    while (m_pCurrent->ReentersChild() && m_pCurrent->m_pChild != nullptr) {
        EnterChild();
    }

    const int previousDepth = m_initialEntryDepth;
    m_initialEntryDepth = m_transitionDepth;
    m_pCurrent->OnInitialEntry();
    m_initialEntryDepth = previousDepth;
    --m_transitionDepth;
}

/** hsmContext::AddActiveLink @ 0x823EDD10 | size: 0xA8 */
void hsmContext::AddActiveLink(hsmActiveLink* link) {
    if (link != nullptr && link->m_isUnlinked) {
        m_activeLinks.PushBack(link);
        link->m_isUnlinked = 0;
    }
}

/** hsmContext::RemoveActiveLink @ 0x823EDDB8 | size: 0xA8 */
void hsmContext::RemoveActiveLink(hsmActiveLink* link) {
    if (link != nullptr && !link->m_isUnlinked) {
        m_activeLinks.Remove(link);
        link->m_isUnlinked = 1;
    }
}

} // namespace rage
