/**
 * attract_state.cpp — attract screen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Shown after the logos until a button is pressed.
 */

#include "game/char_view.hpp"

#include "char_view_internal.hpp"

extern uint8_t pg_60D8_g(void* uiContext);  // @ 0x823060D8  0 once the logos are over

namespace {

constexpr int kMessageAttractEntered = 0x807;
constexpr int kMessageAttractLeft = 0x808;

// Buttons that end the attract screen, as indices into ControllerRecord::m_pButtons.
constexpr int kButtonAccept = 2;
constexpr int kButtonBack = 4;
constexpr int kButtonStart = 12;

bool IsAnyControllerPressed() {
    bool isPressed = false;
    for (const ControllerRecord& record : g_pInputDataMgr->m_records) {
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
    if (pg_60D8_g(g_ui_context) && !m_isButtonPressed) {
        if (IsAnyControllerPressed()) {
            m_isButtonPressed = 1;
        }
        return;
    }

    fsmMachine_SetNextState(m_pOwner->m_pMachine, GAME_STATE_FRONTEND);
    if (m_isButtonPressed) {
        StartTransition(pongScrnTransitionMgr::TRANSITION_FREEZE_AND_CROSS_FADE, true);
    } else {
        StartTransition(pongScrnTransitionMgr::TRANSITION_FADE_IN, false);
    }
}

/** pongAttractContext::OnDraw @ 0x82305790 | size: 0x54 */
void pongAttractContext::OnDraw() {
    if (!IsScreenBlocked()) {
        DismissPageGroup(g_ui_context);
    }
}

/** pongAttractContext::OnMessage @ 0x82309FD0 | size: 0x2C, shared with the credits */
void pongAttractContext::OnMessage(const pongMessage* message) {
    if (message->m_id == kMessageCloseMenus) {
        m_isButtonPressed = 1;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// pongAttractState
// ─────────────────────────────────────────────────────────────────────────────

/** pongAttractState::onCreate @ 0x823057E8 | size: 0x18, shared with the other screens */
void pongAttractState::onCreate(int) {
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
    RegisterMessageSink(m_pContext);
}

/** pongAttractState::onEnterState @ 0x823058E0 | size: 0xC8 */
void pongAttractState::onEnterState(int previousState) {
    SendContextMessage(kMessageAttractEntered, kMessageTargetsUi, 0, 0);

    switch (previousState) {
    case GAME_STATE_FRONTEND:
        GetContextManager()->RequestPush(m_pContext);
        FadePageGroupOut(g_ui_context, 0.0f, 1, 0, 0);
        m_pContext->m_isButtonPressed = 0;
        break;
    case GAME_STATE_GAME:
    case GAME_STATE_DIALOG:
        break;
    default:
        rage_debugLog("entered attract state from invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, previousState), previousState);
        break;
    }
}

/** pongAttractState::onExitState @ 0x823059A8 | size: 0xB4 */
void pongAttractState::onExitState(int nextState) {
    SendContextMessage(kMessageAttractLeft, kMessageTargetsUi, 0, 0);

    switch (nextState) {
    case GAME_STATE_FRONTEND:
        GetContextManager()->RequestPop();
        FadePageGroupOut(g_ui_context, 0.0f, -1, 0, 0);
        break;
    case GAME_STATE_LOADING:
    case GAME_STATE_DIALOG:
        break;
    default:
        rage_debugLog("exiting attract state to invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, nextState), nextState);
        break;
    }
}
