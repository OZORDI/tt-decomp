/**
 * spectator_match_states.cpp — the states of gmLogicSpectator
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "spectator_match_states.hpp"

#include <cfloat>

#include "game/network/pong_net_clock.hpp"
#include "game/network/pong_net_messages_match.hpp"
#include "game/network/pong_net_messages_rally.hpp"
#include "game/network/pong_net_tuning.hpp"
#include "game/pong_lerp_queue.hpp"
#include "game/screen_capture.hpp"
#include "graphics/fx_light_shaft.hpp"
#include "pong_overlays.hpp"
#include "game/match/event_targets.hpp"

extern void* g_pInlineCinematics;               // @ 0x82606424  pongInlineCinematics

using namespace matchLogic;

namespace {

/** The table of the score changes when it is not behind a loading screen. */
void SendUpdateScoreCard() {
    Send(msgGame::kUpdateScoreCard, pongnet::SendNowUnlessLoading());
}

/** `slots` are the control modes that go with the paddles A and B. They are swapped in the original after a serve. */
bool IsRemotePaddle(uint16_t message, int slotOfA, int slotOfB) {
    const int32_t* const modes = g_pGameData->m_controlModes;
    return (message == msgBall::kBouncePaddleA && modes[slotOfA] == gdGameData::CONTROL_REMOTE) ||
           (message == msgBall::kBouncePaddleB && modes[slotOfB] == gdGameData::CONTROL_REMOTE);
}
int32_t PlayerOfPaddle(uint16_t message) {
    return message == msgBall::kBouncePaddleA ? 0 : 1;
}

/** Neither player can hit any more, and nobody waits for him to. */
void UnlockHits() {
    for (netPlayerHitRecord& record : g_ballHitData) {
        record.m_isLockingEnabled = false;
        record.m_isLocked = true;
    }
}

void Swipe() {
    g_pScreenTransitions->Start(pongScrnTransitionMgr::TRANSITION_SWIPE, true);
}

}  // namespace

/** Expanded inline in the original. */
bool gmLogicSpectator::stateBase::IsNextServePending() const {
    return IsPending<SignalReadyToServeMessage>();
}

// ── before the match ────────────────────────────────────────────────────────

/** gmLogicSpectator::statePreInit::OnEnter @ 0x8238DAA8 | size: 0x48 */
void gmLogicSpectator::statePreInit::OnEnter(int previousState) {
    stateBase::OnEnter(previousState);
    m_pLogic->SetNextState(kInit);
    s_isLet = false;
}

/** gmLogicSpectator::stateInit::OnEnter @ 0x8238DB18 | size: 0xCC */
void gmLogicSpectator::stateInit::OnEnter(int previousState) {
    stateBase::OnEnter(previousState);
    m_pLogic->AttachClient();
    if (!m_pLogic->IsConnected()) {
        rage_DebugLog("MRB- Spectator match dead on arrival? Host cxn is invalid. Quitting match.");
        m_pLogic->Quit();
    } else if (GetClient()->m_isSpectating) {
        m_pLogic->SetNextState(kPreMatch);
    }
}

/** gmLogicSpectator::stateInit::OnUpdate @ 0x8238DBE8 | size: 0xDC */
void gmLogicSpectator::stateInit::OnUpdate() {
    if (m_pLogic->m_forfeit != kNoForfeit) {
        SendUpdateScoreCard();
        m_pLogic->AskAboutPeer(m_pLogic->m_forfeitWinner);
    } else if (m_pLogic->IsConnected() && GetClient()->m_isSpectating) {
        m_pLogic->SetNextState(kPreMatch);
    }
}

