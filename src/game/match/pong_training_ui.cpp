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

extern int g_trainingPopUpVersion;              // @ 0x82606538  "TrainingPopUp" in versions.xml
extern ControllerRecords* g_pInputDataMgr;      // @ 0x8271A31C
extern void* g_pGameLogic;                      // @ 0x8260639C  the logic of the match, here a gmLogicSwingPractice

// ─────────────────────────────────────────────────────────────────────────────
// pongTrainingUIContext
// ─────────────────────────────────────────────────────────────────────────────

/** pongTrainingUIContext::~pongTrainingUIContext @ 0x82307080 | size: 0xA0 */
pongTrainingUIContext::~pongTrainingUIContext() {
    delete m_pHud;
    m_pHud = nullptr;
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
            fsmMachine_SetNextState(g_pShell, GAME_STATE_GAME);
        }
    }
}

/** pongTrainingUIContext::OnDraw @ 0x823072E0 | size: 0x40 */
void pongTrainingUIContext::OnDraw() {
    if (g_pShell->m_currentState == GAME_STATE_TRAINING_UI && !g_pGameData->m_bQuitRequested) {
        m_pHud->Draw();
    }
}

/** pongTrainingUIContext::OnMessage @ 0x82307320 | size: 0x100 */
void pongTrainingUIContext::OnMessage(const pongMessage* message) {
    int controller;
    switch (message->m_id) {
    case msgTraining::kHigherRank:
        m_isSaveRequested = true;
        break;
    case msgUI::kUnlocksChanged:
        Message_ReadArguments(message, "i", &controller);
        if (controller == g_pInputDataMgr->m_activeIndex) {
            m_pHud->m_isListOutdated = true;
        }
        break;
    case msgUI::kGamerPictureUnlocked:
        Message_ReadArguments(message, "i", &controller);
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
    rage_debugLog("Loading Traing Mode UI...");
    m_pHud = new hudTrainingPopUp;
    m_pHud->Load(g_trainingPopUpVersion + 50);
    m_pHud->Advance(g_timeManager.m_realFrameTime);
    {
        FlashLock lock(m_pHud);
        m_pHud->ReadStates();
        m_pHud->LoadTexts();
    }
    m_pHud->m_sortKey = 4.0f;
    rage_debugLog("Training Mode UI loaded.");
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
    DestroyContext(m_pContext);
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
        SendContextMessage(msgGame::kEnterTrainingUIState, kMessageTargetsUi, 0, 0);
        static_cast<TrainingLogic*>(g_pGameLogic)->Update();
        break;
    case GAME_STATE_DIALOG:
        break;
    default:
        rage_debugLog("entered training mode UI state from invalid state '%s' (%d)",
                      fsmMachine_GetStateName(m_pMachine, previousState), previousState);
        break;
    }
}

/** pongTrainingUIState::onExitState @ 0x82307728 | size: 0xB8 */
void pongTrainingUIState::onExitState(int nextState) {
    m_pContext->m_pHud->m_bReportButtons = 0;
    switch (nextState) {
    case GAME_STATE_GAME:
        SendContextMessage(msgGame::kExitTrainingUIState, kMessageTargetsUi, 0, 0);
        --g_pShell->m_nPendingUpdates;
        GetContextManager()->Pop();
        break;
    case GAME_STATE_DIALOG:
        break;
    default:
        rage_debugLog("exiting training mode UI state to invalid state '%s' (%d)",
                      fsmMachine_GetStateName(m_pMachine, nextState), nextState);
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
