/**
 * singles_match_points.cpp — the states of a match from the end of a rally to the next serve
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "singles_match_states.hpp"

#include <cstring>

#include "game/camera/pong_camera.hpp"
#include "game/camera/pong_camera_graph.hpp"
#include "game/data/gd_stats_mgr.hpp"
#include "game/drill/help_tips.hpp"
#include "game/pong_lerp_queue.hpp"
#include "game/screen_capture.hpp"
#include "rage/game_loop_types.h"
#include "rage/time_manager.hpp"
#include "game/match/event_targets.hpp"
#include "game/camera/gd_timeline.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/match/match_logic_common.hpp"
#include "game/pong_shell.hpp"
#include "game/screen_transition.hpp"

extern int32_t g_lastPointWinner;               // @ 0x825C76B8  the player who won the last point


using namespace matchLogic;

namespace {

/** With less time than this a timed match ends with the present point. */
constexpr float kTimeForAPoint = 20.0f;

/** How much longer the machines stay in the states around the decision about a point. A writable global @ 0x825C89EC. */
constexpr float kScoringSyncTime = 0.15f;

/** The tips do not wait for the dialog of the end of the game. */
bool AreTipsWaiting() {
    return !GetScore()->IsGameOver() && helpTipsManager::IsAnyWaiting();
}

void Swipe() {
    if (!g_pScreenTransitions->IsRunning()) {
        g_pScreenTransitions->Start(pongScrnTransitionMgr::TRANSITION_SWIPE, true);
    }
}

}  // namespace

// ── who gets the point ──────────────────────────────────────────────────────

/** gmLogicSinglesMatch::statePointScoringSync::onEnterState @ 0x82109A58 | size: 0xB8 */
void gmLogicSinglesMatch::statePointScoringSync::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    g_pointEndTimeLeft = g_pGameData->m_bTimedPoints ? GetScore()->m_timer.m_remaining : -1.0f;
    GetClient()->GetBallOwner().m_isLocked = true;
    Sync(kPointScoringSync, kScoringSyncTime);
}

/** gmLogicSinglesMatch::statePointScoringSync::onUpdate @ 0x82109B30 | size: 0x68 */
void gmLogicSinglesMatch::statePointScoringSync::onUpdate() {
    if (GetClient() == nullptr) {
        SetNextState(kPointScoring);
    } else if (!GetClient()->IsSyncing()) {
        SetNextState(kPointScoringNet);
    }
}

void gmLogicSinglesMatch::statePointScoringNet::AskPeer() {
    m_peer = SinglesNetworkClient::ScoreData();
    GetClient()->m_dataQuery.Request(
        msgNet::kScoreDataQuery,
        netCallback{this, reinterpret_cast<void*>(&OnScoreReceived), nullptr, netCallback::kWithEvent});
}

/** gmLogicSinglesMatch::statePointScoringNet::onEnterState @ 0x82109CB0 | size: 0xD8 */
void gmLogicSinglesMatch::statePointScoringNet::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    Send(msgNet::kDisableRemotePlyrPosUpdate, kEventSendNow);
    if (GetClient() != nullptr) {
        AskPeer();
    } else {
        SetNextState(kPostPoint);
    }
}

/** gmLogicSinglesMatch::statePointScoringNet::onUpdate @ 0x82109DA8 | size: 0x188 */
void gmLogicSinglesMatch::statePointScoringNet::onUpdate() {
    constexpr float kShortestDelay = 0.017f;
    if (GetClient() == nullptr) {
        m_pLogic->AwardPoint();
        SetNextState(kPostPoint);
        return;
    }
    const NetDataQuery& query = GetClient()->m_dataQuery;
    if (query.m_requestState != 0) {
        return;
    }
    if (query.m_result == NetDataQuery::kReceived) {
        ResolveScore();
        const float delay = g_postPointDelay - GetTimeInState();
        g_postPointDelay = delay < kShortestDelay ? kShortestDelay : delay;
        SetNextState(kPostPointScoringSync);
    } else if (query.m_result == NetDataQuery::kFailed) {
        AskPeer();
    }
}

/** gmLogicSinglesMatch::statePointScoringNet::OnScoreReceived @ 0x82109F40 | size: 0x28 */
void gmLogicSinglesMatch::statePointScoringNet::OnScoreReceived(statePointScoringNet* state,
                                                                const SinglesNetworkClient::ScoreData* data) {
    std::memcpy(&state->m_peer, data, sizeof(state->m_peer));
}

