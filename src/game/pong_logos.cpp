/**
 * pong_logos.cpp — publisher and developer logos, shown first after the start
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "match/pong_states_internal.hpp"

#include "../ui/hud.hpp"
#include "ui/movies.hpp"


// ─────────────────────────────────────────────────────────────────────────────
// pongLogosContext
// ─────────────────────────────────────────────────────────────────────────────

/** pongLogosContext::OnReset @ 0x82306D48 | size: 0xC */
void pongLogosContext::OnReset() {
    m_reservedFlag = 1;
}

/** pongLogosContext::OnUpdate @ 0x82306D58 | size: 0x50 */
void pongLogosContext::OnUpdate() {
    if (!g_pMovieMgr->IsPlaying()) {
        fsmMachine_SetNextState(m_pState->m_pMachine, GAME_STATE_LEGALS);
    }
}

/** pongLogosContext::OnDraw @ 0x82306DA8 | size: 0xC */
void pongLogosContext::OnDraw() {
    g_pMovieMgr->Draw();
}

// ─────────────────────────────────────────────────────────────────────────────
// pongLogosState
// ─────────────────────────────────────────────────────────────────────────────

void pongLogosState::onCreate(void*) {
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
    rage_DebugLog("Loading logos screen...");
    m_pContext->m_pHud = new hudLogosScreen;
    rage_DebugLog("Logos screen loaded");
}

/** pongLogosState::onEnterState @ 0x82306F18 | size: 0xC0 */
void pongLogosState::onEnterState(int previousState) {
    if (previousState != GAME_STATE_BOOT) {
        rage_DebugLog("entered logos state from invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, previousState), previousState);
        return;
    }

    m_pContext->ResetToReady();
    g_pMovieMgr->Play(MOVIE_LOGO, false, false, 0.0f);
    g_pMovieMgr->Update();
    g_pShell->m_bClearColor = 1;
    GetContextManager()->RequestPush(m_pContext);
}

/** pongLogosState::onExitState @ 0x82306FD8 | size: 0x94 */
void pongLogosState::onExitState(int nextState) {
    if (nextState != GAME_STATE_LEGALS) {
        rage_DebugLog("exiting logos state to invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, nextState), nextState);
        return;
    }
    g_pMovieMgr->Play(MOVIE_NONE, false, false, 0.0f);
    GetContextManager()->Pop();
}