/** gmLogicSpectator::statePreMatch::OnEnter @ 0x8238DCC8 | size: 0xD0 */
void gmLogicSpectator::statePreMatch::OnEnter(int previousState) {
    stateBase::OnEnter(previousState);
    g_pGameData->m_bPauseAllowed = false;
    Send(msgGame::kEnterPreMatch, kEventSendNow);
    Send(msgNet::kResetMatchTimer, kEventSendNow, 0);
    GetScore()->m_isPointOver = false;
    for (netPlayerHitRecord& record : g_ballHitData) {
        record.m_isLockingEnabled = true;
        record.m_isLocked = true;
    }
    if (GetClient() != nullptr) {
        const bool hasMatchData = GetClient()->m_matchDataSync.m_state == netMatchDataSync::kReceived;
        m_pLogic->SetNextState(hasMatchData ? kPreGame : kPreGameSync);
    }
}

/** gmLogicSpectator::statePreGame::OnEnter @ 0x8238DDD8 | size: 0x180 */
void gmLogicSpectator::statePreGame::OnEnter(int previousState) {
    stateBase::OnEnter(previousState);
    g_pGameData->m_bPauseAllowed = true;
    Send(msgGame::kEnterSpectatorMode, kEventSendNow);
    if (previousState == kPreGameSync) {
        // The score has come with the match data.
        --GetScore()->m_servesThisGame;
        Send(msgGame::kEnterPreGame, kEventSendNow, 0);
    } else {
        GetScore()->m_servesThisGame = -1;
        Send(msgGame::kEnterPreGame, kEventSendNow, 1);
        m_pLogic->m_score = netScoreEvent();

        MatchScore* pScore = GetScore();
        pScore->m_points[0] = pScore->m_points[1] = 0;
        if (!pScore->m_bNoMessages) {
            PostGameMessagef(msgGame::kSetScores, kEventToEveryone, "ii", 0, 0);
            pScore = GetScore();
        }
        pScore->m_pointWinner = MatchScore::kNoWinner;
        const int32_t server = g_pGameData->m_bFarSide[0] ? 0 : 1;
        pScore->m_server = server;
        pScore->m_hitter = server;
        PostGameMessagef(msgGame::kSetGames, kEventToEveryone, "ii", pScore->m_games[0], pScore->m_games[1]);
    }
    GetReplay()->m_requestedState = gdReplayMgr::kStopped;
    GetScore()->m_isPointOver = false;
    m_pLogic->SetNextState(kPreServe);
}

// ── statePreGameSync ────────────────────────────────────────────────────────

/** Expanded inline in the original. */
void gmLogicSpectator::statePreGameSync::Request() {
    constexpr int kStatusAnimation = 2;

    if (pongnet::IsGameLoading(true)) {
        return;
    }
    m_isStatusShown = true;
    g_pShellContext->ShowStatus(-1, kStatusAnimation, "syncingSpectator");
    g_pScreenTransitions->CancelNext();
    ++g_pScreenCaptureMgr->m_onlinePauseCount;
    GetClient()->RequestMatchData();
}

/** gmLogicSpectator::statePreGameSync::OnEnter @ 0x8238DF90 | size: 0x188 */
void gmLogicSpectator::statePreGameSync::OnEnter(int previousState) {
    stateBase::OnEnter(previousState);
    m_isStatusShown = false;
    m_wasPauseAllowed = g_pGameData->m_bPauseAllowed;
    g_pGameData->m_bPauseAllowed = false;
    if (GetClient() != nullptr) {
        SendUpdateScoreCard();
        Request();
    }
}

/** gmLogicSpectator::statePreGameSync::OnUpdate @ 0x8238E258 | size: 0x29C */
void gmLogicSpectator::statePreGameSync::OnUpdate() {
    if (!m_pLogic->IsConnected()) {
        rage_DebugLog("MRB- Spectator match ended during sync state. Host cxn is invalid. Quitting match.");
        m_pLogic->Quit();
        return;
    }
    const netMatchDataSync& sync = GetClient()->m_matchDataSync;
    if (sync.m_state == netMatchDataSync::kReceived) {
        m_pLogic->SetNextState(kPreGame);
    } else if (sync.m_state != netMatchDataSync::kRequested) {
        // The game was still loading before.
        if (!m_isStatusShown) {
            Request();
        }
    } else if (sync.m_state == netMatchDataSync::kResetting && sync.m_acknowledgeTime != FLT_MAX) {
        // Never happens, as the state cannot be both. It would ask again after a while.
        const float waited = pongnet::GetMainClock()->GetTime() - sync.m_acknowledgeTime;
        if (waited >= pongnet::GetNetworkTuning()->m_loadingLockQueryResendTime && !pongnet::IsGameLoading(true)) {
            GetClient()->RequestMatchData();
        }
    }
}

