/**
 * pong_logos.cpp — publisher and developer logos, shown first after the start
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "match/pong_states_internal.hpp"

#include "../ui/hud.hpp"

extern uint8_t pg_60D8_g(void* uiContext);              // @ 0x823060D8  0 once the logos are over
extern "C" void grcDevice_beginScene(void* pDevice);        // @ 0x82305E78
extern "C" void FadePageGroupOut(void* uiContext, float unkF1, int unk1, int unk2, int unk3);   // @ 0x823061E8

// ─────────────────────────────────────────────────────────────────────────────
// pongLogosContext
// ─────────────────────────────────────────────────────────────────────────────

/** pongLogosContext::OnReset @ 0x82306D48 | size: 0xC */
void pongLogosContext::OnReset() {
    m_unk1C = 1;
}

/** pongLogosContext::OnUpdate @ 0x82306D58 | size: 0x50 */
void pongLogosContext::OnUpdate() {
    if (!pg_60D8_g(g_ui_context)) {
        fsmMachine_SetNextState(m_pState->m_pMachine, GAME_STATE_LEGALS);
    }
}

/** pongLogosContext::OnDraw @ 0x82306DA8 | size: 0xC */
void pongLogosContext::OnDraw() {
    DismissPageGroup(g_ui_context);
}

// ─────────────────────────────────────────────────────────────────────────────
// pongLogosState
// ─────────────────────────────────────────────────────────────────────────────

void pongLogosState::onCreate(int) {
    ActivateContext(m_pContext);
}

void pongLogosState::onDestroy() {
    DestroyContext(m_pContext);
}

/** pongLogosState::GetName @ 0x82306D38 | size: 0xC */
const char* pongLogosState::GetName() const {
    return "pongLogosState";
}

/** pongLogosState::Init @ 0x82306DB8 | size: 0xEC */
void pongLogosState::Init() {
    m_pContext = new pongLogosContext(this);
    rage_debugLog("Loading logos screen...");
    m_pContext->m_pHud = new hudLogosScreen;
    rage_debugLog("Logos screen loaded");
}

/** pongLogosState::onEnterState @ 0x82306F18 | size: 0xC0 */
void pongLogosState::onEnterState(int previousState) {
    if (previousState != GAME_STATE_BOOT) {
        rage_debugLog("entered logos state from invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, previousState), previousState);
        return;
    }

    m_pContext->ResetToReady();
    FadePageGroupOut(g_ui_context, 0.0f, 0, 0, 0);
    grcDevice_beginScene(g_ui_context);
    g_pShell->m_bClearColor = 1;
    GetContextManager()->RequestPush(m_pContext);
}

/** pongLogosState::onExitState @ 0x82306FD8 | size: 0x94 */
void pongLogosState::onExitState(int nextState) {
    if (nextState != GAME_STATE_LEGALS) {
        rage_debugLog("exiting logos state to invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, nextState), nextState);
        return;
    }
    FadePageGroupOut(g_ui_context, 0.0f, -1, 0, 0);
    GetContextManager()->Pop();
}
