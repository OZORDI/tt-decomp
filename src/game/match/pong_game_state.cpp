/**
 * pong_game_state.cpp — getting into a match and out of it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_game_context.hpp"

#include "pong_overlays.hpp"
#include "pong_message_ids.hpp"
#include "pong_states_internal.hpp"
#include "render_thread.hpp"
#include "game/audio/pong_audio_manager.hpp"
#include "game/camera/replay_data.hpp"
#include "game/cutscene/cutscene_manager.hpp"
#include "game/data/gd_ai_data_mgr.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_unlock_mgr.hpp"
#include "game/data/gd_vibration_data.hpp"
#include "game/misc/pong_save_file.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_state_machine.hpp"
#include "game/pong_controls.hpp"
#include "game/pong_post_effects.hpp"
#include "rage/sys_param.hpp"
#include "rage/time_manager.hpp"
#include "scene/sg_scene_graph.hpp"
#include "ui/hud_match.hpp"
#include "ui/hud_training.hpp"

extern gdaiDataMgr* g_pAIDataMgr;           // @ 0x8271A330
extern ControllerRecords* g_pInputDataMgr;  // @ 0x8271A31C
extern "C" int32_t lbl_825C9A2C;            // @ 0x825C9A2C  a gameLogicType
extern void* lbl_8260639C;                  // @ 0x8260639C  the logic of the match, see GameLogic
extern void* g_pReplayMgr;                  // @ 0x8271A2EC  replayData
extern void* g_pAudioManager;               // @ 0x82606410  pongAudioManager
extern void* g_pLightShaftMgr;              // @ 0x82606684
extern void* lbl_82606688;                  // @ 0x82606688  fxAmbientMgr
extern float g_swingPracticeFadeTime;       // @ 0x825C9A28
extern uint8_t g_canSkipCutScenes;          // @ 0x825C2CDB
extern "C" uint8_t g_pauseFlag;             // @ 0x82606670
extern sysParam PARAM_nodof;                // @ 0x825CA360

// Functions of the replay manager
void pongLerpQueue_C838_g(void* replay);    // @ 0x821CC838  shows the next frame, or changes the state
void gdReplayMgr_Reset(void* replay) __asm__("_game_C450");     // @ 0x821CC450

sysParam g_forceSpectator("forcespectator");    // @ 0x825D1768

namespace {

enum { kSendNow = 0x40 };

/** What the state uses of gmLogic. */
class GameLogic : public pongnet::StateMachine {
public:
    enum { DRILL_COUNT = 11 };

    virtual void vfn_15() = 0;          // [15]
    virtual void vfn_16() = 0;          // [16]
    /** Resets the state it is in. [17] @ 0x82101EE8 */
    virtual void ResetState() = 0;

    uint8_t m_unk14[0x40];              // +0x14
    int32_t m_drill;                    // +0x54  gmLogicSwingPractice: a pongDrillType, -1 = none
    uint8_t m_unk58[0x44];              // +0x58
    bool m_bRestartsDrill;              // +0x9C  gmLogicSwingPractice: goes on with m_drill after Reset
};

template <typename T>
T& FieldAt(void* object, int offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
}

GameLogic* GetLogic() {
    return static_cast<GameLogic*>(lbl_8260639C);
}

/** The effects that only a match has. */
void SetMatchEffects(bool enabled) {
    if (!PARAM_nodof.IsSet()) {
        static_cast<pongPostEffects*>(g_renderContext)->m_bHasDepthOfField = enabled;
    }
    FieldAt<bool>(g_pLightShaftMgr, 0x64) = enabled;
    FieldAt<bool>(lbl_82606688, 0x0C) = false;
}

void CrossFade() {
    if (!g_pScreenTransitions->IsRunning()) {
        g_pScreenTransitions->Start(pongScrnTransitionMgr::TRANSITION_FREEZE_AND_CROSS_FADE, true);
    }
}

void SendMessage(int message) {
    PostGameMessage(message, kSendNow, 0, nullptr);
}

/** The display in use only gets the buttons while the match runs. */
void SetHudGetsButtons(pongGameContext* context, bool getsButtons) {
    if (lbl_825C9A2C == GAME_LOGIC_TRAINING) {
        context->m_pTrainingHud->m_bReportButtons = getsButtons;
    } else {
        context->m_pHud->m_bReportButtons = getsButtons;
    }
}

}  // namespace

/** pongGameState::~pongGameState @ 0x823D6BF8 | size: 0x84 */
pongGameState::~pongGameState() {
    delete m_pContext;
}

/** pongGameState::GetName @ 0x823D5318 | size: 0xC */
const char* pongGameState::GetName() const {
    return "pongGameState";
}

/** pongGameState::Init @ 0x823D7598 | size: 0x10C */
void pongGameState::Init() {
    m_pContext = new pongGameContext(this);
    m_pContext->Load();
}