/** gmLogicSpectator::statePreGameSync::OnExit @ 0x8238E118 | size: 0x13C */
void gmLogicSpectator::statePreGameSync::OnExit(int nextState) {
    stateBase::OnExit(nextState);
    statePreGameSync::Abort();
    g_pGameData->m_bPauseAllowed = m_wasPauseAllowed;
}

/** gmLogicSpectator::statePreGameSync::Abort @ 0x8238E530 | size: 0xF8 */
void gmLogicSpectator::statePreGameSync::Abort() {
    if (!m_isStatusShown) {
        return;
    }
    m_isStatusShown = false;
    g_pShellContext->ShowStatus(-1, -1, nullptr);
    if (g_pScreenCaptureMgr->m_onlinePauseCount > 0) {
        --g_pScreenCaptureMgr->m_onlinePauseCount;
    }
}

// ── the serve ───────────────────────────────────────────────────────────────

/** gmLogicSpectator::statePreServe::OnEnter @ 0x8238E628 | size: 0x1B4 */
void gmLogicSpectator::statePreServe::OnEnter(int previousState) {
    constexpr int32_t kWithPlaces = 2;

    stateBase::OnEnter(previousState);
    ++GetScore()->m_servesThisGame;
    g_pGameData->m_bPauseAllowed = true;
    Send(msgGame::kEnterPrePreServe, kEventSendNow);
    m_pLogic->SelectCameras(GetScore()->m_server);
    Send(msgBall::kDisableCollideTable, kEventToEveryone);
    Send(msgBall::kDisableCollidePaddles, kEventToEveryone);

    MatchScore* pScore = GetScore();
    pScore->m_hitter = pScore->m_server;
    if (!pScore->IsMatchOver()) {
        Send(pScore->m_server == 0 ? msgGame::kReadyServeA : msgGame::kReadyServeB, kEventSendNow);
        pScore = GetScore();
    }
    pScore->m_rallyCount = 0;
    if (!pScore->m_bNoMessages) {
        PostGameMessagef(msgGame::kRallyCount, kEventSendNow, "i", 0);
    }
    GetReplay()->m_requestedState = gdReplayMgr::kStopped;
    g_pLightShaftMgr->m_bEnabled = false;
    g_pLightGlowMgr->m_bEnabled = false;
    Send(msgGame::kEnterPreServe, kEventSendNow);

    if (SpectatorNetworkClient* const pClient = GetClient()) {
        pClient->m_queue.Clear();
        pongnet::NetPeerTiming& peer = pongnet::GetMainClock()->m_peer;
        peer.Reset();
        peer.m_isEnabled = true;
        if (pClient->m_matchDataKind == kWithPlaces) {
            pClient->PlacePlayers();
            pClient->ForgetMatchData();
        }
    }
    GetScore()->m_isPointOver = false;
}

/** gmLogicSpectator::statePreServe::OnMessage @ 0x8238E808 | size: 0x58 */
void gmLogicSpectator::statePreServe::OnMessage(const pongMessage* message) {
    if (message->m_id == msgPlyr::kServeAnimStart) {
        GetReplay()->StartRecording();
    } else if (message->m_id == msgGame::kServeToss) {
        SetNextState(kServeToss);
    }
}

/** gmLogicSpectator::stateServeToss::OnEnter @ 0x8238E870 | size: 0x74 */
void gmLogicSpectator::stateServeToss::OnEnter(int previousState) {
    stateBase::OnEnter(previousState);
    Send(msgBall::kEnableCollidePaddles, kEventToEveryone);
    if (GetReplay()->m_state != gdReplayMgr::kRecording) {
        rage_DebugLog("Replay manager still isn't recording when entering gmLogicSpectator::stateServeToss");
        GetReplay()->StartRecording();
    }
}

