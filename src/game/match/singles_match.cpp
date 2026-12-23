/**
 * singles_match.cpp — gmLogicSinglesMatch, the rules of a match between two players
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * What the states have in common. The states are in singles_match_rally.cpp,
 * singles_match_points.cpp and singles_match_end.cpp.
 */

#include "singles_match_states.hpp"

#include "game/creature/look_at_driver.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/data/gd_ai_data_mgr.hpp"
#include "game/data/gd_stats_mgr.hpp"
#include "game/data/player_slots.hpp"
#include "game/dialog/dialog_manager.hpp"
#include "game/message_names.hpp"
#include "game/pong_controls.hpp"
#include "pong_ladder.hpp"
#include "rage/game_loop_types.h"
#include "rage/sys_param.hpp"
#include "rage/time_manager.hpp"

struct pongMatchSlots;

extern gameLoop* g_pShell;                      // @ 0x825EAB30
extern void* g_pPlayerMgr;                      // @ 0x82606430  plrPlayerMgr
extern void* g_pMatchConfig;                    // @ 0x8271A32C
extern void* g_pAIDataMgr;                      // @ 0x8271A330  gdaiDataMgr
extern ControllerRecords* g_pInputDataMgr;      // @ 0x8271A31C

/** The setting that ControllerRecord::ApplyLayout gets. */
int32_t pongPlayer_7CC0_g(void* matchConfig);                               // @ 0x821E7CC0
void pongMatchSlots_ResetTrackedColumns(pongMatchSlots* slots, int slot);   // @ 0x821C9918

using namespace matchLogic;

// Options of the command line. Nothing reads the three flags that are made from them.
static sysParam s_noReplayOption("noreplay");                   // @ 0x825CA130
static sysParam s_alwaysEmoteOption("alwaysemote");             // @ 0x825CA144
static sysParam s_noEmoteOption("noemote");                     // @ 0x825CA158
static sysParam s_alwaysAnticipateOption("alwaysanticipate");   // @ 0x825CA16C
sysParam g_timedMatch("timedmatch");                            // @ 0x825CA180

uint8_t g_isEmoteForced = 0;                    // @ 0x8260637B
uint8_t g_isEmoteDisabled = 0;                  // @ 0x826063A0
uint8_t g_isReplayDisabled = 0;                 // @ 0x826063A1

// ── creation ────────────────────────────────────────────────────────────────

/** gmLogicSinglesMatch::gmLogicSinglesMatch @ 0x82104630 | size: 0xE8 */
gmLogicSinglesMatch::gmLogicSinglesMatch() {
    g_isEmoteForced = s_alwaysEmoteOption.IsSet();
    g_isEmoteDisabled = !g_isEmoteForced && s_noEmoteOption.IsSet();
    g_isReplayDisabled = s_noReplayOption.IsSet();
    m_unk14 = true;
}

