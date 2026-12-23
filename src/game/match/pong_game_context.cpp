/**
 * pong_game_context.cpp — the match: loading, updating, drawing and messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_game_context.hpp"

#include <cstring>

#include "match_score.hpp"
#include "pong_ladder.hpp"
#include "pong_message_ids.hpp"
#include "game/audio/pong_audio_manager.hpp"
#include "game/ball/pong_ball.hpp"
#include "game/camera/pong_camera.hpp"
#include "game/camera/replay_data.hpp"
#include "game/data/gd_ai_data_mgr.hpp"
#include "game/data/gd_char_data.hpp"
#include "game/data/gd_char_emotion.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_level_data.hpp"
#include "game/data/gd_options_data.hpp"
#include "game/dialog/dialog_manager.hpp"
#include "game/drill/help_tips.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_game_modes.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/player/plyr_intensity_mgr.hpp"
#include "game/pong_controls.hpp"
#include "game/screen_capture.hpp"
#include "physics/ph_collider.hpp"
#include "rage/sys_param.hpp"
#include "rage/time_manager.hpp"
#include "scene/sg_scene_graph.hpp"
#include "ui/hud_internal.hpp"
#include "ui/hud_live.hpp"
#include "ui/hud_match.hpp"
#include "ui/hud_training.hpp"

extern ControllerRecords* g_pInputDataMgr;  // @ 0x8271A31C
extern "C" int32_t lbl_825C9A2C;            // @ 0x825C9A2C  a gameLogicType
extern void* g_pMatchConfig;                // @ 0x8271A32C  ActiveCamera
extern void* g_pBallPredictManager;         // @ 0x8271A2F8
extern void* g_pongMatchTiming;             // @ 0x8271A2E8  the time is at +0x30

extern gdaiDataMgr* g_pAIDataMgr;           // @ 0x8271A330
extern uint32_t g_gameBallStatePtr;         // @ 0x8271A2F4  guest address of a pointer to the ball
extern void* g_phSimulatorPtr;              // @ 0x825F5BD0
extern void* g_pReplayMgr;                  // @ 0x8271A2EC  replayData
extern void* g_pCameraMgr;                  // @ 0x8260641C  pongCameraMgr
extern void* g_pAudioManager;               // @ 0x82606410  pongAudioManager
extern void* g_pIntensityMgr;               // @ 0x8271A308  plyrIntensityMgr

// Functions of the replay manager
bool pongGameContext_CEE8_wrh(void* replay);    // @ 0x821CCEE8  time for another sample of the ball
void pongLerpQueue_C838_g(void* replay);        // @ 0x821CC838  shows the next frame

extern void rage_debugLog(const void* format, ...);         // @ 0x8240E6D0
extern "C" void rage_free(void* memory);                    // @ 0x820C00C0
void phDemoWorld_Destruct(phDemoWorld* world) __asm__("_atSingleton_ECE0_h");   // @ 0x8227ECE0

/** Draws the timeline of the replay and what is cut from it. The object has no members. */
void DrawReplayBar(void* bar) __asm__("_pongShadowMap_2700_g");     // @ 0x82312700

sysParam g_showPhysicsStats("stats");       // @ 0x825D177C