/** gmLogicSpectator::stateServeToss::OnMessage @ 0x8238E910 | size: 0x17C */
void gmLogicSpectator::stateServeToss::OnMessage(const pongMessage* message) {
    const uint16_t id = message->m_id;
    const int32_t hitter = GetScore()->m_hitter;
    if (IsOwnPaddle(id, hitter)) {
        Send(msgBall::kEnableCollideTable, kEventToEveryone);
        m_pLogic->SetNextState(kServeHit);
        Send(msgBall::kDisableCollidePaddles, kEventToEveryone);
    } else if (IsRemotePaddle(id, 1, 0)) {
        m_pLogic->CatchUp(PlayerOfPaddle(id));
    }
}

/** gmLogicSpectator::stateServeHit::OnEnter @ 0x8238EA90 | size: 0x58 */
void gmLogicSpectator::stateServeHit::OnEnter(int previousState) {
    stateBase::OnEnter(previousState);
    m_pLogic->CountHit();
    TrackRollSound(true);
}

/** gmLogicSpectator::stateServeHit::OnMessage @ 0x8238EB10 | size: 0x104 */
void gmLogicSpectator::stateServeHit::OnMessage(const pongMessage* message) {
    const uint16_t id = message->m_id;
    if (IsOwnBounce(id, GetScore()->m_hitter)) {
        SetNextState(kServeBounce);
    } else if (IsRemotePaddle(id, 1, 0)) {
        m_pLogic->CatchUp(PlayerOfPaddle(id));
    }
}

/** gmLogicSpectator::stateServeBounce::OnMessage @ 0x8238EC40 | size: 0x16C */
void gmLogicSpectator::stateServeBounce::OnMessage(const pongMessage* message) {
    const uint16_t id = message->m_id;
    if (IsOtherBounce(id, GetScore()->m_hitter)) {
        Send(msgGame::kServeSuccess, kEventToEveryone);
        SetNextState(kAwaitReturnHit);
    } else if (IsRemotePaddle(id, 0, 1)) {
        m_pLogic->CatchUp(PlayerOfPaddle(id));
    }
}

// ── the rally ───────────────────────────────────────────────────────────────

/** gmLogicSpectator::stateAwaitReturnHit::OnEnter @ 0x8238EDB0 | size: 0x50 */
void gmLogicSpectator::stateAwaitReturnHit::OnEnter(int previousState) {
    stateBase::OnEnter(previousState);
    GetScore()->m_hitter = OtherPlayer(GetScore()->m_hitter);
    Send(msgBall::kEnableCollidePaddles, kEventToEveryone);
}

/** gmLogicSpectator::stateAwaitReturnHit::OnMessage @ 0x8238EE28 | size: 0x98 */
void gmLogicSpectator::stateAwaitReturnHit::OnMessage(const pongMessage* message) {
    if (IsOwnPaddle(message->m_id, GetScore()->m_hitter)) {
        SetNextState(kReturnHit);
        Send(msgBall::kDisableCollidePaddles, kEventToEveryone);
    }
}

/** gmLogicSpectator::stateReturnHit::OnEnter @ 0x8238EEC0 | size: 0x40 */
void gmLogicSpectator::stateReturnHit::OnEnter(int previousState) {
    stateBase::OnEnter(previousState);
    m_hasHitNet = false;
    m_pLogic->CountHit();
}