/** pongGameState::vfn_10 @ 0x823D6C80 | size: 0x248 */
void pongGameState::vfn_10() {
    if (g_pGameData->m_bRestartMatch) {
        g_pGameData->m_unk18[2] = 0;
        Restart();
        g_pGameData->m_bRestartMatch = false;
    }

    if (m_trainingMenuDelay >= 0.0f) {
        m_trainingMenuDelay -= g_timeManager.m_realFrameTime;
        if (m_trainingMenuDelay <= 0.0f) {
            m_trainingMenuDelay = -1.0f;
            fsmMachine_SetNextState(m_pMachine, GAME_STATE_TRAINING_UI);
        }
    }

    if (m_bWaitsForSaveFile && !g_pSaveFile->HasWork() && !g_pShellContext->IsOverlayVisible()) {
        --g_pShell->m_nPendingUpdates;
        m_bWaitsForSaveFile = false;
        GoToFrontEnd();
        return;
    }

    if (m_bLoadNextMatch) {
        m_bLoadNextMatch = false;
        fsmMachine_SetNextState(m_pMachine, GAME_STATE_LOADING);
        CrossFade();
    } else if (m_bGoToFrontEnd) {
        m_bGoToFrontEnd = false;
        GoToFrontEnd();
    } else if (m_bGoToCredits) {
        m_bGoToCredits = false;
        fsmMachine_SetNextState(m_pMachine, GAME_STATE_CREDITS);
        CrossFade();
        if (g_pGameData->m_unk14C) {
            pongnet::PongNet::Get()->SetClient(pongnet::PongNet::kNoClient);
        }
    }
}

/** pongGameState::Restart @ 0x823D76A8 | size: 0xE0 (was game_76A8) — plays the match again from the start. */
void pongGameState::Restart() {
    GetLogic()->ResetState();
    g_pGameData->m_unk40[0] = g_pGameData->m_unk42[0];
    g_pGameData->m_unk40[1] = g_pGameData->m_unk42[1];
    m_pContext->OnReset();
    sgSceneGraph_Visit(&sgSceneGraphLayout::m_pReset);
    static_cast<pongAudioManager*>(g_pAudioManager)->Reset();
    g_pAIDataMgr->ForgetLearned();
    gdReplayMgr_Reset(g_pReplayMgr);
}

/** pongGameState::GoToFrontEnd @ 0x823D7788 | size: 0xCC (was game_7788_1) */
void pongGameState::GoToFrontEnd() {
    if (static_cast<pongnet::StateMachine*>(m_pMachine)->m_currentState == GAME_STATE_FRONTEND) {
        return;
    }
    fsmMachine_SetNextState(m_pMachine, GAME_STATE_FRONTEND);
    CrossFade();
    if (g_pGameData->m_unk14C) {
        pongnet::PongNet::Get()->SetClient(pongnet::PongNet::kNoClient);
    }
}

/** pongGameState::SaveAndLeave @ 0x823D7858 | size: 0xD0 (was game_7858) */
void pongGameState::SaveAndLeave() {
    m_bWaitsForSaveFile = true;
    ++g_pShell->m_nPendingUpdates;
    for (int i = 0; i < gdGameData::kMaxPlayers; ++i) {
        if (g_pGameData->m_controlModes[i] != gdGameData::CONTROL_HUMAN) {
            continue;
        }
        const int controller = g_pInputDataMgr->m_playerControllers[i];
        // Nothing that was unlocked may be lost without a question.
        g_pSaveFile->SetRequest(controller, g_pUnlockMgr->GetUpdateCount(controller) > 0
                                                ? pongSaveFile::REQUEST_SAVE
                                                : pongSaveFile::REQUEST_SAVE_IF_LOADED);
    }
}