/** gmLogicSinglesMatch::CreateStates @ 0x82104778 | size: 0xC68 */
void gmLogicSinglesMatch::CreateStates(void* /*argument*/) {
    m_stateCount = kStateCount;
    m_pStates = new pongnet::State*[kStateCount];
    m_pStates[kInit] = new stateInit(this);
    m_pStates[kPreMatchSync] = new statePreMatchSync(this);
    m_pStates[kPreMatch] = new statePreMatch(this);
    m_pStates[kPreGame] = new statePreGame(this);
    m_pStates[kAnticipationCam] = new stateAnticipationCam(this);
    m_pStates[kPrePreServe] = new statePrePreServe(this);
    m_pStates[kPreServeSpectatorSync] = new statePreServeSpectatorSyncState(this);
    m_pStates[kPreServeSync] = new statePreServeSync(this);
    m_pStates[kPreServe] = new statePreServe(this);
    m_pStates[kServeToss] = new stateServeToss(this);
    m_pStates[kServeHit] = new stateServeHit(this);
    m_pStates[kServeBounce] = new stateServeBounce(this);
    m_pStates[kHitNetServe] = new stateHitNetServe(this);
    m_pStates[kLet] = new stateLet(this);
    m_pStates[kAwaitServeReturnHit] = new stateAwaitServeReturnHit(this);
    m_pStates[kAwaitReturnHit] = new stateAwaitReturnHit(this);
    m_pStates[kReturnHit] = new stateReturnHit(this);
    m_pStates[kPointScoring] = new statePointScoring(this);
    m_pStates[kPointScoringSync] = new statePointScoringSync(this);
    m_pStates[kPointScoringNet] = new statePointScoringNet(this);
    m_pStates[kPostPointScoringSync] = new statePostPointScoringSync(this);
    m_pStates[kPostPoint] = new statePostPoint(this);
    m_pStates[kHelpTips] = new stateHelpTips(this);
    m_pStates[kReplayNegotiationPreSync] = new stateReplayNegotiationPreSync(this);
    m_pStates[kReplayNegotiation] = new stateReplayNegotiation(this);
    m_pStates[kReplay] = new stateReplay(this);
    m_pStates[kPostPointCS] = new statePostPointCS(this);
    m_pStates[kPostGame] = new statePostGame(this);
    m_pStates[kPostPostGame] = new statePostPostGame(this);
    m_pStates[kPostTourneyMovie] = new statePostTourneyMovie(this);
    m_pStates[kUnlockDialog] = new stateUnlockDialog(this);
    m_pStates[kSaveDialog] = new stateSaveDialog(this);
    m_pStates[kPostMatch] = new statePostMatch(this);
    m_pStates[kPostTourney] = new statePostTourney(this);

    GetScore()->m_timer.Rewind();
}

/** gmLogicSinglesMatch::Release @ 0x82106788 | size: 0x58 */
void gmLogicSinglesMatch::Release() {
    if (m_pClient != nullptr) {
        Send(msgNet::kResetMatchTimer, 0, 1);
        m_pClient = nullptr;
    }
}

// ── network ─────────────────────────────────────────────────────────────────

/** gmLogicSinglesMatch::AttachClient @ 0x82105CA0 | size: 0x94 */
void gmLogicSinglesMatch::AttachClient() {
    pongnet::PongNet* const pNet = pongnet::PongNet::Get();
    if (pNet->m_clientIndex == pongnet::PongNet::kSingles && m_pClient != nullptr) {
        m_pClient = static_cast<SinglesNetworkClient*>(pNet->GetClient());
        return;
    }
    m_pClient = static_cast<SinglesNetworkClient*>(pNet->SetClient(pongnet::PongNet::kSingles));
    m_pClient->Start(this, g_pGameData->m_unk14D ? NetworkClient::kHost : NetworkClient::kClient);
}

/** gmLogicSinglesMatch::SendMatchDataIfPossible @ 0x82105D38 | size: 0xB8 */
void gmLogicSinglesMatch::SendMatchDataIfPossible() {
    if (m_currentState == kPreServeSpectatorSync) {
        const float time = static_cast<stateBase*>(m_pStates[kPreServeSpectatorSync])->GetTimeInState();
        if (time >= pongnet::GetNetworkTuning()->m_maxSpectatorJoinWindow) {
            return;
        }
    } else if (m_currentState != kPrePreServe) {
        return;
    }
    m_pClient->m_playerPositions.Clear();
    m_pClient->SendMatchData();
}

// ── time ────────────────────────────────────────────────────────────────────

/** gmLogicSinglesMatch::StartMatchTimer @ 0x821053E0 | size: 0x188 */
void gmLogicSinglesMatch::StartMatchTimer(float seconds) {
    constexpr float kWarningTime = 120.0f;
    Timer& timer = GetScore()->m_timer;
    timer.Clear();
    timer.Rewind();
    timer.SetTime(seconds);
    timer.m_mode = Timer::kHasAlerts;
    if (seconds > kWarningTime) {
        const TimerAlert warning(kWarningTime, {OnTwoMinuteWarning, 0, this, &TimerCallback::InvokePlain});
        timer.SetAlert(&warning);
    }
    if (m_pClient != nullptr) {
        m_pClient->SetSpectatorCutoff(seconds);
    }
}

