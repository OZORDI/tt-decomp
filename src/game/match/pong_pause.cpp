/**
 * pong_pause.cpp — screen of a paused match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The menu itself is hudPause.
 */

#include "pong_pause.hpp"

#include "../../ui/hud_internal.hpp"
#include "../../ui/hud_pause.hpp"
#include "../data/gd_game_data.hpp"
#include "../data/gd_options_data.hpp"
#include "../data/gd_unlock_mgr.hpp"
#include "../pong_controls.hpp"
#include "pong_overlays.hpp"
#include "pong_states_internal.hpp"
#include "game/misc/pong_save_file.hpp"

extern int g_pauseMenuVersion;                  // @ 0x82606510  "PauseMenu" in versions.xml
extern int32_t g_pausingPlayer;                 // @ 0x825C478C

extern void PostGameMessage(int messageId, int targets, int count, void* arguments);    // @ 0x8225E6E0

namespace {

enum Message : uint16_t {
    MESSAGE_PAUSE_GAME = 0x819,
    MESSAGE_RESUME_GAME = 0x81A,
    MESSAGE_VIBRATION_CHANGED_IN_HUD = 0x2014,      // carries a controller
    MESSAGE_VIBRATION_CHANGED_IN_GAME = 0x2015,     // the same
};
const int kMessageTargetsData = 0x80;

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// pongPauseContext
// ─────────────────────────────────────────────────────────────────────────────

/** pongPauseContext::~pongPauseContext @ 0x82308A08 | size: 0x68. The menu is not freed. */
pongPauseContext::~pongPauseContext() {
    m_pHud = nullptr;
}

/** pongPauseContext::OnActivate @ 0x82308A70. The same function as pongDialogContext's. */
bool pongPauseContext::OnActivate() {
    RegisterMessageSink(this);
    return true;
}

/** pongPauseContext::OnDeactivate @ 0x82309E00. The same function as pongDialogContext's. */
bool pongPauseContext::OnDeactivate() {
    m_pHud = nullptr;
    return true;
}

/** pongPauseContext::LoadMovie @ 0x82308AD0 | size: 0x98 */
void pongPauseContext::LoadMovie() {
    rage_debugLog("Loading pause menu...");
    m_pHud = new hudPause;
    m_pHud->Load(g_pauseMenuVersion + 50);
    rage_debugLog("Pause menu loaded.");
}

void pongPauseContext::SaveUnlocks() {
    for (int i = 0; i < g_pGameData->m_playerCount; ++i) {
        if (g_pGameData->m_controlModes[i] == gdGameData::CONTROL_HUMAN) {
            const int controller = g_pInputDataMgr->m_playerControllers[i];
            g_pSaveFile->SetRequest(controller, g_pUnlockMgr->GetUpdateCount(controller) > 0
                                                    ? pongSaveFile::REQUEST_SAVE
                                                    : pongSaveFile::REQUEST_SAVE_IF_LOADED);
        }
    }
}

/** pongPauseContext::OnUpdate @ 0x82308B68 | size: 0x1B8 */
void pongPauseContext::OnUpdate() {
    if (m_pHud == nullptr || g_pShell->m_currentState != GAME_STATE_PAUSE) {
        return;
    }
    SaveChangedOptions();
    if (!m_bDone) {
        m_pHud->Update();
        m_bDone = m_pHud->m_bDone;
        if (m_bDone && g_pGameData->m_bQuitRequested && !g_pGameData->IsOnlineMatch() &&
            !g_pGameData->IsTraining()) {
            SaveUnlocks();
        }
    }
    if (m_bDone && !g_pSaveFile->HasWork() && !g_pShellContext->IsOverlayVisible()) {
        m_pHud->Leave();
        fsmMachine_SetNextState(g_pShell, GAME_STATE_GAME);
    }
}

/** pongPauseContext::SaveChangedOptions @ 0x82308D58 | size: 0x180 */
void pongPauseContext::SaveChangedOptions() {
    if (m_pHud->m_page != hudPause::PAGE_MAIN || m_pHud->m_previousPage != hudPause::PAGE_OPTIONS) {
        return;
    }
    int controller = m_pHud->GetController();
    const gdProfileOptionsValues& profile = g_pOptionsData->m_profiles[controller];
    if (!g_pGameData->IsOnlineMatch()) {
        if (m_pHud->HaveOptionsChanged()) {
            g_pSaveFile->SetRequest(pongSaveFile::SLOT_SETTINGS, pongSaveFile::REQUEST_SAVE);
        }
        if (m_pHud->m_controllerConfig != profile.m_controllerConfig ||
            m_pHud->m_gameSelection[hudPause::OPTION_AUTO_FOCUS] != profile.m_bAutoFocus) {
            g_pSaveFile->SetRequest(controller, pongSaveFile::REQUEST_SAVE_IF_LOADED);
        }
    }
    if (m_pHud->m_gameSelection[hudPause::OPTION_VIBRATION] != profile.m_bVibration) {
        PostGameMessage(MESSAGE_VIBRATION_CHANGED_IN_GAME, kMessageTargetsData, 1, &controller);
    }
}

/** pongPauseContext::OnDraw @ 0x82308D20 | size: 0x38 */
void pongPauseContext::OnDraw() {
    if (m_pHud != nullptr && g_pShell->m_currentState == GAME_STATE_PAUSE) {
        m_pHud->Draw();
    }
}

/** pongPauseContext::OnMessage @ 0x82308ED8 | size: 0x110 */
void pongPauseContext::OnMessage(const pongMessage* message) {
    if (!IsVisible() || message->m_id != MESSAGE_VIBRATION_CHANGED_IN_HUD) {
        return;
    }
    int controller = 0;
    Message_ReadArguments(message, "i", &controller);
    int32_t& vibration = m_pHud->m_gameSelection[hudPause::OPTION_VIBRATION];
    vibration = g_pOptionsData->m_profiles[controller].m_bVibration;

    FlashLock lock(m_pHud);
    m_pHud->GetFlashContext()->SetArrayElement("gameSelection", hudPause::OPTION_VIBRATION,
                                               rage::swfVALUE(vibration));
}

// ─────────────────────────────────────────────────────────────────────────────
// pongPauseState
// ─────────────────────────────────────────────────────────────────────────────

/** pongPauseState::~pongPauseState @ 0x82308FE8 | size: 0x68 */
pongPauseState::~pongPauseState() {
    DestroyContext(m_pContext);
}

/** pongPauseState::GetName @ 0x823089F8 | size: 0xC */
const char* pongPauseState::GetName() const {
    return "pongPauseState";
}

/** pongPauseState::onCreate @ 0x823057E8. The same function as in the other states. */
void pongPauseState::onCreate(void* /*argument*/) {
    ActivateContext(m_pContext);
}

/** pongPauseState::onDestroy @ 0x82306EA8. The same function as in the other states. */
void pongPauseState::onDestroy() {
    DestroyContext(m_pContext);
}

/** pongPauseState::Init @ 0x82309050 | size: 0xB8 */
void pongPauseState::Init() {
    m_pContext = new pongPauseContext;
    m_pContext->LoadMovie();
}

/** pongPauseState::onEnterState @ 0x82309108 | size: 0x148 */
void pongPauseState::onEnterState(int previousState) {
    g_pShell->m_bClear3 = 1;
    if (m_pContext->m_pHud != nullptr) {
        m_pContext->m_pHud->m_bReportButtons = 1;
    }

    if (previousState == GAME_STATE_DIALOG) {
        return;
    }
    if (previousState != GAME_STATE_GAME) {
        rage_debugLog("Entering pause state from invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, previousState), previousState);
        return;
    }

    if (!m_bPaused) {
        if (!g_pGameData->IsOnlineMatch()) {
            ++g_pShell->m_nPendingUpdates;
        } else {
            ++g_pScreenCaptureMgr->m_onlinePauseCount;
        }
        PostGameMessage(MESSAGE_PAUSE_GAME, kMessageTargetsUi, 0, nullptr);
        m_bPaused = true;
    }
    GetContextManager()->Push(m_pContext);
    if (m_pContext->m_pHud != nullptr) {
        m_pContext->m_pHud->m_player = g_pausingPlayer;
        m_pContext->m_pHud->OnEnter();
        m_pContext->m_bDone = false;
    }
}

/** pongPauseState::onExitState @ 0x82309250 | size: 0x100 */
void pongPauseState::onExitState(int nextState) {
    if (m_pContext->m_pHud != nullptr) {
        m_pContext->m_pHud->m_bReportButtons = 0;
    }

    if (nextState == GAME_STATE_DIALOG) {
        return;
    }
    if (nextState != GAME_STATE_GAME) {
        rage_debugLog("Exiting pause state to invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, nextState), nextState);
        return;
    }

    if (m_bPaused) {
        if (!g_pGameData->IsOnlineMatch()) {
            --g_pShell->m_nPendingUpdates;
        } else if (g_pScreenCaptureMgr->m_onlinePauseCount > 0) {
            --g_pScreenCaptureMgr->m_onlinePauseCount;
        }
        PostGameMessage(MESSAGE_RESUME_GAME, kMessageTargetsUi, 0, nullptr);
        m_bPaused = false;
    }
    GetContextManager()->Pop();
    g_pShell->m_bClear3 = 0;
}