/** gmLogicSpectator::stateReturnHit::OnMessage @ 0x8238EF00 | size: 0x24C */
void gmLogicSpectator::stateReturnHit::OnMessage(const pongMessage* message) {
    const uint16_t id = message->m_id;
    const int32_t hitter = GetScore()->m_hitter;
    if (IsOtherBounce(id, hitter)) {
        if (m_hasHitNet) {
            Send(hitter == 0 ? msgGame::kReturnNetGrazeA : msgGame::kReturnNetGrazeB, kEventToEveryone);
        }
        SetNextState(kAwaitReturnHit);
    } else if (IsOwnBounce(id, hitter)) {
        if (m_hasHitNet) {
            Send(hitter == 0 ? msgGame::kReturnNetA : msgGame::kReturnNetB, kEventToEveryone);
        }
    } else if (id == msgBall::kCollideNet) {
        m_hasHitNet = true;
    } else if (IsRemotePaddle(id, 0, 1)) {
        // The other player's hit has come before the bounce on his side.
        gmLogicSpectator* const pLogic = m_pLogic;
        pLogic->SetNextState(kAwaitReturnHit);
        pLogic->ApplyTransition();
        pLogic->SetNextState(kReturnHit);
        pLogic->ApplyTransition();
        pLogic->SyncRallyCount(PlayerOfPaddle(id));
    }
}

// ── the point ───────────────────────────────────────────────────────────────

/** gmLogicSpectator::stateScoring::OnEnter @ 0x8238F150 | size: 0x40 */
void gmLogicSpectator::stateScoring::OnEnter(int previousState) {
    stateBase::OnEnter(previousState);
    m_pLogic->AwardPoint();
    m_pLogic->SetNextState(kPostPoint);
}

/** Expanded inline in the original. */
bool gmLogicSpectator::statePostPoint::IsOver() {
    if (IsPending<PostPointExitMessage>()) {
        GetClient()->RemovePendingPostPointExit();
        return true;
    }
    return IsNextServePending();
}

/** gmLogicSpectator::statePostPoint::OnEnter @ 0x8238F1C0 | size: 0x160 */
void gmLogicSpectator::statePostPoint::OnEnter(int previousState) {
    stateBase::OnEnter(previousState);
    m_startTime = pongnet::GetMainClock()->GetTime();
    Send(msgGame::kEnterPostPoint, kEventSendNowToEveryone);
    EnableLightEffects();
    if (GetClient() != nullptr) {
        pongnet::GetMainClock()->m_peer.Reset();
        if (IsOver()) {
            Finish(true);
        } else {
            s_postPointDelay = m_pLogic->m_score.m_postPointDelay;
        }
    } else {
        s_postPointDelay = GetScore()->IsGameOver() && !GetScore()->m_isForfeited ? 5.0f : 1.0f;
    }
}

/** gmLogicSpectator::statePostPoint::OnUpdate @ 0x8238F388 | size: 0xD4 */
void gmLogicSpectator::statePostPoint::OnUpdate() {
    if ((GetClient() != nullptr && IsOver()) ||
        pongnet::GetMainClock()->GetTime() - m_startTime > s_postPointDelay) {
        Finish(true);
    }
}

/** gmLogicSpectator::statePostPoint::OnExit @ 0x8238F320 | size: 0x64 */
void gmLogicSpectator::statePostPoint::OnExit(int /*nextState*/) {
    if (m_pLogic->m_isSwipeWanted) {
        Swipe();
    }
}

/** gmLogicSpectator::statePostPoint::OnMessage @ 0x8238F480 | size: 0xD8 */
void gmLogicSpectator::statePostPoint::OnMessage(const pongMessage* message) {
    if (message->m_id == msgNet::kExitingPostPoint) {
        int32_t isSwipeWanted;
        Message_ReadArguments(message, "i", &isSwipeWanted);
        Finish(isSwipeWanted != 0);
    }
    if (message->m_id == msgUI::kGameWonComplete) {
        Finish(false);
    } else if (message->m_id == msgPlyr::kAnimFrozenAtEnd) {
        Finish(true);
    }
}

/** gmLogicSpectator::statePostPoint::Finish @ 0x8238F558 | size: 0x98 */
void gmLogicSpectator::statePostPoint::Finish(bool isSwipeWanted) {
    Send(msgGame::kExitPostPoint, kEventSendNowToEveryone, isSwipeWanted);
    TrackRollSound(false);
    m_pLogic->m_isSwipeWanted = isSwipeWanted;
    GetReplay()->m_requestedState = gdReplayMgr::kStopped;
    SetNextState(kPostPointCS);
}

