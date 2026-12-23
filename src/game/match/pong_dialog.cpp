/**
 * pong_dialog.cpp — dialog box screen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The dialog can open on top of most other screens and goes back to the one it
 * covered. The box itself is hudDialog.
 */

#include "pong_states_internal.hpp"

#include "../../ui/hud.hpp"

extern int g_dialogMenuVersion;             // @ 0x82606514  "DialogMenu" in versions.xml
extern hudDialog* g_pHudDialog;             // @ 0x82606628

namespace {

enum DialogMessage : uint16_t {
    MESSAGE_USER_SIGNED_IN = 0x200E,  // these two carry a controller
    MESSAGE_USER_SIGNED_OUT = 0x200F,
    MESSAGE_JOIN_FROM_HUD_REQUESTED = 0x2019,
    MESSAGE_USER_SIGNED_OFFLINE = 0x201B,  // carries a controller
    MESSAGE_TERMINATE_ALL_DIALOGS = 0x201C,
    MESSAGE_TERMINATE_DIALOG = 0x201D,  // carries type and dialog id
};

// Dialogs that message 0x201B leaves open.
enum {
    DIALOG_ID_A0 = 0xA0,
    DIALOG_ID_B9 = 0xB9,
};

bool CanDialogCover(int state) {
    return (state >= GAME_STATE_ATTRACT && state <= GAME_STATE_CREDITS) || state == GAME_STATE_TRAINING_UI;
}

// gameLoop +0x1ED, set while a dialog is open.
uint8_t& IsDialogOpen() {
    return g_pShell->m_bDialogOpen;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// pongDialogContext
// ─────────────────────────────────────────────────────────────────────────────

/** pongDialogContext::~pongDialogContext @ 0x8230C7A0. The dialog object is not freed. */
pongDialogContext::~pongDialogContext() {
    m_pHud = nullptr;
}

/** pongDialogContext::OnActivate @ 0x82308A70 | size: 0x60 */
bool pongDialogContext::OnActivate() {
    RegisterMessageSink(this);
    return true;
}

/** pongDialogContext::OnDeactivate @ 0x82309E00 | size: 0x14 */
bool pongDialogContext::OnDeactivate() {
    m_pHud = nullptr;
    return true;
}

/** pongDialogContext::LoadMovie @ 0x8230C808 | size: 0xA0 */
void pongDialogContext::LoadMovie() {
    rage_debugLog("Loading dialog box...");
    m_pHud = new hudDialog;
    m_pHud->Load(g_dialogMenuVersion + 50);
    g_pHudDialog = m_pHud;
    rage_debugLog("Dialog box loaded.");
}

/** pongDialogContext::OnUpdate @ 0x8230C8A8 | size: 0x6C */
void pongDialogContext::OnUpdate() {
    if (m_pHud != nullptr) {
        m_pHud->Update();
        if (m_pHud->PollFinished()) {
            fsmMachine_SetNextState(g_pShell, m_returnState);
        }
    }
}

/** pongDialogContext::OnDraw @ 0x8230C918 | size: 0x90 */
void pongDialogContext::OnDraw() {
    if (m_pHud != nullptr && !m_bSkipDraw) {
        m_pHud->Draw();
    }
    m_bSkipDraw = 0;
}

/** pongDialogContext::OnMessage @ 0x8230C9A8 | size: 0x274 */
void pongDialogContext::OnMessage(const pongMessage* message) {
    bool close = false;
    int32_t controller;

    switch (message->m_id) {
    case MESSAGE_USER_SIGNED_IN:
    case MESSAGE_USER_SIGNED_OUT:
        Message_ReadArguments(message, "i", &controller);
        if (m_pHud != nullptr && m_pHud->m_page.m_controller == controller) {
            const int type = m_pHud->m_page.m_type;
            close = type == 1 || type == 3 || type == 5 || type == 8;
        }
        break;

    case MESSAGE_JOIN_FROM_HUD_REQUESTED:
        close = m_pHud != nullptr && m_pHud->m_page.m_type != DIALOG_TYPE_JOIN;
        break;

    case MESSAGE_USER_SIGNED_OFFLINE:
        Message_ReadArguments(message, "i", &controller);
        if (m_pHud != nullptr && m_pHud->m_page.m_controller == controller) {
            const int dialogId = m_pHud->m_page.m_dialogId;
            const int type = m_pHud->m_page.m_type;
            close = dialogId != DIALOG_ID_A0 && dialogId != DIALOG_ID_B9 && (type == 6 || type == DIALOG_TYPE_JOIN);
        }
        break;

    case MESSAGE_TERMINATE_ALL_DIALOGS:
        close = m_pHud != nullptr;
        break;

    case MESSAGE_TERMINATE_DIALOG:
        if (m_pHud != nullptr) {
            int32_t type;
            int32_t dialogId;
            Message_ReadArguments(message, "ii", &type, &dialogId);
            close = m_pHud->m_page.m_type == type && m_pHud->m_page.m_dialogId == dialogId;
        }
        break;
    }

    if (close) {
        m_pHud->m_page.m_timeLeft = 0.0f;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// pongDialogState
// ─────────────────────────────────────────────────────────────────────────────

/** pongDialogState::~pongDialogState @ 0x8230CC20 */
pongDialogState::~pongDialogState() {
    DestroyContext(m_pContext);
}

/** pongDialogState::onCreate @ 0x8230CC88 | size: 0x18 */
void pongDialogState::onCreate(int) {
    ActivateContext(m_pContext);
}

/** pongDialogState::onDestroy @ 0x8230CD60 | size: 0x6C */
void pongDialogState::onDestroy() {
    DestroyContext(m_pContext);
}

/** pongDialogState::GetName @ 0x8230C790 */
const char* pongDialogState::GetName() const {
    return "pongDialogState";
}

/** pongDialogState::Init @ 0x8230CCA0 | size: 0xBC */
void pongDialogState::Init() {
    m_pContext = new pongDialogContext;
    m_pContext->LoadMovie();
}

/** pongDialogState::onEnterState @ 0x8230CDD0 | size: 0xFC */
void pongDialogState::onEnterState(int previousState) {
    SendContextMessage(MESSAGE_DIALOG_ENTERED, kMessageTargetsUi, 0, 0);

    m_bWasDialogOpen = IsDialogOpen();
    if (!m_bWasDialogOpen) {
        IsDialogOpen() = 1;
    }
    if (m_pContext != nullptr) {
        m_pContext->m_returnState = previousState;
    }

    if (!CanDialogCover(previousState)) {
        rage_debugLog("Entering dialog state from invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, previousState), previousState);
        return;
    }

    GetContextManager()->Push(m_pContext);
    if (!m_bWasDialogOpen) {
        if (m_pContext->m_pHud != nullptr) {
            m_pContext->m_pHud->OnEnter();
        }
        m_pContext->m_bSkipDraw = 1;
    }
}

/** pongDialogState::onExitState @ 0x8230CED0 | size: 0xB4 */
void pongDialogState::onExitState(int nextState) {
    SendContextMessage(MESSAGE_DIALOG_LEFT, kMessageTargetsUi, 0, 0);

    if (!m_bWasDialogOpen) {
        IsDialogOpen() = 0;
    }

    if (!CanDialogCover(nextState)) {
        rage_debugLog("Exiting dialog state to invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, nextState), nextState);
        return;
    }
    GetContextManager()->Pop();
}
