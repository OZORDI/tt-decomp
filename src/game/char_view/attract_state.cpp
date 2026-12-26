/**
 * attract_state.cpp — attract screen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Shown after the logos until a button is pressed.
 */

#include "game/char_view.hpp"

#include "char_view_internal.hpp"
#include "ui/movies.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/match/event_targets.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/pong_controls.hpp"


namespace {


// Buttons that end the attract screen, as indices into gdInputData::m_pButtons.
constexpr int kButtonAccept = 2;
constexpr int kButtonBack = 4;
constexpr int kButtonStart = 12;

bool IsAnyControllerPressed() {
    bool isPressed = false;
    for (const gdInputData& record : g_pInputDataMgr->m_records) {
        ButtonState* buttons = record.m_pButtons;
        if (CheckButtonPressed(&buttons[kButtonAccept]) || CheckButtonPressed(&buttons[kButtonBack]) ||
            CheckButtonPressed(&buttons[kButtonStart])) {
            isPressed = true;
        }
    }
    return isPressed;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// pongAttractContext
// ─────────────────────────────────────────────────────────────────────────────

/**
 * pongAttractContext::OnUpdate @ 0x82305600 | size: 0x190
 *
 * Goes to the front end once the title movie is over or a button was pressed.
 * The press is noticed in one frame and acted on in the next.
 */
void pongAttractContext::OnUpdate() {
    if (IsScreenBlocked()) {
        return;
    }
    if (g_pMovieMgr->IsPlaying() && !m_isButtonPressed) {
        if (IsAnyControllerPressed()) {
            m_isButtonPressed = 1;
        }
        return;
    }

    m_pOwner->m_pMachine->SetNextState(GAME_STATE_FRONTEND);
    if (m_isButtonPressed) {
        StartTransition(pongScrnTransitionMgr::TRANSITION_FREEZE_AND_CROSS_FADE, true);
    } else {
        StartTransition(pongScrnTransitionMgr::TRANSITION_FADE_IN, false);
    }
}

/** pongAttractContext::OnDraw @ 0x82305790 | size: 0x54 */
void pongAttractContext::OnDraw() {
    if (!IsScreenBlocked()) {
        g_pMovieMgr->Draw();
    }
}

/** pongAttractContext::Process @ 0x82309FD0 | size: 0x2C, shared with the credits */
void pongAttractContext::Process(const pongMessage* message) {
    if (message->m_id == msgUI::kJoinFromHudRequested) {
        m_isButtonPressed = 1;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// pongAttractState
// ─────────────────────────────────────────────────────────────────────────────

/** pongAttractState::onCreate @ 0x823057E8 | size: 0x18, shared with the other screens */
void pongAttractState::onCreate(void*) {
    ActivateContext(m_pContext);
}

/** pongAttractState::onDestroy @ 0x82306EA8 | size: 0x6C, shared with the other screens */
void pongAttractState::onDestroy() {
    DestroyContext(m_pContext);
}

/** pongAttractState::GetName @ 0x82305A60 */
const char* pongAttractState::GetName() const {
    return "pongAttractState";
}

/** pongAttractState::Init @ 0x82305800 | size: 0xE0 */
void pongAttractState::Init() {
    m_pContext = new pongAttractContext(this);
}

/** pongAttractState::onEnterState @ 0x823058E0 | size: 0xC8 */
void pongAttractState::onEnterState(int previousState) {
    PostGameMessage(msgGame::kEnterAttractState, kEventSendNow, 0, nullptr);

    switch (previousState) {
    case GAME_STATE_FRONTEND:
        GetContextManager()->RequestPush(m_pContext);
        g_pMovieMgr->Play(MOVIE_ATTRACT, false, false, 0.0f);
        m_pContext->m_isButtonPressed = 0;
        break;
    case GAME_STATE_GAME:
    case GAME_STATE_DIALOG:
        break;
    default:
        rage_DebugLog("entered attract state from invalid state %s (%d)",
                      m_pMachine->GetStateName(previousState), previousState);
        break;
    }
}

/** pongAttractState::onExitState @ 0x823059A8 | size: 0xB4 */
void pongAttractState::onExitState(int nextState) {
    PostGameMessage(msgGame::kExitAttractState, kEventSendNow, 0, nullptr);

    switch (nextState) {
    case GAME_STATE_FRONTEND:
        GetContextManager()->RequestPop();
        g_pMovieMgr->Play(MOVIE_NONE, false, false, 0.0f);
        break;
    case GAME_STATE_LOADING:
    case GAME_STATE_DIALOG:
        break;
    default:
        rage_DebugLog("exiting attract state to invalid state %s (%d)",
                      m_pMachine->GetStateName(nextState), nextState);
        break;
    }
}