/** gmLogicSinglesMatch::statePointScoringNet::ResolveScore @ 0x82109F68 | size: 0x188 */
void gmLogicSinglesMatch::statePointScoringNet::ResolveScore() {
    const float timeLeft = g_pointEndTimeLeft;
    MatchData* const pScore = GetScore();
    if (!g_isLet && !m_peer.m_isLet) {
        rage_DebugLog("our scoring player %d peer scoringPlayer %d", pScore->m_pointWinner, m_peer.m_pointWinner);
        if (pScore->m_pointWinner != m_peer.m_pointWinner && GetClient() != nullptr && m_peer.m_isOwner != 0) {
            // The machine that got the ball last is right.
            const NetBallOwner& own = GetClient()->GetBallOwner();
            const bool isPeerRight =
                !own.m_isOwner || own.m_ownerSince < m_peer.m_ownerSince ||
                (own.m_ownerSince == m_peer.m_ownerSince && GetClient()->m_state != SinglesNetworkClient::kHost);
            if (isPeerRight) {
                pScore->m_pointWinner = m_peer.m_pointWinner;
            }
        }
    } else {
        pScore->m_pointWinner = MatchData::kNoWinner;
        CancelReplayRequests();
        g_isLet = true;
    }

    if (g_pGameData->m_bTimedPoints && (timeLeft <= kTimeForAPoint || m_peer.m_timeLeft <= kTimeForAPoint) &&
        !pScore->m_isTimeExpired) {
        rage_DebugLog("Possibly not enough time for another point, forcing timer to expire! "
                      "(My timer=%f, Opponent timer=%f)", timeLeft, m_peer.m_timeLeft);
        m_pLogic->ExpireTimer();
    }
}

/** gmLogicSinglesMatch::statePostPointScoringSync::onEnterState @ 0x8210A0F0 | size: 0x60 */
void gmLogicSinglesMatch::statePostPointScoringSync::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    Sync(kPostPointScoringSync, kScoringSyncTime);
}

/** gmLogicSinglesMatch::statePostPointScoringSync::onUpdate @ 0x8210A150 | size: 0x90 */
void gmLogicSinglesMatch::statePostPointScoringSync::onUpdate() {
    if (GetClient() == nullptr || !GetClient()->IsSyncing()) {
        m_pLogic->AwardPoint();
        SetNextState(kPostPoint);
    }
}

/** gmLogicSinglesMatch::statePointScoring::onEnterState @ 0x82109BA8 | size: 0xE0 */
void gmLogicSinglesMatch::statePointScoring::onEnterState(int previousState) {
    stateBase::onEnterState(previousState);
    if (g_pGameData->m_bTimedPoints) {
        if (GetClient() == nullptr) {
            g_pointEndTimeLeft = GetScore()->m_timer.m_remaining;
        }
        const float timeLeft = g_pointEndTimeLeft;
        if (timeLeft <= kTimeForAPoint && !GetScore()->m_isTimeExpired) {
            rage_DebugLog("Possibly not enough time for another point, forcing timer to expire! (My timer=%f)", timeLeft);
            m_pLogic->ExpireTimer();
        }
    }
    m_pLogic->AwardPoint();
    SetNextState(kPostPoint);
}

// ── after the point ─────────────────────────────────────────────────────────