/** gmLogicSinglesMatch::OnTwoMinuteWarning @ 0x82106258 | size: 0x48 */
void gmLogicSinglesMatch::OnTwoMinuteWarning(void* /*logic*/) {
    Send(msgGame::kTwoMinuteWarning, kSendNow);
    Send(msgAudio::kTimerWarning, kSendNow);
}

/** gmLogicSinglesMatch::InitTimer @ 0x821058E0 | size: 0x100 */
void gmLogicSinglesMatch::InitTimer() {
    if (g_timedMatch.IsSet()) {
        g_pGameData->m_bTimedPoints = true;
        float seconds;
        if (!g_timedMatch.Get(seconds)) {
            seconds = 180.0f;                   // a writable global @ 0x825C8130
        }
        g_pGameData->m_timeLimit = seconds;
        nop_8240E6D0("forcing timed match %f seconds long", seconds);
    }
    GetScore()->m_isTimeExpired = false;
    if (g_pGameData->m_bTimedPoints) {
        StartMatchTimer(g_pGameData->m_timeLimit);
        GetScore()->m_timer.Rewind();
    }
}

/** gmLogicSinglesMatch::ExpireTimer @ 0x821062A0 | size: 0x78 */
void gmLogicSinglesMatch::ExpireTimer() {
    if (!GetScore()->m_isTimeExpired) {
        Send(msgGame::kTimeExpired, kSendNow);
        Send(msgAudio::kTimerExpired, kSendNow);
        GetScore()->m_isTimeExpired = true;
        GetScore()->m_timer.m_isEnabled = false;
    }
}

/** gmLogicSinglesMatch::OnBeforeUpdate @ 0x82105568 | size: 0x258 */
void gmLogicSinglesMatch::OnBeforeUpdate() {
    /** Of the match clock, when the time of an online match begins. */
    constexpr float kOnlineTimerStart = 2.0f;

    const float frameTime = g_timeManager.m_realFrameTime;
    m_matchTime += frameTime;
    g_pGameData->m_logicTime = m_matchTime;
    if (m_isInRally) {
        m_rallyTime += frameTime;
        g_pGameData->m_matchTime = m_rallyTime;
        if (IsTournament()) {
            m_tournamentTime += frameTime;
            g_pGameData->m_tournamentTime = m_tournamentTime;
        }
        g_pStatsMgr->AddPlayTime(frameTime);
    }

    if (g_pGameData->m_bTimedPoints) {
        Timer& timer = GetScore()->m_timer;
        if (!timer.m_isEnabled && !GetScore()->m_isTimeExpired) {
            bool isStarted = !g_pGameData->IsInOnlineSession();
            if (!isStarted) {
                pongnet::NetTimedMessageSortedQueue* const pClock = pongnet::PongNet::Get()->m_pClocks[0];
                if (pClock->GetTime() >= kOnlineTimerStart) {
                    isStarted = true;
                    StartMatchTimer(g_pGameData->m_timeLimit - (pClock->GetTime() - kOnlineTimerStart));
                }
            }
            if (isStarted) {
                timer.m_isEnabled = true;
                nop_8240E6D0("Starting the match timer -- time left = %f", timer.m_remaining);
            }
        }
        timer.Update();
    }
    g_pGameData->m_bCanResume = g_pGameData->m_bTimedPoints &&
                                (m_isPeerGone || GetScore()->m_isTimeExpired || GetScore()->IsMatchOver());

    if (m_pClient != nullptr) {
        m_pClient->Update();
    }
}

/** gmLogicSinglesMatch::OnAfterUpdate @ 0x821057C0 | size: 0xA0 */
void gmLogicSinglesMatch::OnAfterUpdate() {
    if (m_pClient != nullptr) {
        m_pClient->m_spectatorSyncs.Update();
        if (m_pClient->m_spectatorSyncs.m_count > 0) {
            SendMatchDataIfPossible();
        }
    }
    if (m_isPeerGone && m_currentState >= kPreMatchSync && m_currentState < kPointScoring) {
        AskAboutPeer(kPostPoint);
    }
}