/** pongGameState::onEnterState @ 0x823D6EC8 | size: 0x40C */
void pongGameState::onEnterState(int previousState) {
    m_nextLogic = GAME_LOGIC_NONE;
    SetHudGetsButtons(m_pContext, true);
    g_pauseFlag = 0;
    g_pShell->m_bClearStencil = 1;

    switch (previousState) {
    case GAME_STATE_INIT:
    case GAME_STATE_DIALOG:
    case GAME_STATE_TRAINING_UI:
        break;

    case GAME_STATE_LOADING:
        g_canSkipCutScenes = 1;
        g_pGameData->m_unk1E = false;
        m_pContext->m_bTournamentPageOpen = false;
        m_pContext->m_bFrozen = false;
        m_pContext->m_bOnlinePictureShown = false;
        if (m_pContext->m_pHud != nullptr) {
            const bool isSpectator = lbl_825C9A2C == GAME_LOGIC_SPECTATOR || g_forceSpectator.IsSet();
            if (isSpectator || lbl_825C9A2C != GAME_LOGIC_NONE) {
                m_pContext->m_pHud->m_unkBC = true;
                m_pContext->m_pHud->SetSpectatorMode(isSpectator ? hudHUD::SPECTATOR_WATCHING
                                                                 : hudHUD::SPECTATOR_NONE);
            }
        }
        if (HasRenderThread() && !IsRenderThreadRunning()) {
            StartRenderThread();
        }

        sgSceneGraph_Visit(&sgSceneGraphLayout::m_pRestart);
        sgSceneGraph_Visit(&sgSceneGraphLayout::m_pReset);
        m_pContext->ResetToReady();
        SetMatchEffects(true);
        GetContextManager()->Push(m_pContext);
        SendMessage(msgGame::kEnterGameState);
        if (lbl_825C9A2C == GAME_LOGIC_TRAINING) {
            SendMessage(msgTraining::kClearRestartDrill);
            SendMessage(msgTraining::kEnterTrainingMode);
        }
        break;

    case GAME_STATE_PAUSE:
        if (!g_pGameData->IsTraining()) {
            break;
        }
        if (g_pGameData->m_bRestartDrill) {
            g_pGameData->m_bRestartDrill = false;
            if (GetLogic()->m_drill > -1 && GetLogic()->m_drill < GameLogic::DRILL_COUNT) {
                GetLogic()->m_bRestartsDrill = true;
                GetLogic()->Reset();
            }
        } else if (g_pGameData->m_bShowTrainingMenu) {
            GetLogic()->m_bRestartsDrill = false;
            g_swingPracticeFadeTime = 0.0f;
            GetLogic()->Reset();
            GetLogic()->Update();
            fsmMachine_SetNextState(m_pMachine, GAME_STATE_TRAINING_UI);
        }
        break;

    default:
        rage_debugLog("entered game state from invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, previousState), previousState);
        break;
    }

    if (g_pGameData->m_bQuitRequested) {
        g_pGameData->m_bQuitRequested = false;
        GetLogic()->ResetState();
        GoToFrontEnd();
    }
}

/** pongGameState::onExitState @ 0x823D72D8 | size: 0x2C0 */
void pongGameState::onExitState(int nextState) {
    SetHudGetsButtons(m_pContext, false);
    pongnet::PongNet::Get()->m_loadingState = 0;
    g_pVibMgr->StopAll();
    g_pauseFlag = 0;

    bool isMatchOver = false;
    bool mustPopNow = false;
    switch (nextState) {
    case GAME_STATE_END:
    case GAME_STATE_CREDITS:
        isMatchOver = true;
        mustPopNow = true;
        break;
    case GAME_STATE_FRONTEND:
        isMatchOver = true;
        break;
    case GAME_STATE_LOADING:
        if (m_nextLogic != GAME_LOGIC_NONE) {
            int32_t logic = m_nextLogic;
            PostGameMessage(msgGame::kSetGameLogicType, kSendNow, 1, &logic);
            m_nextLogic = GAME_LOGIC_NONE;
        }
        isMatchOver = true;
        mustPopNow = true;
        break;
    case GAME_STATE_PAUSE:
    case GAME_STATE_DIALOG:
    case GAME_STATE_TRAINING_UI:
        break;
    default:
        rage_debugLog("exiting game state to invalid state %s (%d)", fsmMachine_GetStateName(m_pMachine, nextState),
                      nextState);
        break;
    }
    if (!isMatchOver) {
        return;
    }

    if (m_bWaitsForSaveFile) {
        --g_pShell->m_nPendingUpdates;
        m_bWaitsForSaveFile = false;
    }
    m_bLoadNextMatch = false;
    m_bGoToFrontEnd = false;
    m_bGoToCredits = false;
    g_pScreenCaptureMgr->m_captures[0].m_bCut = true;
    g_pScreenCaptureMgr->m_onlinePauseCount = 0;
    g_pShell->m_bClearStencil = 0;
    if (g_pCutScenePlayer->m_isPlaying) {
        int32_t unk = 0;
        PostGameMessage(msgCS::kEndCurCutScene, kSendNow, 1, &unk);
    }
    g_canSkipCutScenes = 1;
    SetMatchEffects(false);
    static_cast<replayData*>(g_pReplayMgr)->m_unk68CF4 = 2;
    pongLerpQueue_C838_g(g_pReplayMgr);
    SendMessage(msgGame::kExitGameState);
    SendMessage(msgGame::kExitLevel);
    if (lbl_825C9A2C == GAME_LOGIC_TRAINING) {
        SendMessage(msgTraining::kExitTrainingMode);
    }
    if (mustPopNow) {
        GetContextManager()->Pop();
    } else {
        GetContextManager()->RequestPop();
    }
    g_pGameData->m_bCanResume = false;
}