/** gmLogicSinglesMatch::statePostPoint::onEnterState @ 0x8210A1F0 | size: 0x1C8 */
void gmLogicSinglesMatch::statePostPoint::onEnterState(int /*previousState*/) {
    constexpr float kGameOverDelay = 5.0f;

    stateBase::onEnterState(0);
    m_time = 0.0f;
    m_isOver = false;
    m_isLeaving = false;
    m_areTipsShown = false;
    m_canSkip = true;
    m_endReason = kNotOver;

    SinglesNetworkClient* const pClient = GetClient();
    if (pClient == nullptr) {
        m_isDecided = true;
    } else {
        GetMainClock()->m_peer.Reset();
        m_isDecided = false;
        if ((GetScore()->m_server == 0 && g_isLet) || GetScore()->m_pointWinner == 0) {
            // This machine decides for both.
            postPointMgr* const pManager = GetPostPointMgr();
            const bool isEmoteChosen = pManager->m_emote.m_isChosen;
            const int32_t player = isEmoteChosen ? pManager->m_emote.m_player : -1;
            bool isReplayChosen = false;
            if (!SinglesNetworkClient::IsRankedSession()) {
                isReplayChosen = pManager->m_replay.m_isChosen;
            } else {
                CancelReplayRequests();
                pManager->m_replay.Set(false, -1);
            }
            PostGameMessagef(msgNet::kNotifyEmoteReplayBehavior, kEventSendNow, "iii", isEmoteChosen, player,
                             isReplayChosen);
        } else if (pClient->m_pPendingEmote != nullptr) {
            pClient->UsePendingEmote();
        }
    }
    Send(msgGame::kEnterPostPoint, kEventSendNowToEveryone);
    EnableLightEffects();
    if (GetScore()->IsGameOver()) {
        g_postPointDelay = kGameOverDelay;
    }
}

/** Expanded inline in the original. The first reason counts. */
void gmLogicSinglesMatch::statePostPoint::End(EndReason reason) {
    m_isOver = true;
    if (m_endReason == kNotOver) {
        m_endReason = reason;
    }
}

/** gmLogicSinglesMatch::statePostPoint::onUpdate @ 0x8210A3C8 | size: 0x150 */
void gmLogicSinglesMatch::statePostPoint::onUpdate() {
    if (GetClient() == nullptr) {
        m_isDecided = true;
    } else if (GetClient()->m_pPendingEmote != nullptr) {
        GetClient()->UsePendingEmote();
    }
    if (!m_isOver) {
        m_time += g_timeManager.m_frameTime;
        if (m_time >= g_postPointDelay) {
            End(kSkippedOrTimeUp);
        }
    }
    if (m_isLeaving) {
        Send(msgGame::kExitPostPoint, kEventSendNowToEveryone, m_endReason == kSkippedOrTimeUp);
        TrackRollSound(false);
        GetReplay()->m_requestedState = gdReplayMgr::kStopped;
        SetNextState(kPostPointCS);
    } else if (m_isDecided && m_isOver) {
        FinishOrShowTips();
    }
}

/** gmLogicSinglesMatch::statePostPoint::Abort @ 0x8210A518 | size: 0x40 */
void gmLogicSinglesMatch::statePostPoint::Abort() {
    if (m_areTipsShown) {
        --g_pShell->m_nPendingUpdates;
        m_areTipsShown = false;
    }
    m_canSkip = false;
}

/** gmLogicSinglesMatch::statePostPoint::FinishOrShowTips @ 0x8210A558 | size: 0x140 */
void gmLogicSinglesMatch::statePostPoint::FinishOrShowTips() {
    if (m_isLeaving) {
        return;
    }
    m_pLogic->m_isPostPointSkipped = m_endReason == kSkippedOrTimeUp;
    if (!m_areTipsShown && AreTipsWaiting()) {
        Send(msgGame::kShowHelpTips, kEventSendNow);
        ++g_pShell->m_nPendingUpdates;
        m_areTipsShown = true;
    } else {
        Swipe();
    }
    m_isLeaving = true;
}

/** gmLogicSinglesMatch::statePostPoint::OnMessage @ 0x8210A698 | size: 0x238 */
void gmLogicSinglesMatch::statePostPoint::OnMessage(const pongMessage* message) {
    switch (message->m_id) {
    case msgUI::kGameWonComplete:
        End(kGameWonShown);
        break;
    case msgPlyr::kAnimFrozenAtEnd:
    case msgPlyr::kEmoteAnimDone:
        if (m_canSkip && (m_areTipsShown || !AreTipsWaiting())) {
            Swipe();
        }
        End(kSkippedOrTimeUp);
        break;
    case msgNet::kNotifyEmoteReplayBehaviorAcked:
    case msgNet::kNotifyEmoteReplayBehaviorReceived:
        m_isDecided = true;
        break;
    case msgGame::kExitDialog:
        if (m_areTipsShown) {
            --g_pShell->m_nPendingUpdates;
            CrossFade();
            g_pScreenCaptureMgr->m_captures[0].m_bCut = true;
            m_areTipsShown = false;
        }
        break;
    default:
        break;
    }
}

// ── the cut scene ───────────────────────────────────────────────────────────

