/**
 * pong_legals.cpp — "Rockstar presents" screen shown between the logos and
 * the front end
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_states_internal.hpp"

#include "../../ui/hud_internal.hpp"
#include "../pong_controls.hpp"
#include "render_thread.hpp"

extern ControllerRecords* g_pInputDataMgr;          // @ 0x8271A31C

namespace {

// Indices into ControllerRecord::m_pButtons of the buttons that skip the screen.
const int kSkipButtons[] = { 2, 4, 12 };

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// pongLegalsContext
// ─────────────────────────────────────────────────────────────────────────────

/** pongLegalsContext::~pongLegalsContext @ 0x82310ED0 | size: 0x8C */
pongLegalsContext::~pongLegalsContext() {
    delete m_pHud;
    m_pHud = nullptr;
}

/** pongLegalsContext::OnDeactivate @ 0x82310F60 | size: 0x54 */
bool pongLegalsContext::OnDeactivate() {
    delete m_pHud;
    m_pHud = nullptr;
    return true;
}

/** pongLegalsContext::PollButtons @ 0x82311098 | size: 0x10C */
void pongLegalsContext::PollButtons() {
    if (m_bQuitSent) {
        return;
    }

    for (const ControllerRecord& controller : g_pInputDataMgr->m_records) {
        for (int button : kSkipButtons) {
            if (CheckButtonPressed(&controller.m_pButtons[button])) {
                FlashLock lock(m_pHud);
                FlashContext_SetInt(m_pHud->GetFlashContext(), "quit", 1);
                m_bQuitSent = 1;
                return;
            }
        }
    }
}

/** pongLegalsContext::OnUpdate @ 0x82310FB8 | size: 0xB4 */
void pongLegalsContext::OnUpdate() {
    if (m_pHud == nullptr) {
        return;
    }

    PollButtons();
    m_pHud->Update();

    int done = 0;
    {
        FlashLock lock(m_pHud);
        if (const FlashVariable* variable = FlashContext_FindVariable(m_pHud->GetFlashContext(), "done")) {
            done = FlashVariable_ToInt(variable);
        }
    }
    if (done > 0) {
        fsmMachine_SetNextState(g_pShell, GAME_STATE_FRONTEND);
    }
}

/** pongLegalsContext::OnDraw @ 0x82311070 | size: 0x24 */
void pongLegalsContext::OnDraw() {
    if (m_pHud != nullptr) {
        m_pHud->Draw();
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// pongLegalsState
// ─────────────────────────────────────────────────────────────────────────────

void pongLegalsState::onCreate(int) {
    ActivateContext(m_pContext);
}

void pongLegalsState::onDestroy() {
    DestroyContext(m_pContext);
}

/** pongLegalsState::GetName @ 0x82310EC0 */
const char* pongLegalsState::GetName() const {
    return "pongLegalsState";
}

/** pongLegalsState::Init @ 0x823111A8 | size: 0xD4 */
void pongLegalsState::Init() {
    m_pContext = new pongLegalsContext;
    rage_debugLog("Loading legals screen...");
    m_pContext->m_pHud = new hudLegals;
    m_pContext->m_pHud->LoadMovie();
    rage_debugLog("Legals screen loaded.");
}

/** pongLegalsState::onEnterState @ 0x82311280 | size: 0xE4 */
void pongLegalsState::onEnterState(int previousState) {
    if (previousState != GAME_STATE_LOGOS) {
        rage_debugLog("entered legals state from invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, previousState), previousState);
        return;
    }

    if (HasRenderThread() && !IsRenderThreadRunning()) {
        StartRenderThread();
    }

    m_pContext->m_bQuitSent = 0;
    if (m_pContext->m_pHud != nullptr) {
        m_pContext->m_pHud->OnEnter();
    }
    GetContextStack()->SetPending(m_pContext);
}

/** pongLegalsState::onExitState @ 0x82311368 | size: 0x74 */
void pongLegalsState::onExitState(int nextState) {
    if (nextState != GAME_STATE_FRONTEND) {
        rage_debugLog("exiting legals state to invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, nextState), nextState);
        return;
    }
    GetContextStack()->Pop();
}
