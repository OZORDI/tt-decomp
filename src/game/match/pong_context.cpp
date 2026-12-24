/**
 * pong_context.cpp — base classes of the game's screens
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_context.hpp"

#include <cstdarg>
#include <cstring>

extern "C" void nop_8240E6D0(const char* format, ...);      // @ 0x8240E6D0, prints in a debug build

// Broadcast list. globals.c names the arrays by content.
extern "C" {
extern uint32_t g_messageSinkCount;         // @ 0x825F3864  number of sinks
extern void* g_messageSinks[256];           // @ 0x825F3868  the sinks; the original has 64 slots
extern uint32_t g_messageSinkGroups[256];   // @ 0x825F3968  a number per sink, meaning unknown
extern uint8_t g_messageSinkTargets[64];    // @ 0x825F3A68  message groups the sink listens to
}

// ─────────────────────────────────────────────────────────────────────────────
// pongContextBase
// ─────────────────────────────────────────────────────────────────────────────

/** pongContextBase::IsVisible @ 0x82412DA0 */
bool pongContextBase::IsVisible() const {
    return m_state == ENTERING || m_state == SHOWN || m_state == LEAVING;
}

/**
 * pongContextBase::RequestState @ 0x82412DD0 | size: 0x80
 *
 * Showing or hiding a context that has a transition goes through ENTERING or
 * LEAVING first.
 */
void pongContextBase::RequestState(int state) {
    if (state == m_state) {
        return;
    }
    if (m_state == READY && state == SHOWN && m_pEnterTransition != nullptr) {
        m_requestedState = ENTERING;
    } else if (m_state == SHOWN && state == READY && m_pLeaveTransition != nullptr) {
        m_requestedState = LEAVING;
    } else {
        m_requestedState = state;
    }
}

/**
 * pongContextBase::ApplyRequestedState @ 0x82412E50 | size: 0x148
 *
 * Moves on when a transition has finished, then switches to the requested
 * state. Returns false only when CanChangeState refuses.
 */
bool pongContextBase::ApplyRequestedState() {
    if (m_state == ENTERING && m_pEnterTransition != nullptr && m_pEnterTransition->IsFinished()) {
        m_requestedState = SHOWN;
    } else if (m_state == LEAVING && m_pLeaveTransition != nullptr && m_pLeaveTransition->IsFinished()) {
        m_requestedState = READY;
    } else if (m_state == m_requestedState) {
        return true;
    }

    if (m_requestedState == ENTERING && m_pEnterTransition != nullptr) {
        m_pEnterTransition->Start();
    } else if (m_requestedState == LEAVING && m_pLeaveTransition != nullptr) {
        m_pLeaveTransition->Start();
    }

    if (!CanChangeState()) {
        return false;
    }
    m_state = m_requestedState;
    return true;
}

/** pongContextBase::Activate @ 0x82412C18 | size: 0x84 */
bool pongContextBase::Activate() {
    if (m_state != INACTIVE || !OnActivate()) {
        return false;
    }
    ResetToReady();
    return true;
}

/** pongContextBase::Deactivate @ 0x82412CA0 | size: 0x7C */
bool pongContextBase::Deactivate() {
    if (m_state != READY || !OnDeactivate()) {
        return false;
    }
    m_requestedState = INACTIVE;
    m_state = INACTIVE;
    return true;
}

/** pongContextBase::ResetToReady @ 0x82412F98 | size: 0x28 */
void pongContextBase::ResetToReady() {
    m_requestedState = READY;
    m_state = READY;
    m_pEnterTransition = nullptr;
    m_pLeaveTransition = nullptr;
    OnReset();
}

/** pongContextBase::Update @ 0x82412FC0 | size: 0xB4 */
void pongContextBase::Update() {
    OnPreUpdate();
    if (m_state == ENTERING) {
        if (m_pEnterTransition != nullptr) {
            m_pEnterTransition->Update();
        }
    } else if (m_state == LEAVING) {
        if (m_pLeaveTransition != nullptr) {
            m_pLeaveTransition->Update();
        }
    }
    OnUpdate();
    OnPostUpdate();
}

/** pongContextBase::Draw @ 0x82412D20 | size: 0x10 */
void pongContextBase::Draw() {
    OnDraw();
}

/** pongContextBase::CallHooks19To21 @ 0x82412D30 | size: 0x60 */
void pongContextBase::CallHooks19To21() {
    vfn_19();
    vfn_20();
    vfn_21();
}