/** gmLogicSinglesMatch::statePostPointCS::onEnterState @ 0x8210B420 | size: 0x140 */
void gmLogicSinglesMatch::statePostPointCS::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    if (g_pGameData->IsOnlineMatch()) {
        g_canSkipCutScenes = false;
    }
    Send(msgGame::kEnterPostPtCS, kEventSendNowToEveryone);
    postPointDecision& emote = GetPostPointMgr()->m_emote;
    m_lastPlayer = emote.m_isChosen ? emote.m_player : kNobodyShown;
    if (m_lastPlayer < 0) {
        Leave();
        return;
    }
    g_cutSceneFocusPlayer = m_lastPlayer;
    int scene = msgCS::kPlayCSPostMatch;
    if (!GetScore()->IsMatchOver()) {
        scene = GetScore()->IsGameOver() ? msgCS::kPlayCSPostGame : msgCS::kPlayCSPostPoint;
        if (g_pGameData->IsOnlineMatch()) {
            g_pauseFlag = true;
        }
    }
    Send(scene, kEventSendNowToEveryone);
    GetPostPointMgr()->m_emote.m_hasStarted = true;
}

/** gmLogicSinglesMatch::statePostPointCS::OnMessage @ 0x8210B568 | size: 0x108 */
void gmLogicSinglesMatch::statePostPointCS::OnMessage(const pongMessage* message) {
    if (message->m_id == msgCS::kSceneEnd || message->m_id == msgCS::kSceneBypass) {
        if (GetScore()->IsMatchOver()) {
            // Both players may be shown, one after the other.
            m_lastPlayer = DecideEmote()->m_player;
            if (m_lastPlayer > kNobodyShown) {
                g_cutSceneFocusPlayer = m_lastPlayer;
                Send(msgCS::kPlayCSPostMatch, kEventSendNowToEveryone);
                return;
            }
        }
        Leave();
    } else if (message->m_id == msgNet::kSkipReplay) {
        CancelReplayRequests();
    }
}

/** gmLogicSinglesMatch::statePostPointCS::Leave @ 0x8210B8F8 | size: 0x90 */
void gmLogicSinglesMatch::statePostPointCS::Leave() {
    if (GetClient() != nullptr) {
        g_pauseFlag = true;
        SetNextState(kReplayNegotiationPreSync);
    } else {
        Send(msgGame::kExitPostPtCS, kEventSendNow);
        SetNextState(kReplay);
    }
    g_canSkipCutScenes = true;
}

/** gmLogicSinglesMatch::statePostPointCS::DecideEmote @ 0x8210B6A0 | size: 0x258 */
const postPointDecision* gmLogicSinglesMatch::statePostPointCS::DecideEmote() {
    const MatchData* const pScore = GetScore();
    const bool isOver = pScore->IsMatchOver() || pScore->IsGameOver();
    const bool isChosen =
        pScore->m_pointWinner != MatchData::kNoWinner && (postPointMgr::IsEmoteWanted() || isOver);

    int32_t player = kNobodyShown;
    if (isChosen) {
        const int32_t winner = g_lastPointWinner;
        if (!isOver && !postPointMgr::IsWinnerShown()) {
            player = 1 - winner;
        } else if (!pScore->IsMatchOver()) {
            player = winner;
        } else if (m_lastPlayer != kNobodyShown) {
            player = m_lastPlayer == winner ? WrapInclusive(m_lastPlayer + 1, 0, 1) : kNobodyShown;
        } else {
            const int32_t matchWinner = pScore->m_matchWinner;
            player = matchWinner == 0 || matchWinner == 1 ? matchWinner : winner;
        }
    }
    postPointDecision& emote = GetPostPointMgr()->m_emote;
    emote.Set(isChosen, player);
    return &emote;
}

// ── the replay ──────────────────────────────────────────────────────────────

/** gmLogicSinglesMatch::stateReplayNegotiationPreSync::onEnterState @ 0x8210AAF8 | size: 0xA0 */
void gmLogicSinglesMatch::stateReplayNegotiationPreSync::onEnterState(int previousState) {
    constexpr float kExtraTime = 0.05f;
    stateBase::onEnterState(previousState);
    if (GetClient() != nullptr && !GetScore()->m_isForfeited) {
        Sync(kReplayNegotiationPreSync, kExtraTime);
    } else {
        SetNextState(kReplay);
    }
}