// ── statePostPointCS ────────────────────────────────────────────────────────

/** Expanded inline in the original. */
bool gmLogicSpectator::statePostPointCS::IsMatchRunning() const {
    return GetClient() != nullptr && GetClient()->m_isSpectating && m_pLogic->m_forfeit == kNoForfeit;
}

/** Expanded inline in the original. */
bool gmLogicSpectator::statePostPointCS::IsReplayDecided() {
    return GetReplay()->m_isReplayDue || GetReplay()->m_isReplayRequested;
}

/** Expanded inline in the original. */
void gmLogicSpectator::statePostPointCS::LeaveIfDone() {
    if (m_isReplayDecided && m_isSceneOver && !m_hasLeft) {
        Leave();
    }
}

/** gmLogicSpectator::statePostPointCS::OnEnter @ 0x8238FB68 | size: 0x1EC */
void gmLogicSpectator::statePostPointCS::OnEnter(int previousState) {
    stateBase::OnEnter(previousState);
    if (GetClient() != nullptr) {
        g_canSkipCutScenes = false;
    }
    m_hasLeft = false;

    // The players may be past the scene already.
    bool isTooLate = false;
    if (IsMatchRunning()) {
        if (IsPending<EnteringReplayMessage>()) {
            GetClient()->RemovePendingEnteringReplay();
            isTooLate = true;
        } else if (IsNextServePending()) {
            isTooLate = true;
        }
        m_isReplayDecided = isTooLate || IsReplayDecided();
        m_isSceneOver = isTooLate;
    } else {
        m_isReplayDecided = true;
        m_isSceneOver = true;
    }

    Send(msgGame::kEnterPostPtCS, kEventSendNowToEveryone);
    if (GetPostPointMgr()->m_emote.m_isChosen && !isTooLate) {
        Send(GetScore()->IsMatchOver()  ? msgCS::kPlayCSPostMatch
             : GetScore()->IsGameOver() ? msgCS::kPlayCSPostGame
                                        : msgCS::kPlayCSPostPoint,
             kEventSendNowToEveryone);
    } else {
        m_isSceneOver = true;
    }
    LeaveIfDone();
}

/** gmLogicSpectator::statePostPointCS::OnUpdate @ 0x8238FD60 | size: 0x14C */
void gmLogicSpectator::statePostPointCS::OnUpdate() {
    if (!IsMatchRunning()) {
        rage_DebugLog("MRB- host cxn was reset or someone dropped. Forcing exit from  gmLogicSpectator::statePostPointCS()");
        m_isSceneOver = true;
        m_isReplayDecided = true;
    } else if (IsPending<EnteringReplayMessage>()) {
        GetClient()->RemovePendingEnteringReplay();
        m_isReplayDecided = true;
    } else if (IsNextServePending()) {
        m_isSceneOver = true;
        m_isReplayDecided = true;
    }
    if (!m_isReplayDecided && IsReplayDecided()) {
        m_isReplayDecided = true;
    }
    LeaveIfDone();
}

/** gmLogicSpectator::statePostPointCS::OnMessage @ 0x8238FEB0 | size: 0x94 */
void gmLogicSpectator::statePostPointCS::OnMessage(const pongMessage* message) {
    switch (message->m_id) {
    case msgCS::kSceneEnd:
    case msgCS::kSceneBypass:
        m_isSceneOver = true;
        break;
    case msgNet::kSpecHostExitingPostPointCS:
        m_isReplayDecided = true;
        break;
    default:
        break;
    }
    LeaveIfDone();
}

/** gmLogicSpectator::statePostPointCS::Leave @ 0x8238FF70 | size: 0x60 */
void gmLogicSpectator::statePostPointCS::Leave() {
    m_hasLeft = true;
    Send(msgGame::kExitPostPtCS, kEventSendNow);
    SetNextState(kReplay);
    g_canSkipCutScenes = true;
}

// ── stateReplay ─────────────────────────────────────────────────────────────