/** pongContextBase::CallHook22 @ 0x82412D90 | size: 0x10 */
void pongContextBase::CallHook22() {
    vfn_22();
}

// ─────────────────────────────────────────────────────────────────────────────
// ctxManager
// ─────────────────────────────────────────────────────────────────────────────

ctxManager::ctxManager(int32_t capacity)
    : m_capacity(capacity), m_ppContexts(new pongContextBase*[static_cast<size_t>(capacity)]) {}

/** ctxManager::~ctxManager @ 0x82229FC0 | size: 0x7C — forgets the overlays; the list of contexts is not freed. */
ctxManager::~ctxManager() {
    for (Overlay& overlay : m_overlays) {
        overlay.m_pContext = nullptr;
        overlay.m_bVisible = false;
    }
}

/** ctxManager::Update @ 0x8222AB48 | size: 0x1F8 */
void ctxManager::Update() {
    if (m_pLeavingContext != nullptr && m_pLeavingContext->m_state == pongContextBase::READY) {
        m_pLeavingContext = nullptr;
    }

    if (m_pendingOperation != OPERATION_NONE) {
        pongContextBase* oldContext = nullptr;
        switch (m_pendingOperation) {
        case OPERATION_REPLACE:
            oldContext = m_ppContexts[m_top];
            m_ppContexts[m_top] = m_pPendingContext;
            break;
        case OPERATION_PUSH:
            if (m_top > -1) {
                oldContext = m_ppContexts[m_top];
            }
            ++m_top;
            m_ppContexts[m_top] = m_pPendingContext;
            break;
        case OPERATION_POP:
            oldContext = m_ppContexts[m_top];
            m_ppContexts[m_top] = nullptr;
            --m_top;
            if (m_top > -1) {
                m_ppContexts[m_top]->RequestState(pongContextBase::SHOWN);
            }
            break;
        default:
            nop_8240E6D0("invalid operation set: %d", m_pendingOperation);
            break;
        }
        if (m_pPendingContext != nullptr) {
            m_pPendingContext->RequestState(pongContextBase::SHOWN);
        }
        if (oldContext != nullptr) {
            oldContext->RequestState(pongContextBase::READY);
            if (oldContext->m_requestedState != pongContextBase::LEAVING) {
                oldContext->ApplyRequestedState();
            } else if (m_pLeavingContext == nullptr) {
                m_pLeavingContext = oldContext;
            }
        }
        m_pendingOperation = OPERATION_NONE;
        m_pPendingContext = nullptr;
    }

    for (int i = 0; i <= m_top; ++i) {
        m_ppContexts[i]->ApplyRequestedState();
    }
    if (m_pLeavingContext != nullptr) {
        if (m_pLeavingContext->m_state == pongContextBase::READY) {
            m_pLeavingContext = nullptr;
        } else {
            m_pLeavingContext->ApplyRequestedState();
        }
    }
}

/** ctxManager::UpdateOverlays @ 0x8222AE20 | size: 0x60 */
void ctxManager::UpdateOverlays() {
    for (int i = 0; i < m_overlayCount; ++i) {
        if (m_overlays[i].m_bVisible) {
            m_overlays[i].m_pContext->Update();
        }
    }
}

/** Part of shShell::Update. */
void ctxManager::UpdateAll() {
    Update();
    for (int i = 0; i <= m_top; ++i) {
        if (m_ppContexts[i]->IsVisible()) {
            m_ppContexts[i]->Update();
        }
    }
    if (m_pLeavingContext != nullptr) {
        m_pLeavingContext->Update();
    }
    UpdateOverlays();
}

/** Part of shShell::BeginRender. */
void ctxManager::DrawContexts() {
    for (int i = 0; i <= m_top; ++i) {
        if (m_ppContexts[i]->IsVisible()) {
            m_ppContexts[i]->Draw();
        }
    }
    if (m_pLeavingContext != nullptr) {
        m_pLeavingContext->Draw();
    }
}

/** ctxManager::DrawOverlays @ 0x8222AE80 | size: 0x60 */
void ctxManager::DrawOverlays() {
    for (int i = 0; i < m_overlayCount; ++i) {
        if (m_overlays[i].m_bVisible) {
            m_overlays[i].m_pContext->CallHooks19To21();
        }
    }
}