/** gmLogicSinglesMatch::stateReplayNegotiationPreSync::onUpdate @ 0x8210ABB8 | size: 0xA8 */
void gmLogicSinglesMatch::stateReplayNegotiationPreSync::onUpdate() {
    if (GetClient() == nullptr || GetScore()->m_isForfeited) {
        SetNextState(kReplay);
    } else if (!GetClient()->IsSyncing()) {
        SetNextState(GetReplay()->m_isReplayDue ? kReplay : kReplayNegotiation);
    }
}

/** gmLogicSinglesMatch::stateReplayNegotiationPreSync::onExitState @ 0x8210AB98 | size: 0x20 */
void gmLogicSinglesMatch::stateReplayNegotiationPreSync::onExitState(int nextState) {
    if (nextState == kReplay) {
        Send(msgGame::kExitPostPtCS, kEventSendNow);
    }
}

void gmLogicSinglesMatch::stateReplayNegotiation::AskPeer() {
    m_peer = SinglesNetworkClient::ReplayData();
    GetClient()->m_dataQuery.Request(
        msgNet::kReplayStateQuery,
        netCallback{this, reinterpret_cast<void*>(&OnReplayReceived), nullptr, netCallback::kWithEvent});
}

/** gmLogicSinglesMatch::stateReplayNegotiation::onEnterState @ 0x8210AC90 | size: 0xC8 */
void gmLogicSinglesMatch::stateReplayNegotiation::onEnterState(int previousState) {
    stateBase::onEnterState(previousState);
    if (GetClient() != nullptr && !GetScore()->m_isForfeited) {
        AskPeer();
    } else {
        SetNextState(kReplay);
    }
}

/** gmLogicSinglesMatch::stateReplayNegotiation::onUpdate @ 0x8210AD70 | size: 0x1C0 */
void gmLogicSinglesMatch::stateReplayNegotiation::onUpdate() {
    if (GetClient() == nullptr || GetScore()->m_isForfeited) {
        SetNextState(kReplay);
        return;
    }
    const NetDataQuery& query = GetClient()->m_dataQuery;
    if (query.m_requestState != 0) {
        return;
    }
    if (query.m_result == NetDataQuery::kReceived) {
        const bool isPeerFirst =
            m_peer.m_requestTime < g_replayRequestTime ||
            (m_peer.m_requestTime == g_replayRequestTime && GetClient()->m_state != SinglesNetworkClient::kHost);
        if (m_peer.m_hasRequest && isPeerFirst) {
            GetReplay()->m_replayPlayer = 1;
            GetReplay()->m_isReplayRequested = true;
            GetReplay()->UpdateReplayDecision();
        }
        SetNextState(kReplay);
    } else if (query.m_result == NetDataQuery::kFailed) {
        AskPeer();
    }
}

/** gmLogicSinglesMatch::stateReplayNegotiation::onExitState @ 0x8210AD58 | size: 0x18 */
void gmLogicSinglesMatch::stateReplayNegotiation::onExitState(int /*nextState*/) {
    Send(msgGame::kExitPostPtCS, kEventSendNow);
}

/** gmLogicSinglesMatch::stateReplayNegotiation::OnReplayReceived @ 0x8210AF58 | size: 0x18 */
void gmLogicSinglesMatch::stateReplayNegotiation::OnReplayReceived(stateReplayNegotiation* state,
                                                                   const SinglesNetworkClient::ReplayData* data) {
    std::memcpy(&state->m_peer, data, sizeof(state->m_peer));
}

/** gmLogicSinglesMatch::stateReplay::onEnterState @ 0x8210AFD0 | size: 0x168 */
void gmLogicSinglesMatch::stateReplay::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    Send(msgGame::kEnterReplayState, kEventSendNow);
    const bool isChosen = GetPostPointMgr()->m_replay.m_isChosen;
    m_isTransitionStarted = false;
    m_isTrimRequested = false;
    m_isSkipRequested = false;
    g_pauseFlag = false;
    gdBallPredictManager_ResetPrediction(g_pBallPredictManager, 1, "gmLogicSinglesMatch::stateReplay::onEnterState");
    if (!isChosen) {
        m_isReplaying = false;
        Leave();
        return;
    }

    StartReplay();
    m_isReplaying = true;
    GetPostPointMgr()->m_replay.m_hasStarted = true;
}