// ── start of a match ────────────────────────────────────────────────────────

/** gmLogicSinglesMatch::onReset @ 0x82105AA8 | size: 0x50 */
void gmLogicSinglesMatch::onReset() {
    ResetPoints();
    ResetMatch();
    InitTimer();
    m_unk2C = false;
    m_unk36 = false;
    m_anticipationScene = 0;
}

/** gmLogicSinglesMatch::ResetPoints @ 0x82105860 | size: 0x80 */
void gmLogicSinglesMatch::ResetPoints() {
    MatchScore* const pScore = GetScore();
    pScore->m_points[0] = pScore->m_points[1] = 0;
    if (!pScore->m_bNoMessages) {
        PostGameMessagef(msgGame::kSetScores, kSendLater, "ii", 0, 0);
    }
    pScore->m_hitter = 0;
    pScore->m_server = 0;
    pScore->m_pointWinner = MatchScore::kNoWinner;
}

/** gmLogicSinglesMatch::ResetMatch @ 0x82105B70 | size: 0xA8 */
void gmLogicSinglesMatch::ResetMatch() {
    GetScore()->Reset();
    m_matchTime = 0.0f;
    g_pGameData->m_logicTime = 0.0f;
    m_isInRally = false;
    m_rallyTime = 0.0f;
    g_pGameData->m_matchTime = 0.0f;
    if (IsTournament()) {
        m_tournamentTime = g_pGameData->m_tournamentTime;
    }
    if (m_pClient != nullptr) {
        Send(msgNet::kResetMatchTimer, kSendNow, 1);
    }
}

// ── states and messages ─────────────────────────────────────────────────────

/** gmLogicSinglesMatch::onIsStateChangeOK @ 0x82105AF8 | size: 0x78 */
bool gmLogicSinglesMatch::onIsStateChangeOK(int state) {
    if (state >= m_stateCount) {
        return false;
    }
    if (m_isPeerGone && state == kPostPoint) {
        return true;
    }
    const pongnet::State* const pState = GetCurrentState();
    return pState != nullptr ? pState->CanTransitionTo(state) : state == kPreGame;
}

/** The peer can only be missed while a match is played or loaded. */
static bool IsMatchRunning() {
    constexpr int32_t kLoopStateMatch = 8;
    return g_pShell->m_bClearStencil || g_pShell->m_currentState == kLoopStateMatch;
}

/** gmLogicSinglesMatch::OnMessage @ 0x82106458 | size: 0x330 */
void gmLogicSinglesMatch::OnMessage(const pongMessage* message) {
    stateBase* const pState = static_cast<stateBase*>(GetCurrentState());
    bool isHandled = false;
    switch (message->m_id) {
    case msgGame::kExitGameState:
        GetScore()->m_games[0] = GetScore()->m_games[1] = 0;
        m_isPeerGone = false;
        break;
    case msgGame::kEnterFrontend:
        m_isPeerGone = false;
        m_isConnectionLost = false;
        break;
    case msgNet::kOpponentForfeit:
    case msgNet::kSinglesPeerConnectionLost:
        if (IsMatchRunning()) {
            m_isPeerGone = true;
            m_isConnectionLost = message->m_id == msgNet::kSinglesPeerConnectionLost;
            m_pClient = nullptr;
        }
        break;

    // The state gets these even if it is about to end.
    case msgNet::kTerminateRally:
    case msgBall::kFallingThroughFloorOfWorld:
    case msgNet::kNotifyEmoteReplayBehaviorReceived:
    case msgNet::kNotifyEmoteReplayBehaviorAcked:
        if (m_pClient != nullptr) {
            pState->OnMessage(message);
            isHandled = true;
        }
        break;
    case msgNet::kPointDeclaredReceived:
        if (m_pClient != nullptr) {
            const int reason = pState->OnPointDeclared(message);
            if (m_currentState == kReturnHit &&
                (reason == msgBall::kBeyondTableEnd || reason == msgBall::kBelowTable)) {
                Send(GetScore()->m_hitter == 0 ? msgGame::kReturnOutA : msgGame::kReturnOutB, kSendNow);
            }
            isHandled = true;
        }
        break;
    default:
        break;
    }

    if (pState != nullptr && m_requestedState == kNoState && !isHandled) {
        pState->OnMessage(message);
    }
    if (m_pClient != nullptr) {
        m_pClient->OnEvent(*reinterpret_cast<const pongGameEvent*>(message));
    }
    // While the ball flies, the next message may belong to the next state.
    switch (m_requestedState) {
    case kServeHit:
    case kServeBounce:
    case kHitNetServe:
    case kAwaitServeReturnHit:
    case kAwaitReturnHit:
    case kReturnHit:
        ApplyTransition();
        break;
    default:
        break;
    }
}