/** ctxManager::AddOverlay @ 0x8222AEE0 | size: 0x68 */
void ctxManager::AddOverlay(pongContextBase* context) {
    if (FindOverlay(context) >= 0) {
        return;
    }
    Overlay& overlay = m_overlays[m_overlayCount++];
    overlay.m_pContext = context;
    overlay.m_bVisible = false;
}

/** ctxManager::ShowContext @ 0x8222AD40 | size: 0x70 */
void ctxManager::ShowContext(int index) {
    contextTransition* const transition = m_ppContexts[index]->m_pEnterTransition;
    m_ppContexts[index]->m_pEnterTransition = nullptr;
    m_ppContexts[index]->RequestState(pongContextBase::SHOWN);
    m_ppContexts[index]->ApplyRequestedState();
    m_ppContexts[index]->m_pEnterTransition = transition;
}

/** ctxManager::HideContext @ 0x8222ADB0 | size: 0x70 */
void ctxManager::HideContext(int index) {
    contextTransition* const transition = m_ppContexts[index]->m_pLeaveTransition;
    m_ppContexts[index]->m_pLeaveTransition = nullptr;
    m_ppContexts[index]->RequestState(pongContextBase::READY);
    m_ppContexts[index]->ApplyRequestedState();
    m_ppContexts[index]->m_pLeaveTransition = transition;
}

/** ctxManager::Pop @ 0x8222AAF8 | size: 0x50. Callers pass two more arguments, both 0 and unread. */
void ctxManager::Pop() {
    HideContext(m_top);
    m_ppContexts[m_top] = nullptr;
    --m_top;
}

// ─────────────────────────────────────────────────────────────────────────────
// Messages
// ─────────────────────────────────────────────────────────────────────────────

void RegisterMessageSink(pongMessageSink* sink, uint32_t unkSelector) {
    g_messageSinkTargets[g_messageSinkCount] = 0x80;
    g_messageSinkGroups[g_messageSinkCount] = unkSelector;
    g_messageSinks[g_messageSinkCount] = sink;
    ++g_messageSinkCount;
}

/** Message_ReadArguments @ 0x8225E998 | size: 0xD0 */
void Message_ReadArguments(const pongMessage* message, const char* format, ...) {
    const uint8_t* argument = reinterpret_cast<const uint8_t*>(message) + 4;

    va_list outputs;
    va_start(outputs, format);
    for (; *format != '\0'; ++format) {
        if (*format == 'i' || *format == 'f') {
            std::memcpy(va_arg(outputs, void*), argument, 4);
            argument += 4;
        } else if (*format == 's') {
            const char* text = reinterpret_cast<const char*>(argument);
            *va_arg(outputs, const char**) = text;
            // Terminator included, rounded up to a multiple of four.
            argument += (std::strlen(text) + 4) & ~static_cast<size_t>(3);
        }
        // Other letters are ignored.
    }
    va_end(outputs);
}

// ─────────────────────────────────────────────────────────────────────────────
// pongStateBase
// ─────────────────────────────────────────────────────────────────────────────

/** pongStateBase::Create @ 0x82222D48 | size: 0x1C */
void pongStateBase::Create(void* machine, void* argument) {
    m_pMachine = machine;
    onCreate(argument);
}

/** Slot 7 of the screens @ 0x823057E8 (0x8230CC88 for the dialog state) */
void pongStateBase::ActivateContext(pongContextBase* context) {
    context->Activate();
}

namespace {

// The parts of rage::hsmContext used here.
class StateMachineView {
public:
    virtual void vfn_0() = 0;
    virtual void vfn_1() = 0;
    virtual void vfn_2() = 0;
    virtual void vfn_3() = 0;
    virtual void vfn_4() = 0;
    virtual void vfn_5() = 0;
    virtual bool IsValidState(uint32_t stateIndex) = 0; // [6]

    uint32_t m_unk04;                                   // +0x04
    pongStateBase** m_ppStates;                         // +0x08
};

}  // namespace

/** fsmMachine_GetStateName @ 0x822228B8 (was hsmContext_GetStateName) | size: 0x78 */
const char* fsmMachine_GetStateName(void* machine, uint32_t stateIndex) {
    StateMachineView* const states = static_cast<StateMachineView*>(machine);
    if (!states->IsValidState(stateIndex)) {
        return "UNKNOWN";
    }
    return states->m_ppStates[stateIndex]->GetName();
}