/** Expanded inline in the original. */
void gmLogicSinglesMatch::stateReplay::StartTransition() {
    if (m_isReplaying && !m_isTransitionStarted) {
        CrossFade();
        m_isTransitionStarted = true;
    }
}

/** gmLogicSinglesMatch::stateReplay::onUpdate @ 0x8210B170 | size: 0x1B0 */
void gmLogicSinglesMatch::stateReplay::onUpdate() {
    constexpr float kFramesOfTransition = 2.0f;

    if (m_isSkipRequested) {
        StartTransition();
        m_isTrimRequested = true;
        m_isSkipRequested = false;
    } else if (m_isTrimRequested) {
        GetReplay()->m_isTrimRequested = true;
        m_isTrimRequested = false;
    }
    if (GetReplay()->IsFinished(0.0f)) {
        Leave();
        StartTransition();
        GetReplay()->m_requestedState = gdReplayMgr::kStopped;
        return;
    }
    if (m_isReplaying && !m_isTransitionStarted) {
        XVideoMode mode;
        XGetVideoMode(&mode);
        if (GetReplay()->IsFinished(1.0f / mode.m_refreshRate * kFramesOfTransition)) {
            StartTransition();
        }
    }
}

/** gmLogicSinglesMatch::stateReplay::onExitState @ 0x8210B138 | size: 0x38 */
void gmLogicSinglesMatch::stateReplay::onExitState(int /*nextState*/) {
    stateBase::onExitState(0);
    Send(msgGame::kExitReplayState, kEventSendNow);
}

/** gmLogicSinglesMatch::stateReplay::Abort @ 0x8210AF70 | size: 0x60 */
void gmLogicSinglesMatch::stateReplay::Abort() {
    GetReplay()->Reset();
    pongCineCamMgr* const pCinematics = g_pCameraMgr->m_pCinematics;
    pCinematics->m_request = pongCineCamMgr::kNoRequest;
    pCinematics->m_state = pongCineCamMgr::kIdle;
    for (pongCamGovernor* pGovernor : pCinematics->m_pGovernors) {
        pGovernor->m_query = {0.0f, 0.0f};
    }
}

/** gmLogicSinglesMatch::stateReplay::OnMessage @ 0x8210B398 | size: 0x48 */
void gmLogicSinglesMatch::stateReplay::OnMessage(const pongMessage* message) {
    if (message->m_id == msgGame::kRequestReplayBypass || message->m_id == msgNet::kSkipReplay) {
        m_isSkipRequested = true;
    }
}

/** gmLogicSinglesMatch::stateReplay::Leave @ 0x8210B320 | size: 0x78 */
void gmLogicSinglesMatch::stateReplay::Leave() {
    SetNextState(GetScore()->IsGameOver() ? kPostGame : kHelpTips);
}

// ── stateHelpTips ───────────────────────────────────────────────────────────

/** gmLogicSinglesMatch::stateHelpTips::onEnterState @ 0x8210A8E8 | size: 0x48 */
void gmLogicSinglesMatch::stateHelpTips::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    m_areTipsShown = false;
    m_isDone = false;
    StartNextPoint();
}

/** gmLogicSinglesMatch::stateHelpTips::onUpdate @ 0x8210A930 | size: 0x80 */
void gmLogicSinglesMatch::stateHelpTips::onUpdate() {
    if (m_isDone) {
        StartNextPoint();
        m_isDone = false;
    } else if (!m_areTipsShown) {
        Send(msgGame::kShowHelpTips, kEventSendNow);
        m_areTipsShown = true;
    }
}

/** gmLogicSinglesMatch::stateHelpTips::OnMessage @ 0x8210A9B0 | size: 0x90 */
void gmLogicSinglesMatch::stateHelpTips::OnMessage(const pongMessage* message) {
    if (message->m_id == msgGame::kExitDialog && m_areTipsShown) {
        CrossFade();
        g_pScreenCaptureMgr->m_captures[0].m_bCut = true;
        m_isDone = true;
    }
}

/** gmLogicSinglesMatch::stateHelpTips::StartNextPoint @ 0x8210AA50 | size: 0x98 */
void gmLogicSinglesMatch::stateHelpTips::StartNextPoint() {
    SetNextState(kAnticipationCam);
    ChooseNextServer();
}