/** gmLogicSinglesMatch::CatchUp @ 0x821059E0 | size: 0xC8 */
void gmLogicSinglesMatch::CatchUp() {
    if (m_currentState == kServeToss) {
        SetNextState(kServeHit);
        ApplyTransition();
    }
    if (m_currentState == kServeHit) {
        SetNextState(kServeBounce);
        ApplyTransition();
    }
    if (m_currentState == kServeBounce) {
        SetNextState(kAwaitServeReturnHit);
        ApplyTransition();
    }
    SetNextState(kReturnHit);
    ApplyTransition();
}

// ── the other player leaves ─────────────────────────────────────────────────

/** gmLogicSinglesMatch::AskAboutPeer @ 0x821067E0 | size: 0x148 */
void gmLogicSinglesMatch::AskAboutPeer(int nextState) {
    constexpr int32_t kDialogType = 6, kPromptText = 3;
    constexpr int32_t kForfeitText = 0x51, kConnectionLostText = 0x9D;

    if (GetScore()->IsMatchOver()) {
        m_isPeerGone = false;
        m_isConnectionLost = false;
        return;
    }
    m_stateAfterForfeit = nextState;

    dialogRequest request;
    request.m_type = kDialogType;
    request.m_dialogId = m_isConnectionLost ? kConnectionLostText : kForfeitText;
    request.m_promptText = kPromptText;
    request.m_callback = {this, reinterpret_cast<void*>(&OnPeerDialogClosed), nullptr, netCallback::kPlain};
    request.m_controller = g_pInputDataMgr->m_playerControllers[0];
    request.m_unk34 = true;
    g_pDialogManager->Add(request, true, nullptr);
    g_pDialogManager->EnterDialogState();
}

/** The player does not look around any more. */
static void StopLookingAround(int slot) {
    plrPlayerMgr* const pPlayers = static_cast<plrPlayerMgr*>(g_pPlayerMgr);
    PlayerView* const pPlayer = pPlayers->m_pPlayers[pPlayers->m_slotPlayers[slot]];
    if (pPlayer == nullptr || pPlayer->m_pUnk1C4 == nullptr) {
        return;
    }
    LookAtWanderer* const pWanderer =
        reinterpret_cast<pongCreature*>(pPlayer->m_pUnk1C4)->m_lookAtController->m_wanderer;
    if (pWanderer != nullptr && pWanderer->m_isActive) {
        pWanderer->m_isActive = false;
    }
}

/** gmLogicSinglesMatch::OnPeerDialogClosed @ 0x82106928 | size: 0x138 */
void gmLogicSinglesMatch::OnPeerDialogClosed(gmLogicSinglesMatch* logic) {
    StopLookingAround(0);
    StopLookingAround(1);
    if (g_pCutScenePlayer->m_isPlaying) {
        Send(msgCS::kEndCurCutScene, kSendNow, 0);
    }

    postPointDecision& replay = GetPostPointMgr()->m_replay;
    if (!replay.m_isFinal) {
        replay.m_isMade = true;
        replay.m_isChosen = false;
        replay.m_player = 0;
        replay.m_isFinal = true;
    }
    postPointMgr::FinishDecisions();

    GetScore()->m_pointWinner = 0;
    GetScore()->m_isForfeited = true;
    GetScore()->m_isConnectionLost = logic->m_isConnectionLost;
    logic->AwardPoint();
    logic->SetNextState(logic->m_stateAfterForfeit);
    logic->m_isPeerGone = false;
    logic->m_isConnectionLost = false;
}