/** gmLogicSpectator::stateReplay::OnEnter @ 0x8238F5F0 | size: 0x2D0 */
void gmLogicSpectator::stateReplay::OnEnter(int previousState) {
    stateBase::OnEnter(previousState);
    bool isShown;
    if (GetClient() != nullptr && IsPending<SkipReplayMessage>()) {
        GetClient()->RemovePendingSkipReplay();
        isShown = false;
    } else if (GetClient() != nullptr && IsNextServePending()) {
        isShown = false;
    } else {
        isShown = GetPostPointMgr()->m_replay.m_isChosen;
    }
    if (!GetReplay()->IsReady()) {
        rage_DebugLog("gmLogicSpectator::stateReplay - replay buffer is not done recording; skipping replay");
        isShown = false;
    }
    if (m_pLogic->m_isSwipeWanted) {
        if (isShown) {
            CrossFade();
        } else {
            Swipe();
        }
    }
    static_cast<pongInlineCinematics*>(g_pInlineCinematics)->Reset();
    gdBallPredictManager_ResetPrediction(g_pBallPredictManager, 1, "gmLogicSpectator::stateReplay::onEnterState");
    if (isShown) {
        StartReplay();
        m_isReplaying = true;
    } else {
        CancelReplayRequests();
        m_isReplaying = false;
        Leave();
    }
}

/** gmLogicSpectator::stateReplay::OnUpdate @ 0x8238F948 | size: 0xD4 */
void gmLogicSpectator::stateReplay::OnUpdate() {
    bool isOver = false;
    if (GetClient() != nullptr) {
        if (IsPending<SkipReplayMessage>()) {
            GetClient()->RemovePendingSkipReplay();
            isOver = true;
        }
        if (IsNextServePending()) {
            isOver = true;
        }
    }
    if (GetReplay()->IsFinished(0.0f) || isOver) {
        Leave();
        GetReplay()->m_requestedState = gdReplayMgr::kStopped;
    }
}

/** gmLogicSpectator::stateReplay::OnExit @ 0x8238F8C0 | size: 0x84 */
void gmLogicSpectator::stateReplay::OnExit(int nextState) {
    stateBase::OnExit(nextState);
    if (m_isReplaying && nextState == kPreServe) {
        CrossFade();
    }
}

/** gmLogicSpectator::stateReplay::OnMessage @ 0x8238FAE0 | size: 0x58 */
void gmLogicSpectator::stateReplay::OnMessage(const pongMessage* message) {
    if (message->m_id == msgGame::kRequestReplayBypass || message->m_id == msgNet::kSkipReplay) {
        GetReplay()->m_isTrimRequested = true;
    }
}

/** gmLogicSpectator::stateReplay::Leave @ 0x8238FA20 | size: 0xC0 */
void gmLogicSpectator::stateReplay::Leave() {
    if (GetScore()->IsGameOver()) {
        SetNextState(kPostGame);
    } else {
        SetNextState(kPreServe);
        ChooseNextServer();
    }
}

// ── the end ─────────────────────────────────────────────────────────────────

/** Expanded inline in the original. */
void gmLogicSpectator::statePostGame::FollowPlayers() {
    if (GetClient() == nullptr) {
        return;
    }
    if (IsPending<ExitPostGameMessage>()) {
        GetClient()->UsePendingExitPostGame();
    } else if (IsNextServePending()) {
        // The message has been missed.
        ExitPostGameMessage* const pMessage = ExitPostGameMessage::Allocate();
        pMessage->Use();
        pMessage->ReturnToPool();
    }
}

/** gmLogicSpectator::statePostGame::OnEnter @ 0x8238FFD0 | size: 0x108 */
void gmLogicSpectator::statePostGame::OnEnter(int previousState) {
    stateBase::OnEnter(previousState);
    Send(msgUI::kPostGameUIBegin, kEventSendNow);
    if (!g_pCutScenePlayer->m_isPlaying) {
        Send(msgCS::kPlayCSPostGameUI, kEventSendNow);
    }
    FollowPlayers();
}

/** gmLogicSpectator::statePostGame::OnUpdate @ 0x823900D8 | size: 0xC4 */
void gmLogicSpectator::statePostGame::OnUpdate() {
    FollowPlayers();
}