namespace {

enum { kSendNow = 0x40, kTargetNetwork = 0x80 };     // see pongnet::EventTarget

const char kIntArgument[] = "i";

// Dialogs, see dialogRequest.
enum {
    DIALOG_TYPE_SIGNED_OFFLINE = 6,
    DIALOG_TYPE_SIGN_IN_CHANGED = 11,
    DIALOG_JOIN_LEAVES_ONLINE_MATCH = 0x93,
    DIALOG_JOIN_LEAVES_UNRANKED_MATCH = 0x94,
    DIALOG_JOIN_LEAVES_SPECTATING = 0x9C,
    DIALOG_SIGN_IN_CHANGED = 0x9E,
    DIALOG_JOIN_LEAVES_RANKED_MATCH = 0x9F,
    DIALOG_SIGNED_OFFLINE = 0xA0,
};

/** Values of gdGameData::m_quitReason. */
enum {
    QUIT_MATCH = 1,
    QUIT_AFTER_CHALLENGE = 2,
    QUIT_ONLINE_MATCH = 4,
    QUIT_AFTER_TOURNAMENT = 5,
    QUIT_TO_JOIN = 6,
};

bool IsSystemOrDialogOpen() {
    return g_pShell->m_bDialogOpen || g_pShell->m_bSystemUIOpen;
}

/** A match is running, or is about to. */
bool IsMatchState() {
    return g_pShell->m_bClearStencil || g_pShell->_unk00C == GAME_STATE_LOADING;
}

template <typename T>
T& FieldAt(void* object, int offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
}

ActiveCamera* GetActiveCamera() {
    return static_cast<ActiveCamera*>(g_pMatchConfig);
}

replayData* GetReplay() {
    return static_cast<replayData*>(g_pReplayMgr);
}

/** The number of samples of the ball's path from now on. */
int32_t GetPredictionCount() {
    return FieldAt<int32_t>(FieldAt<void*>(g_pBallPredictManager, 0x14), 0x25A8);
}

/** Keeps the place of the ball for the replay. Expanded inline in the original. */
void RecordBall(replayData* replay) {
    const pongBallInstance* const ball = phGuestPtr<pongBallInstance>(*phGuestPtr<uint32_t>(g_gameBallStatePtr));
    rage::phLevelNew* const level =
        phGuestPtr<rage::phLevelNew>(static_cast<rage::phSimulator*>(g_phSimulatorPtr)->m_pLevel);

    rage::phCollider* collider = nullptr;
    if ((phGuestPtr<uint8_t>(level->m_pStates)[ball->m_levelIndex] & 7) == 0) {
        collider = phGuestVCall<4, rage::phCollider*>(level, static_cast<uint32_t>(ball->m_levelIndex));
    }

    alignas(16) pongLerpPoint point;
    point.m_time = FieldAt<float>(g_pongMatchTiming, 0x30);
    point.m_unk04 = 0.0f;
    if (collider != nullptr) {
        std::memcpy(&point.m_blended, &collider->m_matrix.row[3], sizeof(point.m_blended));
        std::memcpy(&point.m_stepped, &collider->m_angVelocity, sizeof(point.m_stepped));
    } else {
        point.m_blended = ball->m_position;
        point.m_stepped = {};
    }
    pongReplay_RecordBallPoint(reinterpret_cast<pongReplayBuffers*>(replay), &point);
}

/** Expanded inline in the original. */
void ShowDialog(const dialogRequest& request) {
    g_pDialogManager->Add(request, true, nullptr);
    g_pDialogManager->EnterDialogState();
}

dialogRequest MakeRequest(pongGameContext* context, void (*onAnswer)(pongGameContext*), int type, int id,
                          int prompt, int buttonCount, int controller) {
    dialogRequest request;
    request.m_type = type;
    request.m_dialogId = id;
    request.m_promptText = prompt;
    request.m_buttonCount = buttonCount;
    request.m_callback.m_object = context;
    request.m_callback.m_function = reinterpret_cast<void*>(onAnswer);
    request.m_callback.m_kind = netCallback::kPlain;
    request.m_controller = controller;
    request.m_unk34 = true;
    return request;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Loading and unloading
// ─────────────────────────────────────────────────────────────────────────────

pongGame::pongGame(phDemoWorld* world) {
    if (world != nullptr) {
        m_pWorld = world;
        world->m_unk6F = 1;
    }
    RegisterMessageSink(this, 2);
}

/** pongGameContext::Load @ 0x823D6650 | size: 0x320 */
void pongGameContext::Load() {
    rage_debugLog("Loading HUD...");
    m_pHud = new hudHUD;
    m_pHud->LoadMovie();
    rage_debugLog("HUD loaded.");

    rage_debugLog("Loading networking HUDs...");
    m_pLiveHud = new pongHUDLive;

    rage_debugLog("Loading Training Mode HUD...");
    m_pTrainingHud = new hudTrainingHUD;
    m_pTrainingHud->LoadMovie();
    rage_debugLog("Training Mode HUD loaded.");

    phDemoWorld::InitPhysics();
    void* const memory = operator new(sizeof(phDemoWorld));
    m_pWorld = memory != nullptr ? static_cast<phDemoWorld*>(memory)->Construct() : nullptr;
    const float frameTime = g_pShell->m_fTargetFPS;
    m_pWorld->SetFrameRate(frameTime != 0.0f ? g_pShell->m_fRefreshRate / frameTime : g_pShell->m_fRefreshRate);
    rage_debugLog("Game framerate: %.2f Hz", m_pWorld->m_frameRate);
    m_pWorld->m_waitsForFrameTime = 0;
    m_pWorld->m_unk6C = 0;
    m_pWorld->m_unk6D = 0;

    alignas(16) const phVec4 max = {40.0f, 40.0f, 40.0f, 0.0f};
    alignas(16) const phVec4 min = {-40.0f, -40.0f, -40.0f, 0.0f};
    phGuestVCall<0>(m_pWorld, 32, 500, 500, &min, &max);
    m_pWorld->MakeCurrent();

    m_pGame = new pongGame(m_pWorld);
    if (m_pGame->m_pWorld != nullptr) {
        m_pGame->m_pWorld->m_usesCamera = 0;
        if (!g_showPhysicsStats.IsSet()) {
            m_pGame->m_pWorld->m_unk6B = 0;
        }
    }
}

/** pongGameContext::OnDeactivate @ 0x823D5388 | size: 0xB4 — m_pGame is never freed. */
bool pongGameContext::OnDeactivate() {
    delete m_pHud;
    m_pHud = nullptr;
    delete m_pLiveHud;
    m_pLiveHud = nullptr;
    delete m_pTrainingHud;
    m_pTrainingHud = nullptr;
    phDemoWorld_Destruct(m_pWorld);
    rage_free(m_pWorld);
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Every frame
// ─────────────────────────────────────────────────────────────────────────────

/** pongGameContext::OnReset @ 0x823D5440 | size: 0xA8 */
void pongGameContext::OnReset() {
    if (m_pHud != nullptr) {
        m_pHud->OnEnter();
    }
    if (g_pGameData->IsOnlineMatch() && m_pLiveHud != nullptr) {
        m_pLiveHud->Reset();
    }
    if (m_pTrainingHud != nullptr) {
        m_pTrainingHud->OnEnter();
    }
    static_cast<plyrIntensityMgr*>(g_pIntensityMgr)->Reset();
    m_bResetDone = false;
}

/** pongGameContext::OnUpdate @ 0x823D54E8 | size: 0x238 */
void pongGameContext::OnUpdate() {
    if (IsWorldRunning()) {
        phGuestVCall<2>(m_pWorld);      // BeginUpdate
        sgSceneGraph_Visit(&sgSceneGraphLayout::m_pUpdate);
        phGuestVCall<3>(m_pWorld);      // Update
        phGuestVCall<4>(m_pWorld);
        if (GetReplay()->m_isPlaying == 0) {
            g_pCharEmotionManager->Update(g_timeManager.m_frameTime);
        }
        static_cast<plyrIntensityMgr*>(g_pIntensityMgr)->Update();
        static_cast<pongAudioManager*>(g_pAudioManager)->SetListener(
            *reinterpret_cast<const rage::audMatrix*>(GetActiveCamera()->m_pMatrix));
    } else {
        static_cast<pongCameraMgr*>(g_pCameraMgr)->CaptureFrameViewport();
    }

    if (!IsWorldRunning() && (!m_bTournamentPageOpen || IsSystemOrDialogOpen())) {
        return;
    }
    if (lbl_825C9A2C == GAME_LOGIC_TRAINING) {
        m_pTrainingHud->Update();
    } else {
        m_pHud->Update();
        m_pLiveHud->Update(m_pHud);
    }
}

/** pongGameContext::OnPostUpdate @ 0x823D5720 | size: 0x1D0 */
void pongGameContext::OnPostUpdate() {
    if (!IsWorldRunning()) {
        return;
    }
    sgSceneGraph_Visit(&sgSceneGraphLayout::m_pPostUpdate);
    replayData* const replay = GetReplay();
    if (replay->m_isPlaying == 0 && pongGameContext_CEE8_wrh(replay) && GetPredictionCount() == 0) {
        RecordBall(replay);
    }
    pongLerpQueue_C838_g(replay);
}

/** pongGameContext::IsWorldVisible @ 0x823D6970 | size: 0x6C */
bool pongGameContext::IsWorldVisible() const {
    return !m_bOnlinePictureShown && IsWorldRunning();
}

/** pongGameContext::OnDraw @ 0x823D58F0 | size: 0x140 */
void pongGameContext::OnDraw() {
    if (IsWorldVisible()) {
        sgSceneGraph_Visit(&sgSceneGraphLayout::m_pDraw);
    }
    if (IsWorldVisible() || (m_bTournamentPageOpen && !IsSystemOrDialogOpen())) {
        if (lbl_825C9A2C == GAME_LOGIC_TRAINING) {
            m_pTrainingHud->Draw();
        } else {
            m_pHud->Draw();
        }
    }
    m_bFrozen = g_pShell->m_bSkipRender || g_pScreenCaptureMgr->m_captures[0].m_bActive;
    m_bOnlinePictureShown = g_pScreenCaptureMgr->m_captures[1].m_bActive;
}

/** pongGameContext::vfn_22 @ 0x823D5A30 | size: 0xC0 — draws what is of use to the developers. */
void pongGameContext::vfn_22() {
    sgSceneGraph_Visit(&sgSceneGraphLayout::m_pDrawDebug);
    phGuestVCall<6>(m_pGame->m_pWorld);     // EndFrame
    if (GetReplay()->m_isPlaying == 1 && GetReplay()->m_unk68CFA[0] != 0) {
        DrawReplayBar(m_pHud->m_pUnkD98);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Messages
// ─────────────────────────────────────────────────────────────────────────────

/** pongGameContext::Quit @ 0x823D6B40 | size: 0x90 (was pg_6B40_w) */
void pongGameContext::Quit(int reason) {
    g_pGameData->m_quitReason = reason;
    PostGameMessage(pongnet::IsLocalGamerWatching() ? msgGame::kQuitSpectator : msgGame::kQuitMatch, kSendNow, 0,
                    nullptr);
    g_pGameData->m_bQuitRequested = true;
}

/** pongGameContext::OnJoinAnswer @ 0x823D69E0 | size: 0x15C (was pg_69E0) */
void pongGameContext::OnJoinAnswer(pongGameContext* context) {
    if (g_pDialogManager->m_unk0C == 1) {
        if (g_pGameData->IsInOnlineSession()) {
            context->Quit(context->m_bJoinRequested ? QUIT_TO_JOIN : QUIT_ONLINE_MATCH);
        } else {
            context->Quit(context->m_bJoinRequested ? QUIT_TO_JOIN : QUIT_MATCH);
        }
    } else if (context->m_bJoinRequested) {
        PostGameMessage(msgUI::kJoinFromHudCanceled, kTargetNetwork, 0, nullptr);
    }
    context->m_bJoinRequested = false;
}

/** pongGameContext::OnSignInChangeAnswer @ 0x823D6BD0 | size: 0x20 (was pongGameContext_6BD0_p46) */
void pongGameContext::OnSignInChangeAnswer(pongGameContext* context) {
    if (g_pDialogManager->m_unk0C == 1) {
        context->Quit(QUIT_MATCH);
    }
}

/** pongGameContext::OnSignedOfflineSeen @ 0x823D6BF0 | size: 0x8 (was pongGameContext_6BF0_p46) */
void pongGameContext::OnSignedOfflineSeen(pongGameContext* context) {
    context->Quit(QUIT_MATCH);
}

void pongGameContext::StartNextTournamentMatch() {
    if (static_cast<pongnet::StateMachine*>(m_pState->m_pMachine)->m_requestedState == GAME_STATE_FRONTEND
        || g_pGameData->m_gameType != gdGameData::GAME_TOURNAMENT) {
        return;
    }
    const int32_t match = g_pTournamentData->m_currentMatch;
    const int32_t opponent = g_pTournamentData->m_matches[match].m_opponent;
    g_pAIDataMgr->SetDifficulty(gdGameData::GAME_TOURNAMENT, g_pOptionsData->m_values.m_difficulty, match);
    rage_debugLog("setting next tourney opponent: %s (%d)",
                  g_pCharDataMgr->m_ppCharacters[opponent]->m_pCreature->m_modelNames[0][0], opponent);
    g_pGameData->CalculateVariation(1, opponent, 0, gdGameData::VARIATION_RANDOM);

    const int32_t level = g_pTournamentData->m_matches[g_pTournamentData->m_currentMatch].m_level;
    rage_debugLog("setting next tourney level: %s (%d)", g_pLevelDataManager->GetLevel(level)->m_pName, level);
    g_pGameData->m_level = level;
}

/** The gamer wants to join a game from the system's menu. Asks whether this match may be left. */
void pongGameContext::AskToJoin() {
    if (g_pShell->m_bClearColor || g_pGameData->m_bQuitRequested
        || g_pDialogManager->Contains(DIALOG_TYPE_JOIN, DIALOG_JOIN_LEAVES_ONLINE_MATCH)
        || g_pDialogManager->Contains(DIALOG_TYPE_JOIN, DIALOG_JOIN_LEAVES_UNRANKED_MATCH)
        || g_pDialogManager->Contains(DIALOG_TYPE_JOIN, DIALOG_JOIN_LEAVES_RANKED_MATCH)
        || g_pDialogManager->Contains(DIALOG_TYPE_JOIN, DIALOG_JOIN_LEAVES_SPECTATING)) {
        return;
    }
    rage_debugLog("pongGameContext::Process -- Got kJoinFromHudRequested message");
    m_bJoinRequested = true;

    dialogRequest request = MakeRequest(this, OnJoinAnswer, DIALOG_TYPE_JOIN, DIALOG_JOIN_LEAVES_ONLINE_MATCH, 1, 2,
                                        g_pInputDataMgr->m_activeIndex);
    if (g_pGameData->IsInOnlineSession()) {
        request.m_unk34 = false;
        pongnet::PongNetGameModeCoordinator* const coordinator =
            pongnet::PongNet::Get()->m_pGameModes->m_pCoordinator;
        if (pongnet::IsLocalGamerWatching()) {
            request.m_dialogId = DIALOG_JOIN_LEAVES_SPECTATING;
        } else if (coordinator != nullptr && coordinator->IsFinished()) {
            request.m_dialogId = DIALOG_JOIN_LEAVES_ONLINE_MATCH;
        } else if (pongnet::IsRankedMatch()) {
            request.m_dialogId = DIALOG_JOIN_LEAVES_RANKED_MATCH;
        } else {
            request.m_dialogId = DIALOG_JOIN_LEAVES_UNRANKED_MATCH;
        }
    }
    ShowDialog(request);
}

/** Somebody has signed in or out. It ends the match if he is playing. */
void pongGameContext::TellSignInChange(const pongMessage* message) {
    if (!IsMatchState() || g_pGameData->IsInOnlineSession() || g_pGameData->m_bQuitRequested) {
        return;
    }
    int32_t controller;
    Message_ReadArguments(message, kIntArgument, &controller);
    bool isPlaying = false;
    for (int i = 0; i < gdGameData::kMaxPlayers && !isPlaying; ++i) {
        isPlaying = g_pGameData->m_controlModes[i] == gdGameData::CONTROL_HUMAN
                    && controller == g_pInputDataMgr->m_playerControllers[i];
    }
    if (isPlaying) {
        ShowDialog(MakeRequest(this, OnSignInChangeAnswer, DIALOG_TYPE_SIGN_IN_CHANGED, DIALOG_SIGN_IN_CHANGED, 18, 2,
                               controller));
    }
}

/** pongGameContext::OnMessage @ 0x823D5B00 | size: 0xB4C (was Process) */
void pongGameContext::OnMessage(const pongMessage* message) {
    switch (message->m_id) {
    case msgGame::kExitGameState:
        g_pAIDataMgr->ForgetLearned();
        StartNextTournamentMatch();
        break;

    case msgGame::kShowHelpTips:
        g_pHelpTipsManager->EnterDialogState();
        break;

    case msgGame::kGameComplete:
        break;

    case msgGame::kMatchComplete:
        if (g_pGameData->m_gameType == gdGameData::GAME_TOURNAMENT) {
            int32_t isTournamentOver;
            Message_ReadArguments(message, kIntArgument, &isTournamentOver);
            if (isTournamentOver == 0) {
                m_pState->m_bLoadNextMatch = true;
            } else if (g_pGameData->m_unk18[0] == 0) {
                m_pState->m_bGoToFrontEnd = true;
            }
        } else if (g_pGameData->m_gameType != 5 && g_pGameData->m_unk18[0] == 0
                   && (lbl_825C9A2C != GAME_LOGIC_SPECTATOR || pongnet::IsLocalGamerWatching())) {
            m_pState->m_bGoToFrontEnd = true;
        }
        break;

    case msgNet::kTourneyNextMatchReady:
        rage_debugLog("pongGameContext::Process()  msgNet::kTourneyNextMatchReady messsage -- Loading into next match");
        m_pState->m_bLoadNextMatch = true;
        break;

    case msgUI::kPostNetTourneyUIEnd:
        rage_debugLog("pongGameContext::Process()  msgUI::kPostNetTourneyUIEnd messsage -- Tourney finished (back to "
                      "frontend)");
        m_pState->m_bGoToFrontEnd = true;
        break;

    case msgNet::kInternalSpectatorJoinSucceeded:
        m_pState->m_bLoadNextMatch = true;
        break;

    case msgNet::kExternalSpectatorJoinSucceeded: {
        int32_t mustLoad;
        Message_ReadArguments(message, kIntArgument, &mustLoad);
        if (mustLoad != 0) {
            m_pState->m_bLoadNextMatch = true;
        }
        break;
    }

    case msgGame::kTourneyComplete:
        g_pGameData->m_quitReason = QUIT_AFTER_TOURNAMENT;
        if (g_pOptionsData->m_values.m_difficulty == 2) {
            m_pState->m_bGoToCredits = true;
        } else {
            m_pState->m_bGoToFrontEnd = true;
        }
        break;

    case msgGame::kGoToTrainingUIState:
        if (g_pGameData->m_bShowTrainingMenu) {
            g_pGameData->m_bShowTrainingMenu = false;
        } else {
            float delay;
            Message_ReadArguments(message, "f", &delay);
            if (m_pState->m_trainingMenuDelay < 0.0f) {
                m_pState->m_trainingMenuDelay = delay;
            }
        }
        break;

    case msgUI::kChallengeComplete:
        g_pGameData->m_quitReason = QUIT_AFTER_CHALLENGE;
        m_pState->SaveAndLeave();
        break;

    case msgNet::kSinglesPeerConnectionLost:
        break;

    case msgUI::kJoinFromHudRequested:
        AskToJoin();
        break;

    case msgUI::kUserSignedOut:
    case msgUI::kUserSignedIn:
        TellSignInChange(message);
        break;

    case msgUI::kPostTourneyUIBegin:
        m_bTournamentPageOpen = true;
        break;
    case msgUI::kPostTourneyUIEnd:
        m_bTournamentPageOpen = false;
        break;

    case msgUI::kUserSignedOffline:
        if (g_pGameData->IsInOnlineSession() && IsMatchState()) {
            int32_t controller;
            Message_ReadArguments(message, kIntArgument, &controller);
            if (controller == g_pInputDataMgr->m_activeIndex) {
                ShowDialog(MakeRequest(this, OnSignedOfflineSeen, DIALOG_TYPE_SIGNED_OFFLINE, DIALOG_SIGNED_OFFLINE, 2,
                                       1, controller));
            }
        }
        break;

    case msgGame::kSetNextLogic: {
        int32_t logic;
        Message_ReadArguments(message, kIntArgument, &logic);
        m_pState->m_nextLogic = logic;
        break;
    }

    default:
        break;
    }
}