// ── the serve and the point ─────────────────────────────────────────────────

/** gmLogicSinglesMatch::ChooseAnticipationPlayer @ 0x82106318 | size: 0x140 */
gmLogicSinglesMatch::AnticipationPlayer gmLogicSinglesMatch::ChooseAnticipationPlayer() {
    const MatchScore* const pScore = GetScore();
    if (pScore->IsGameOver()) {
        return kNobody;
    }
    if (g_pGameData->m_unk120[0]) {
        m_anticipationScene = 0;
        if (g_pGameData->m_unk120[1] && pScore->m_points[1] > pScore->m_points[0]) {
            return pScore->m_server == 1 ? kFirstPlayer : kSecondPlayer;
        }
        return pScore->m_server == 0 ? kFirstPlayer : kSecondPlayer;
    }
    if (g_pGameData->m_unk120[1]) {
        m_anticipationScene = 0;
        return pScore->m_server == 1 ? kFirstPlayer : kSecondPlayer;
    }
    if (s_alwaysAnticipateOption.IsSet()) {
        m_anticipationScene = 0;
        return kFirstPlayer;
    }
    return kNobody;
}

/** gmLogicSinglesMatch::PrepareServe @ 0x82105DF0 | size: 0x108 */
void gmLogicSinglesMatch::PrepareServe() {
    SelectCameras(GetScore()->m_server);

    const auto getRecord = [](int player) -> ControllerRecord* {
        const int32_t controller = g_pInputDataMgr->m_playerControllers[player];
        return controller > -1 && controller < 4 ? &g_pInputDataMgr->m_records[controller] : nullptr;
    };
    // Both are read first, as the two players may use the same controller.
    int32_t layouts[2];
    for (int player = 0; player < 2; ++player) {
        const ControllerRecord* const pRecord = getRecord(player);
        layouts[player] = pRecord != nullptr ? static_cast<int32_t>(pRecord->m_layout) : -1;
    }
    for (int player = 0; player < 2; ++player) {
        const int32_t setting = pongPlayer_7CC0_g(g_pMatchConfig);
        if (ControllerRecord* const pRecord = getRecord(player)) {
            pRecord->m_layout = static_cast<uint32_t>(layouts[player]);
            pRecord->ApplyLayout(g_pGameData->m_unk40[player], static_cast<uint8_t>(setting));
        }
    }
}

/** gmLogicSinglesMatch::CountHit @ 0x82105C18 | size: 0x88 */
void gmLogicSinglesMatch::CountHit() {
    m_isInRally = true;
    const int32_t count = ++GetScore()->m_rallyCount;
    if (!GetScore()->m_bNoMessages) {
        PostGameMessagef(msgGame::kRallyCount, kSendNow, "i", count);
    }
    nop_8240E6D0("Rally Count %d, time %s", GetScore()->m_rallyCount, pongnet::FormatCurrentTime());
}

/** Lets the computer play better or worse after the point. */
static void TellComebackLogic(int32_t pointsWon0, int32_t pointsWon1) {
    const int32_t* const total = GetScore()->m_totalPoints;
    if (g_pGameData->m_gameType == gdGameData::GAME_EXHIBITION_ONE_PLAYER) {
        if (const gdaiComeBackLogic* const pLogic =
                static_cast<gdaiDataMgr*>(g_pAIDataMgr)->m_comeBackLogics.m_ppNodes[0]) {
            pLogic->OnScoreChanged(total[0], total[1], total[0] + pointsWon0, total[1] + pointsWon1);
        }
    }
}

