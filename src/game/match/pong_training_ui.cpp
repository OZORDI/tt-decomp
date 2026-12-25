/**
 * pong_training_ui.cpp — the menu between the drills of the training mode
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_training_ui.hpp"

#include "game/data/gd_game_data.hpp"
#include "game/pong_controls.hpp"
#include "game/misc/pong_save_file.hpp"
#include "pong_message_ids.hpp"
#include "pong_overlays.hpp"
#include "pong_states_internal.hpp"
#include "ui/hud_internal.hpp"
#include "ui/hud_training_popup.hpp"
#include "game/match/event_targets.hpp"
#include "game/match/gm_logic.hpp"
#include "game/match/pong_message.hpp"
#include "game/misc/asset_versions.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/pong_shell.hpp"
#include "rage/time_manager.hpp"


// ─────────────────────────────────────────────────────────────────────────────
// pongTrainingUIContext
// ─────────────────────────────────────────────────────────────────────────────

/** pongTrainingUIContext::~pongTrainingUIContext @ 0x82307080 | size: 0xA0 */
pongTrainingUIContext::~pongTrainingUIContext() {
    delete m_pHud;
}

/** pongTrainingUIContext::OnActivate @ 0x82307120 | size: 0x60 */
bool pongTrainingUIContext::OnActivate() {
    RegisterMessageSink(this, 0x410);
    return true;
}

/** pongTrainingUIContext::OnDeactivate @ 0x82307180 | size: 0x34 */
bool pongTrainingUIContext::OnDeactivate() {
    UnregisterMessageSink(this);
    return true;
}

/** pongTrainingUIContext::OnUpdate @ 0x823071B8 | size: 0x128 */
void pongTrainingUIContext::OnUpdate() {
    if (m_isSaveRequested) {
        m_isSaveRequested = false;
        g_pSaveFile->SetRequest(g_pInputDataMgr->m_activeIndex, pongSaveFile::REQUEST_SAVE_IF_LOADED);
        m_isSaving = true;
    }
    if (m_isSaving && !g_pSaveFile->HasWork()) {
        {
            FlashLock lock(m_pHud);
            m_pHud->GetFlashContext()->SetInt("SAVING", 0);
        }
        m_isSaving = false;
    }
    if (g_pShell->m_currentState == GAME_STATE_TRAINING_UI) {
        m_pHud->Update();
        if (m_pHud->m_isFinished) {
            if (g_pControllerContext->IsOverlayVisible()) {
                g_pControllerContext->Hide();
            }
            g_pShell->SetNextState(GAME_STATE_GAME);
        }
    }
}

/** pongTrainingUIContext::OnDraw @ 0x823072E0 | size: 0x40 */
void pongTrainingUIContext::OnDraw() {
    if (g_pShell->m_currentState == GAME_STATE_TRAINING_UI && !g_pGameData->m_bQuitRequested) {
        m_pHud->Draw();
    }
}

/** pongTrainingUIContext::Process @ 0x82307320 | size: 0x100 */
void pongTrainingUIContext::Process(const pongMessage* message) {
    int controller;
    switch (message->m_id) {
    case msgTraining::kHigherRank:
        m_isSaveRequested = true;
        break;
    case msgUI::kUnlocksChanged:
        message->ReadArguments("i", &controller);
        if (controller == g_pInputDataMgr->m_activeIndex) {
            m_pHud->m_isListOutdated = true;
        }
        break;
    case msgUI::kGamerPictureUnlocked:
        message->ReadArguments("i", &controller);
        if (controller == g_pInputDataMgr->m_activeIndex) {
            m_pHud->m_isPictureUnlocked = true;
        }
        break;
    default:
        break;
    }
}

/** pongTrainingUIContext::LoadMovie @ 0x82307420 | size: 0x100 */
void pongTrainingUIContext::LoadMovie() {
    rage_DebugLog("Loading Traing Mode UI...");
    m_pHud = new hudTrainingPopUp;
    m_pHud->Load(g_trainingPopUpVersion + 50);
    m_pHud->Advance(g_timeManager.m_realFrameTime);
    {
        FlashLock lock(m_pHud);
        m_pHud->ReadStates();
        m_pHud->LoadTexts();
    }
    m_pHud->m_sortKey = 4.0f;
    rage_DebugLog("Training Mode UI loaded.");
}

// ─────────────────────────────────────────────────────────────────────────────
// pongTrainingUIState
// ─────────────────────────────────────────────────────────────────────────────

void pongTrainingUIState::onCreate(void* argument) {
    (void)argument;
    ActivateContext(m_pContext);
}

/** pongTrainingUIState::onDestroy @ 0x823075A8 | size: 0x7C */
void pongTrainingUIState::onDestroy() {
    m_pContext->Deactivate();
    delete m_pContext;
    m_pContext = nullptr;
}

/** pongTrainingUIState::onEnterState @ 0x82307628 | size: 0x100 */
void pongTrainingUIState::onEnterState(int previousState) {
    m_pContext->m_pHud->m_bReportButtons = 1;
    switch (previousState) {
    case GAME_STATE_GAME:
        ++g_pShell->m_nPendingUpdates;
        m_pContext->m_pHud->OnEnter();
        m_pContext->m_isSaving = false;
        GetContextManager()->Push(m_pContext);
        PostGameMessage(msgGame::kEnterTrainingUIState, kEventSendNow, 0, nullptr);
        g_pGameLogic->Update();
        break;
    case GAME_STATE_DIALOG:
        break;
    default:
        rage_DebugLog("entered training mode UI state from invalid state '%s' (%d)",
                      m_pMachine->GetStateName(previousState), previousState);
        break;
    }
}

/** pongTrainingUIState::onExitState @ 0x82307728 | size: 0xB8 */
void pongTrainingUIState::onExitState(int nextState) {
    m_pContext->m_pHud->m_bReportButtons = 0;
    switch (nextState) {
    case GAME_STATE_GAME:
        PostGameMessage(msgGame::kExitTrainingUIState, kEventSendNow, 0, nullptr);
        --g_pShell->m_nPendingUpdates;
        GetContextManager()->Pop();
        break;
    case GAME_STATE_DIALOG:
        break;
    default:
        rage_DebugLog("exiting training mode UI state to invalid state '%s' (%d)",
                      m_pMachine->GetStateName(nextState), nextState);
        break;
    }
}

/** pongTrainingUIState::GetName @ 0x82307070 | size: 0xC */
const char* pongTrainingUIState::GetName() const {
    return "pongTrainingUIState";
}

/** pongTrainingUIState::Init @ 0x823077E0 | size: 0xC0 */
void pongTrainingUIState::Init() {
    m_pContext = new pongTrainingUIContext(this);
    m_pContext->LoadMovie();
}