/** gmLogicSpectator::statePostGame::OnMessage @ 0x823901A0 | size: 0xB8 */
void gmLogicSpectator::statePostGame::OnMessage(const pongMessage* message) {
    if (message->m_id != msgUI::kPostGameUIEnd) {
        return;
    }
    if (GetScore()->IsMatchOver()) {
        SetNextState(kMatchEnded);
    } else {
        Send(msgGame::kGameComplete, kEventSendNow);
        Send(msgCS::kEndCurCutScene, kEventSendNow, 1);
        Send(msgGame::kSwitchSides, kEventSendNow);
        SetNextState(kPreGame);
    }
}

/** gmLogicSpectator::stateMatchEnded::OnEnter @ 0x82390280 | size: 0xF8 */
void gmLogicSpectator::stateMatchEnded::OnEnter(int previousState) {
    constexpr int32_t kQuitOnline = 4;

    stateBase::OnEnter(previousState);
    Send(msgGame::kEnterPostMatch, kEventSendNow);
    Send(msgNet::kLockMatchTimer, kEventSendNow);
    g_pGameData->m_quitReason = kQuitOnline;
    if (g_pGameData->m_gameType != gdGameData::GAME_ONLINE_EXHIBITION) {
        g_pGameData->m_bPauseAllowed = false;
    }
    g_pGameData->m_bShowRematchMenu = false;
    g_pGameData->m_bRematchChosen = false;
    g_pGameData->m_bCanResume = false;
    UnlockHits();
    if (GetScore()->m_isForfeited && g_pGameData->m_gameType != gdGameData::GAME_ONLINE_TOURNAMENT) {
        Send(msgGame::kMatchComplete, kEventSendNow, GetScore()->m_matchWinner);
    } else {
        Send(msgUI::kPostMatchUIBegin, kEventSendNow);
        Send(msgCS::kPlayCSPostMatchUI, kEventSendNow);
    }
}

/** gmLogicSpectator::stateMatchEnded::OnExit @ 0x82390378 | size: 0x50 */
void gmLogicSpectator::stateMatchEnded::OnExit(int nextState) {
    stateBase::OnExit(nextState);
    Send(msgCS::kEndCurCutScene, kEventSendNow, 1);
    Send(msgGame::kExitPostMatch, kEventSendNow);
}

/** gmLogicSpectator::stateMatchEnded::OnMessage @ 0x823903C8 | size: 0x7C */
void gmLogicSpectator::stateMatchEnded::OnMessage(const pongMessage* message) {
    if (message->m_id == msgUI::kPostMatchUIEnd || message->m_id == msgNet::kExitingSpectatorMode) {
        Send(msgGame::kMatchComplete, kEventSendNow, GetScore()->m_matchWinner);
    }
}

/** gmLogicSpectator::stateQuit::OnEnter @ 0x82390458 | size: 0xB4 */
void gmLogicSpectator::stateQuit::OnEnter(int previousState) {
    stateBase::OnEnter(previousState);
    m_time = 0.0f;
    m_isDone = false;
    Send(msgNet::kLockMatchTimer, kEventSendNow);
    if (g_pGameData->m_gameType == gdGameData::GAME_ONLINE_TOURNAMENT) {
        g_pGameData->m_bPauseAllowed = false;
        Send(msgUI::kJumpToPostNetTourney, kEventSendNow);
    }
    g_pGameData->m_bShowRematchMenu = false;
    g_pGameData->m_bRematchChosen = false;
    UnlockHits();
}

/** gmLogicSpectator::stateQuit::OnUpdate @ 0x82390510 | size: 0x74 */
void gmLogicSpectator::stateQuit::OnUpdate() {
    constexpr float kDuration = 1.0f;

    m_time += pongnet::GetMainClock()->m_frameLength;
    if (m_time > kDuration) {
        m_isDone = true;
        Send(msgGame::kMatchComplete, kEventSendNow, GetScore()->m_matchWinner);
    }
}