/** gmLogicSinglesMatch::AwardPoint @ 0x82105EF8 | size: 0x360 */
void gmLogicSinglesMatch::AwardPoint() {
    constexpr int32_t kTimedMatchGames = 7;     // more than that are not played

    m_isInRally = false;
    GetScore()->m_isPointOver = true;
    const int32_t winner = GetScore()->m_pointWinner;
    if (winner == MatchScore::kNoWinner) {
        return;
    }
    if (winner == 0) {
        TellComebackLogic(1, 0);
        if (!GetScore()->m_isForfeited) {
            ++GetScore()->m_points[0];
        }
    } else {
        TellComebackLogic(0, 1);
        ++GetScore()->m_points[1];
    }
    if (!GetScore()->m_bNoMessages) {
        Send(winner == 0 ? msgGame::kPointScoredA : msgGame::kPointScoredB, kSendBoth);
    }
    g_pGameData->m_gamePace[0] = 0.0f;
    g_pGameData->m_gamePace[1] = 0.0f;

    MatchScore* const pScore = GetScore();
    const int32_t game = pScore->m_games[0] + pScore->m_games[1];
    if (game < MatchScore::kGameSlots) {
        pScore->m_gamePoints[0][game] = pScore->m_points[0];
        pScore->m_gamePoints[1][game] = pScore->m_points[1];
    }
    pScore->SumPoints();

    if (pScore->IsGameOver()) {
        pScore->EndGame();
        if (GetScore()->IsMatchOver()) {
            if (IsTournament() && g_pTournamentData->m_currentMatch == g_pTournamentData->m_matchCount - 1) {
                Send(msgGame::kTourneyWinner, kSendLater);
            }
            if (g_pGameData->m_bTimedPoints &&
                GetScore()->m_games[0] + GetScore()->m_games[1] >= kTimedMatchGames) {
                ExpireTimer();
            }
        }
        for (int player = 0; player < gdGameData::kMaxPlayers; ++player) {
            pongMatchSlots_ResetTrackedColumns(reinterpret_cast<pongMatchSlots*>(g_pGameData), player);
        }
    } else {
        if (IsMidGame(this, pScore->m_pointWinner)) {
            Send(msgGame::kMidGame, kSendLater);
        }
        if (GetScore()->IsDeuce()) {
            Send(msgGame::kDeuce, kSendLater);
        }
        if (!g_pGameData->m_bTimedPoints && GetScore()->IsMatchPoint()) {
            Send(GetScore()->m_pointWinner == 0 ? msgGame::kMatchPointA : msgGame::kMatchPointB, kSendLater);
        } else if (GetScore()->IsGamePoint()) {
            Send(GetScore()->m_pointWinner == 0 ? msgGame::kGamePointA : msgGame::kGamePointB, kSendLater);
        }
    }
    PostGameMessagef(msgGame::kScoreUpdated, kSendBoth, "i", 0);
}

/** Expanded inline in the original. */
void gmLogicSinglesMatch::DecideEmote() {
    statePostPointCS* const pState = static_cast<statePostPointCS*>(m_pStates[kPostPointCS]);
    pState->OnReset();
    pState->DecideEmote();
}

// ── stateBase ───────────────────────────────────────────────────────────────

/** gmLogicSinglesMatch::stateBase::OnEnter @ 0x82106A60 | size: 0xB8 */
void gmLogicSinglesMatch::stateBase::OnEnter(int /*previousState*/) {
    if (GetClient() != nullptr) {
        m_enterTime = pongnet::GetFrameTime();
        const char* const pTime = pongnet::FormatCurrentTime();
        nop_8240E6D0("Entering state %s, time %s", GetName(), pTime);
    }
}

/** gmLogicSinglesMatch::stateBase::OnExit @ 0x82106B18 | size: 0xA0 */
void gmLogicSinglesMatch::stateBase::OnExit(int /*nextState*/) {
    m_enterTime = -1.0f;
    if (GetClient() != nullptr) {
        const char* const pTime = pongnet::FormatCurrentTime();
        nop_8240E6D0("Exiting Singles state %s, time %s", GetName(), pTime);
    }
}

/** gmLogicSinglesMatch::stateBase::SetNextState @ 0x82106BB8 | size: 0xF8 */
void gmLogicSinglesMatch::stateBase::SetNextState(int state) {
    const int32_t requested = m_pMachine->m_requestedState;
    if (requested == pongnet::StateMachine::kNoState) {
        nop_8240E6D0("Setting next state %s", m_pMachine->GetStateName(state));
    } else if (state != kPointScoringSync) {
        const char* const pName = m_pMachine->GetStateName(state);
        if (requested == kPointScoringSync && GetClient() != nullptr) {
            nop_8240E6D0("Retaining next state as kPointScoringSync, disregarding %s", pName);
            return;
        }
        nop_8240E6D0("gmLogicSinglesMatch's next state was %s, is %s", m_pMachine->GetStateName(requested), pName);
    }
    m_pMachine->SetNextState(state);
}

/** gmLogicSinglesMatch::stateBase::ScorePoint @ 0x82106D18 | size: 0x88 */
bool gmLogicSinglesMatch::stateBase::ScorePoint(int32_t player, uint16_t message) {
    GetScore()->m_pointWinner = player;
    SetPostPointDelay(message);
    SetNextState(GetClient() != nullptr ? kPointScoringSync : kPointScoring);
    return true;
}

/** gmLogicSinglesMatch::stateBase::SetPostPointDelay @ 0x82106DA0 | size: 0x2A0 */
void gmLogicSinglesMatch::stateBase::SetPostPointDelay(uint16_t message) {
    using namespace msgBall;
    constexpr float kDelay = 1.7f;              // a writable global @ 0x825C9A0C
    constexpr float kUnexpectedDelay = 1.0f;

    bool isExpected;
    switch (message) {
    case kBounceTableA:
    case kCollidePlayerHard:
    case kCollideUnknown:
    case kFallingThroughFloorOfWorld:
        isExpected = true;
        break;
    default:
        isExpected = false;
        break;
    }
    switch (m_pLogic->m_currentState) {
    case kServeHit:
        isExpected = isExpected || message == kBouncePaddleB || message == kCollideNet ||
                     message == kCollidePlayerSoft || message == kBelowTable || message == kBeyondTableEnd;
        break;
    case kServeBounce:
    case kHitNetServe:
    case kReturnHit:
        isExpected = isExpected || message == kBounceTableB || message == kCollidePlayerSoft ||
                     message == kBelowTable || message == kBeyondTableEnd || message == msgNet::kTerminateRally;
        break;
    case kAwaitServeReturnHit:
    case kAwaitReturnHit:
        isExpected = isExpected || message == kBounceTableB || message == kCollidePlayerSoft ||
                     message == kPastPlayer || message == msgNet::kTerminateRally;
        break;
    default:
        isExpected = false;
        break;
    }
    if (isExpected) {
        g_postPointDelay = kDelay;
    } else {
        const char* const pMessageName = GetMessageName(message);
        nop_8240E6D0("SetPostPointDelay - Invalid state/msg combination (%s/%s)", GetName(), pMessageName);
        g_postPointDelay = kUnexpectedDelay;
    }
}

/** gmLogicSinglesMatch::stateBase::OnPointDeclared @ 0x82107040 | size: 0x80 */
int gmLogicSinglesMatch::stateBase::OnPointDeclared(const pongMessage* message) {
    int32_t reason;
    Message_ReadArguments(message, "i", &reason);
    ScorePoint(GetScore()->m_hitter == 1 ? 0 : 1, static_cast<uint16_t>(reason));
    AnnouncePoint();
    return reason;
}

/** gmLogicSinglesMatch::stateCutScene::Abort @ 0x821070C0 | size: 0x58 */
void gmLogicSinglesMatch::stateCutScene::Abort() {
    if (g_pCutScenePlayer->m_isPlaying) {
        Send(msgCS::kEndCurCutScene, kSendNow, 0);
    }
    g_canSkipCutScenes = true;
}
