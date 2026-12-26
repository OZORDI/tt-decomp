/**
 * singles_match_rally.cpp — the states of a match up to the end of a rally
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * m_hitter of the score is the player who has hit the ball last, until the ball
 * has bounced on the right side: the states that await a hit change it.
 */

#include "singles_match_states.hpp"
#include "game/ball/pong_ball.hpp"

#include <cfloat>

#include "game/data/player_slots.hpp"
#include "game/dialog/dialog_manager.hpp"
#include "game/drill/help_tips.hpp"
#include "game/message_names.hpp"
#include "game/network/pong_net_ball_hits.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "match_timing.hpp"
#include "game/pong_lerp_queue.hpp"
#include "game/match/event_targets.hpp"

struct pongPlayer;

extern void* g_pPlayerMgr;                      // @ 0x82606430  plrPlayerMgr

/** Whether the player serves. */
bool pongPlayer_IsServing(const pongPlayer* player);                        // @ 0x8218C690

using namespace matchLogic;

/** The ball has touched the net in this shot. */
uint8_t g_isNetGraze = 0;                       // @ 0x826063A3

// ── before the serve ────────────────────────────────────────────────────────

/** gmLogicSinglesMatch::stateInit::onEnterState @ 0x82107118 | size: 0x60 */
void gmLogicSinglesMatch::stateInit::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    Send(msgGame::kEnterInit, kEventSendNow);
    SetNextState(kPreMatchSync);
}

void gmLogicSinglesMatch::statePreMatchSync::Continue() {
    SetNextState(GetScore()->m_games[0] + GetScore()->m_games[1] > 0 ? kPreGame : kPreMatch);
}

/** gmLogicSinglesMatch::statePreMatchSync::onEnterState @ 0x82107178 | size: 0x78 */
void gmLogicSinglesMatch::statePreMatchSync::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    Continue();
}

/** gmLogicSinglesMatch::statePreMatchSync::onUpdate @ 0x82107210 | size: 0x40 */
void gmLogicSinglesMatch::statePreMatchSync::onUpdate() {
    Continue();
}

/** gmLogicSinglesMatch::statePreMatch::onEnterState @ 0x82107260 | size: 0x118 */
void gmLogicSinglesMatch::statePreMatch::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    m_pLogic->ResetMatch();
    m_pLogic->ResetPoints();
    GetScore()->m_isPointOver = false;

    // Tips about the last match are not shown any more. The dialog after a removed one is skipped.
    dialogManager* const pDialogs = g_pDialogManager;
    for (int i = 0; i < pDialogs->m_list.m_count; ++i) {
        if (pDialogs->m_list.m_pages[i].m_type == DIALOG_TYPE_POINT_TIP) {
            pDialogs->m_list.RemoveAt(i);
        }
    }
    pDialogs->DisableType(DIALOG_TYPE_POINT_TIP);
    for (int i = 0; i < g_pHelpTipsManager->m_tips.m_count; ++i) {
        g_pHelpTipsManager->m_tips.m_pData[i]->m_timesShown = 0;
    }

    g_pGameData->m_bPauseAllowed = true;
    g_canSkipCutScenes = true;
    Send(msgGame::kEnterPreMatch, kEventSendNow);
    Send(msgCS::kPlayCSMatchIntro, kEventSendNow);
}

/** gmLogicSinglesMatch::statePreMatch::OnMessage @ 0x82107378 | size: 0x58 */
void gmLogicSinglesMatch::statePreMatch::OnMessage(const pongMessage* message) {
    if (message->m_id == msgCS::kSceneEnd || message->m_id == msgCS::kSceneBypass) {
        SetNextState(kPreGame);
    }
}

/** gmLogicSinglesMatch::statePreGame::onEnterState @ 0x821073E8 | size: 0x140 */
void gmLogicSinglesMatch::statePreGame::onEnterState(int /*previousState*/) {
    GetMatchTiming()->Reset();
    stateBase::onEnterState(0);
    g_pGameData->m_bPauseAllowed = true;
    if (GetClient() != nullptr) {
        Send(msgNet::kResetMatchTimer, kEventSendNow, 0);
    }
    Send(msgGame::kEnterPreGame, kEventSendNow, 1);
    m_pLogic->ResetPoints();
    GetScore()->m_server = GetScore()->m_hitter = g_pGameData->m_bFarSide[0] ? 0 : 1;
    SetNextState(kAnticipationCam);
    PostGameMessagef(msgGame::kSetGames, kEventToEveryone, "ii", GetScore()->m_games[0], GetScore()->m_games[1]);
    GetReplay()->m_requestedState = gdReplayMgr::kStopped;
    for (pongBallHit& shot : g_playerShots) {
        shot.m_hit.m_isLockingEnabled = true;
        shot.m_hit.m_isLocked = true;
    }
    m_pLogic->m_reservedFlag = false;
    GetScore()->m_isPointOver = false;
    GetScore()->m_servesThisGame = -1;
}

/** gmLogicSinglesMatch::stateAnticipationCam::onEnterState @ 0x82107528 | size: 0x138 */
void gmLogicSinglesMatch::stateAnticipationCam::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    Send(msgGame::kEnterAnticipationCam, kEventSendNow);
    const AnticipationPlayer chosen = m_pLogic->ChooseAnticipationPlayer();
    if (chosen == kFirstPlayer || chosen == kSecondPlayer) {
        // The original asks for the player and does not use the answer: nobody is ever chosen below.
        const plrPlayerMgr* const pPlayers = static_cast<const plrPlayerMgr*>(g_pPlayerMgr);
        pongPlayer_IsServing(
            pPlayers->m_pPlayers[pPlayers->m_slotPlayers[0]]);
    }
    postPointDecision& anticipation = GetPostPointMgr()->m_anticipation;
    anticipation.Set(false, -1);
    if (anticipation.m_isChosen && anticipation.m_player >= 0) {
        g_cutSceneFocusPlayer = anticipation.m_player;
        PostGameMessagef(msgCS::kPlayCSAnticipationCam, kEventSendNow, "ii", anticipation.m_player,
                         m_pLogic->m_anticipationScene);
        GetPostPointMgr()->m_anticipation.m_hasStarted = true;
        return;
    }
    Send(msgGame::kExitAnticipationCam, kEventSendNow);
    SetNextState(kPrePreServe);
}

/** gmLogicSinglesMatch::stateAnticipationCam::OnMessage @ 0x82107660 | size: 0x90 */
void gmLogicSinglesMatch::stateAnticipationCam::OnMessage(const pongMessage* message) {
    if (message->m_id == msgCS::kSceneEnd || message->m_id == msgCS::kSceneBypass) {
        Send(msgGame::kExitAnticipationCam, kEventSendNow);
        SetNextState(kPrePreServe);
    }
}

/** gmLogicSinglesMatch::statePrePreServe::Reset @ 0x82107718 | size: 0x50 */
void gmLogicSinglesMatch::statePrePreServe::Reset() {
    m_isWaitShown = false;
    m_isFirstServe = GetScore()->m_servesThisGame == 0;
    g_isLet = false;
    g_replayRequestTime = FLT_MAX;
    g_pointEndTimeLeft = -1.0f;
}

/** gmLogicSinglesMatch::statePrePreServe::onEnterState @ 0x82107768 | size: 0x1C0 */
void gmLogicSinglesMatch::statePrePreServe::onEnterState(int /*previousState*/) {
    constexpr float kExtraTime = 0.5f;

    stateBase::onEnterState(0);
    ++GetScore()->m_servesThisGame;
    Reset();
    Send(msgNet::kEnableRemotePlyrPosUpdate, kEventSendNow);
    Send(msgGame::kEnterPrePreServe, kEventSendNow);
    m_pLogic->PrepareServe();
    Send(msgBall::kDisableCollideTable, kEventToEveryone);
    Send(msgBall::kDisableCollidePaddles, kEventToEveryone);
    GetScore()->m_hitter = GetScore()->m_server;
    if (!GetScore()->IsMatchOver()) {
        Send(GetScore()->m_server == 0 ? msgGame::kReadyServeA : msgGame::kReadyServeB, kEventSendNow);
    }
    GetScore()->m_rallyCount = 0;
    if (!GetScore()->m_bNoMessages) {
        PostGameMessagef(msgGame::kRallyCount, kEventSendNow, "i", 0);
    }
    GetScore()->m_isPointOver = false;

    SinglesNetworkClient* const pClient = GetClient();
    if (pClient == nullptr) {
        SetNextState(kPreServe);
        return;
    }
    NetPeerTiming& peer = GetMainClock()->m_peer;
    peer.Reset();
    peer.m_isEnabled = true;
    pClient->GetBallOwner().m_isLocked = false;
    if (pClient->m_state == SinglesNetworkClient::kHost) {
        pClient->SendForceMatchTimeSync(pClient->m_connection);
    }
    Sync(kPrePreServe, kExtraTime);
}

/** gmLogicSinglesMatch::statePrePreServe::onUpdate @ 0x82107948 | size: 0x138 */
void gmLogicSinglesMatch::statePrePreServe::onUpdate() {
    constexpr float kWarningLimit = 1.0f;

    const bool isWaiting = GetClient() != nullptr && GetClient()->IsSyncing();
    if (!isWaiting) {
        if (m_isWaitShown) {
            Send(msgGame::kDoneWaitingForPeerToFinishIntro, kEventSendNow);
        }
        SetNextState(GetClient() != nullptr ? kPreServeSpectatorSync : kPreServe);
        return;
    }
    const float limit = m_isFirstServe ? GetNetworkTuning()->m_introWaitWarningLimit : kWarningLimit;
    if (!m_isWaitShown && GetTimeInState() > limit) {
        Send(msgGame::kWaitingForPeerToFinishIntro, kEventSendNow);
        m_isWaitShown = true;
    }
}

/** gmLogicSinglesMatch::statePreServeSpectatorSyncState::onUpdate @ 0x82107AB8 | size: 0xD8 */
void gmLogicSinglesMatch::statePreServeSpectatorSyncState::onUpdate() {
    if (GetClient() == nullptr) {
        SetNextState(kPreServe);
        return;
    }
    for (const netSpectatorSync* pSync = GetClient()->m_spectatorSyncs.m_pFirst; pSync != nullptr;
         pSync = pSync->m_pNext) {
        if (pSync->m_startTime != FLT_MAX) {
            return;
        }
    }
    if (!(GetTimeInState() < GetNetworkTuning()->m_maxSpectatorJoinWindow)) {
        SetNextState(kPreServeSync);
    }
}

/** gmLogicSinglesMatch::statePreServeSync::onEnterState @ 0x82107BA0 | size: 0x88 */
void gmLogicSinglesMatch::statePreServeSync::onEnterState(int previousState) {
    constexpr float kExtraTime = 0.5f;
    stateBase::onEnterState(previousState);
    if (GetClient() != nullptr) {
        Sync(kPreServeSync, kExtraTime);
    } else {
        SetNextState(kPreServe);
    }
}

/** gmLogicSinglesMatch::statePreServeSync::onUpdate @ 0x82107C40 | size: 0x68 */
void gmLogicSinglesMatch::statePreServeSync::onUpdate() {
    if (GetClient() == nullptr || !GetClient()->IsSyncing()) {
        SetNextState(kPreServe);
    }
}

// ── the serve ───────────────────────────────────────────────────────────────

/** gmLogicSinglesMatch::statePreServe::onEnterState @ 0x82107CD0 | size: 0x80 */
void gmLogicSinglesMatch::statePreServe::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    GetReplay()->m_requestedState = gdReplayMgr::kStopped;
    EnableLightEffects();
    Send(msgGame::kEnterPreServe, kEventSendNow);
    GetScore()->m_isPointOver = false;
}

/** gmLogicSinglesMatch::statePreServe::OnMessage @ 0x82107D50 | size: 0x70 */
void gmLogicSinglesMatch::statePreServe::OnMessage(const pongMessage* message) {
    if (message->m_id == msgPlyr::kServeChargeStart) {
        GetMatchTiming()->m_time = 0.0f;
        GetMatchTiming()->m_lastTime = 0.0f;
    } else if (message->m_id == msgGame::kServeToss) {
        SetNextState(kServeToss);
    }
}

/** gmLogicSinglesMatch::stateServeToss::onEnterState @ 0x82107DC0 | size: 0x58 */
void gmLogicSinglesMatch::stateServeToss::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    if (GetClient() != nullptr) {
        Send(msgBall::kEnableCollidePaddles, kEventToEveryone);
    }
}

/** gmLogicSinglesMatch::stateServeToss::OnMessage @ 0x82107E38 | size: 0x1D0 */
void gmLogicSinglesMatch::stateServeToss::OnMessage(const pongMessage* message) {
    const uint16_t id = message->m_id;
    const int32_t hitter = GetScore()->m_hitter;
    if (IsOwnPaddle(id, hitter)) {
        Send(msgBall::kEnableCollideTable, kEventToEveryone);
        SetNextState(kServeHit);
        Send(msgBall::kDisableCollidePaddles, kEventToEveryone);
    } else if (id == msgBall::kAtApex && GetClient() == nullptr) {
        Send(msgBall::kEnableCollidePaddles, kEventToEveryone);
    } else if (IsEarlyRemotePaddle(id, hitter)) {
        m_pLogic->CatchUp();
    }
}

/** gmLogicSinglesMatch::stateServeHit::onEnterState @ 0x82108018 | size: 0x58 */
void gmLogicSinglesMatch::stateServeHit::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    m_pLogic->CountHit();
    TrackRollSound(true);
}

/** gmLogicSinglesMatch::stateServeHit::OnMessage @ 0x821080A0 | size: 0x258 */
void gmLogicSinglesMatch::stateServeHit::OnMessage(const pongMessage* message) {
    const uint16_t id = message->m_id;
    const int32_t hitter = GetScore()->m_hitter;
    if (IsOwnBounce(id, hitter)) {
        SetNextState(kServeBounce);
    } else if (IsEarlyRemotePaddle(id, hitter)) {
        m_pLogic->CatchUp();
    } else if (IsOtherBounce(id, hitter) || id == msgBall::kCollideNet || id == msgBall::kCollideUnknown ||
               id == msgBall::kFallingThroughFloorOfWorld || id == msgBall::kBeyondTableEnd ||
               id == msgBall::kBelowTable) {
        Send(msgGame::kServeFault, kEventSendNow, 0);
        ScorePoint(OtherPlayer(GetScore()->m_hitter), id);
    }
}

/** gmLogicSinglesMatch::stateServeBounce::OnMessage @ 0x82108340 | size: 0x368 */
void gmLogicSinglesMatch::stateServeBounce::OnMessage(const pongMessage* message) {
    const uint16_t id = message->m_id;
    const int32_t hitter = GetScore()->m_hitter;
    if (IsOtherBounce(id, hitter)) {
        Send(msgGame::kServeSuccess, kEventToEveryone);
        if (GetClient() != nullptr) {
            Send(msgBall::kEnableActivation, kEventSendNow);
        }
        SetNextState(kAwaitServeReturnHit);
    } else if (IsOwnBounce(id, hitter) || id == msgBall::kCollideUnknown ||
               id == msgBall::kFallingThroughFloorOfWorld || id == msgBall::kBeyondTableEnd ||
               id == msgBall::kBelowTable) {
        const uint32_t outcome = GetBallPrediction()->Outcome();
        const bool isMiss = (outcome & gdBallPredictData::kOutcomeKnown) != 0 &&
                            (outcome & gdBallPredictData::kOutcomeFault) != 0;
        if ((id == msgBall::kBeyondTableEnd || id == msgBall::kBelowTable) && !isMiss) {
            rage_DebugLog("Encountered fault condition, but the ball is not a miss -- ignoring");
            return;
        }
        Send(msgGame::kServeFault, kEventSendNow, 1);
        ScorePoint(OtherPlayer(GetScore()->m_hitter), id);
    } else if (id == msgBall::kCollideNet) {
        SetNextState(kHitNetServe);
    } else if (IsEarlyRemotePaddle(id, hitter)) {
        m_pLogic->CatchUp();
    }
}

/** gmLogicSinglesMatch::stateHitNetServe::OnMessage @ 0x821086E8 | size: 0x210 */
void gmLogicSinglesMatch::stateHitNetServe::OnMessage(const pongMessage* message) {
    const uint16_t id = message->m_id;
    const int32_t hitter = GetScore()->m_hitter;
    if (IsOwnBounce(id, hitter)) {
        Send(msgGame::kServeFault, kEventSendNow, 1);
        ScorePoint(OtherPlayer(GetScore()->m_hitter), id);
    } else if (IsOtherBounce(id, hitter)) {
        SetNextState(kLet);
    } else if (id == msgBall::kCollideUnknown || id == msgBall::kFallingThroughFloorOfWorld ||
               id == msgBall::kCollidePlayerHard || id == msgBall::kCollidePlayerSoft ||
               id == msgBall::kBeyondTableEnd || id == msgBall::kBelowTable) {
        Send(msgGame::kServeFault, kEventSendNow, 0);
        ScorePoint(OtherPlayer(GetScore()->m_hitter), id);
    }
}

/** The event target of the player who receives the serve. Asks for player 1, where OtherPlayer asks for player 0. */
static int TargetOfReceiver() {
    return 1 << (GetScore()->m_hitter == 1 ? 0 : 1);
}

/** gmLogicSinglesMatch::stateLet::onEnterState @ 0x82108928 | size: 0xD8 */
void gmLogicSinglesMatch::stateLet::onEnterState(int /*previousState*/) {
    constexpr float kDelay = 3.0f;              // a writable global @ 0x825C2EA0
    stateBase::onEnterState(0);
    g_isLet = true;
    Send(msgGame::kServeLet, TargetOfReceiver());
    g_postPointDelay = kDelay;
    SetNextState(GetClient() != nullptr ? kPointScoringSync : kPostPoint);
}

// ── stateRallyBase ──────────────────────────────────────────────────────────

/** gmLogicSinglesMatch::stateRallyBase::onExitState @ 0x82108A10 | size: 0x68 */
void gmLogicSinglesMatch::stateRallyBase::onExitState(int nextState) {
    stateBase::onExitState(nextState);
    if (nextState == kPointScoringSync && m_isPointDeclared) {
        PostGameMessagef(msgNet::kPointDeclared, kEventSendNow, "i", m_pointMessage);
    }
}

/**
 * gmLogicSinglesMatch::stateRallyBase::onUpdate @ 0x82108A78 | size: 0xD0
 *
 * Ends a rally that takes too long, at first only if the other machine has not
 * told about its hit.
 */
void gmLogicSinglesMatch::stateRallyBase::onUpdate() {
    if (GetClient() == nullptr) {
        return;
    }
    const float time = GetTimeInState();
    const float timeout = GetNetworkTuning()->m_ballRollingTimeout;
    const bool isOver = time > timeout && time < timeout * 2.0f ? GetClient()->IsHitMissing()
                                                                : time >= timeout * 2.0f;
    if (isOver) {
        m_isPointDeclared = true;
        ScorePoint(OtherPlayer(GetScore()->m_hitter), msgNet::kStateTimeOut);
    }
}

/** gmLogicSinglesMatch::stateRallyBase::OnPointDeclared @ 0x82109090 | size: 0x10 */
int gmLogicSinglesMatch::stateRallyBase::OnPointDeclared(const pongMessage* message) {
    m_pointMessage = kNoMessage;
    return stateBase::OnPointDeclared(message);
}

/** gmLogicSinglesMatch::stateRallyBase::EndsRally @ 0x82108B48 | size: 0x138 */
bool gmLogicSinglesMatch::stateRallyBase::EndsRally(const pongMessage* message, bool isFirstPlayer) {
    switch (message->m_id) {
    case msgBall::kPastPlayer:
    case msgBall::kCollidePlayerHard:
    case msgBall::kCollidePlayerSoft:
    case msgBall::kCollideUnknown:
    case msgBall::kFallingThroughFloorOfWorld:
    case msgBall::kBeyondTableEnd:
    case msgBall::kBelowTable:
    case msgNet::kTerminateRally:
        return true;
    case msgBall::kBounceTableA:
    case msgBall::kBounceTableB:
        return isFirstPlayer;
    default:
        return false;
    }
}

/** gmLogicSinglesMatch::stateRallyBase::NeedsBallOnOwnSide @ 0x82108C80 | size: 0x150 */
bool gmLogicSinglesMatch::stateRallyBase::NeedsBallOnOwnSide(const pongMessage* message, bool isFirstPlayer) const {
    const int32_t state = m_pMachine->m_currentState;
    switch (message->m_id) {
    case msgBall::kPastPlayer:
    case msgBall::kCollidePlayerHard:
    case msgBall::kCollidePlayerSoft:
        return true;
    case msgBall::kCollideUnknown:
        return state != kAwaitReturnHit;
    case msgBall::kBeyondTableEnd:
    case msgBall::kBelowTable:
        return !g_isNetGraze;
    case msgBall::kBounceTableA:
    case msgBall::kBounceTableB:
        return state != kAwaitReturnHit && state != kAwaitServeReturnHit && isFirstPlayer;
    default:
        return false;
    }
}

/** gmLogicSinglesMatch::stateRallyBase::TryDeclarePoint @ 0x82108DD0 | size: 0x2C0 */
void gmLogicSinglesMatch::stateRallyBase::TryDeclarePoint(const pongMessage* message) {
    if (GetClient() == nullptr || !GetClient()->IsHitMissing()) {
        return;
    }
    const NetBallHitManager* const pHits = GetBallHitManager();
    const bool isOwner =
        pHits->m_receivedHits.m_count > 0 ? pHits->m_hits.IsLastOf(1) : GetClient()->GetBallOwner().m_isOwner;
    if (!isOwner) {
        const char* const pName = GetMessageName(message->m_id);
        rage_DebugLog("Ignoring Scoring message %s %s Pending Hit", pName, FormatCurrentTime());
        return;
    }
    const char* const pName = GetMessageName(message->m_id);
    rage_DebugLog("Going to Scoring because %s %s", pName, FormatCurrentTime());

    const bool isFirstPlayer = GetScore()->m_hitter == 0;
    if (!EndsRally(message, isFirstPlayer)) {
        return;
    }
    if (NeedsBallOnOwnSide(message, isFirstPlayer)) {
        // Player 0 is the one of this machine; the other one declares what happens on his side.
        const float playerZ = g_pGameData->m_pPlayerMatrices[0]->m_aRows[3].z;
        const float ballZ = GetBall()->Position().z;
        if (!((playerZ < 0.0f && ballZ < 0.0f) || (playerZ > 0.0f && ballZ > 0.0f))) {
            return;
        }
    }
    m_isPointDeclared = true;
    m_pointMessage = message->m_id;
    AnnounceOwnPoint();
    ScorePoint(OtherPlayer(GetScore()->m_hitter), m_pointMessage);
}

// ── the states of a rally ───────────────────────────────────────────────────

/** Whether the ball is lost for the player who should hit it. */
static bool IsMissed(uint16_t message) {
    switch (message) {
    case msgBall::kBounceTableA:
    case msgBall::kBounceTableB:
    case msgBall::kPastPlayer:
    case msgBall::kCollidePlayerHard:
    case msgBall::kCollidePlayerSoft:
    case msgBall::kCollideUnknown:
    case msgBall::kFallingThroughFloorOfWorld:
    case msgNet::kTerminateRally:
        return true;
    default:
        return false;
    }
}

/** gmLogicSinglesMatch::stateAwaitServeReturnHit::onEnterState @ 0x82109318 | size: 0x70 */
void gmLogicSinglesMatch::stateAwaitServeReturnHit::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    ForgetPoint();
    GetScore()->m_hitter = OtherPlayer(GetScore()->m_hitter);
    Send(msgBall::kEnableCollidePaddles, kEventToEveryone);
}

/** gmLogicSinglesMatch::stateAwaitServeReturnHit::OnMessage @ 0x821090D0 | size: 0x1F8 */
void gmLogicSinglesMatch::stateAwaitServeReturnHit::OnMessage(const pongMessage* message) {
    if (IsMissed(message->m_id)) {
        if (GetClient() != nullptr) {
            TryDeclarePoint(message);
        } else {
            AnnounceOwnPoint();
            ScorePoint(OtherPlayer(GetScore()->m_hitter), message->m_id);
        }
    } else if (IsOwnPaddle(message->m_id, GetScore()->m_hitter)) {
        SetNextState(kReturnHit);
        Send(msgBall::kDisableCollidePaddles, kEventToEveryone);
    }
}

/** gmLogicSinglesMatch::stateAwaitServeReturnHit::AnnouncePoint @ 0x821092C8 | size: 0x40 */
void gmLogicSinglesMatch::stateAwaitServeReturnHit::AnnouncePoint() {
    Send(msgGame::kServeAce, TargetOfReceiver() | kEventSendNow);
}

/** The same code in the original as for stateAwaitServeReturnHit. */
void gmLogicSinglesMatch::stateAwaitReturnHit::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    ForgetPoint();
    GetScore()->m_hitter = OtherPlayer(GetScore()->m_hitter);
    Send(msgBall::kEnableCollidePaddles, kEventToEveryone);
}

/** gmLogicSinglesMatch::stateAwaitReturnHit::OnMessage @ 0x82109388 | size: 0x1D8 */
void gmLogicSinglesMatch::stateAwaitReturnHit::OnMessage(const pongMessage* message) {
    if (IsMissed(message->m_id)) {
        if (GetClient() != nullptr) {
            TryDeclarePoint(message);
        } else {
            ScorePoint(OtherPlayer(GetScore()->m_hitter), message->m_id);
        }
    } else if (IsOwnPaddle(message->m_id, GetScore()->m_hitter)) {
        SetNextState(kReturnHit);
        Send(msgBall::kDisableCollidePaddles, kEventToEveryone);
    }
}

/** gmLogicSinglesMatch::stateReturnHit::onEnterState @ 0x82109560 | size: 0x50 */
void gmLogicSinglesMatch::stateReturnHit::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    ForgetPoint();
    g_isNetGraze = false;
    m_pLogic->CountHit();
}

/** gmLogicSinglesMatch::stateReturnHit::OnMessage @ 0x821095E0 | size: 0x430 */
void gmLogicSinglesMatch::stateReturnHit::OnMessage(const pongMessage* message) {
    const uint16_t id = message->m_id;
    const int32_t hitter = GetScore()->m_hitter;
    if (IsOtherBounce(id, hitter)) {
        if (g_isNetGraze) {
            Send(hitter == 0 ? msgGame::kReturnNetGrazeA : msgGame::kReturnNetGrazeB, kEventToEveryone);
        }
        const int32_t receiver = OtherPlayer(GetScore()->m_hitter);
        if (g_pGameData->m_controlModes[receiver] == gdGameData::CONTROL_HUMAN && GetClient() != nullptr) {
            Send(msgBall::kEnableActivation, kEventSendNow);
        }
        SetNextState(kAwaitReturnHit);
    } else if (IsOwnBounce(id, hitter)) {
        if (g_isNetGraze) {
            Send(hitter == 0 ? msgGame::kReturnNetA : msgGame::kReturnNetB, kEventSendNow);
        }
        ScorePoint(OtherPlayer(GetScore()->m_hitter), id);
    } else if (IsEarlyRemotePaddle(id, hitter)) {
        m_pLogic->SetNextState(kAwaitReturnHit);
        m_pLogic->ApplyTransition();
        m_pLogic->SetNextState(kReturnHit);
        m_pLogic->ApplyTransition();
    } else if (id == msgBall::kCollideNet) {
        g_isNetGraze = true;
    } else if (id == msgBall::kBeyondTableEnd || id == msgBall::kBelowTable || id == msgBall::kCollidePlayerHard ||
               id == msgBall::kCollidePlayerSoft || id == msgBall::kCollideUnknown ||
               id == msgBall::kFallingThroughFloorOfWorld || id == msgNet::kTerminateRally) {
        if (GetClient() != nullptr) {
            TryDeclarePoint(message);
            return;
        }
        if (id == msgBall::kBeyondTableEnd || id == msgBall::kBelowTable) {
            Send(hitter == 0 ? msgGame::kReturnOutA : msgGame::kReturnOutB, kEventSendNow);
        }
        ScorePoint(OtherPlayer(GetScore()->m_hitter), id);
    }
}

/** gmLogicSinglesMatch::stateReturnHit::AnnounceOwnPoint @ 0x82109A10 | size: 0x48 */
void gmLogicSinglesMatch::stateReturnHit::AnnounceOwnPoint() {
    if (m_pointMessage == msgBall::kBeyondTableEnd || m_pointMessage == msgBall::kBelowTable) {
        Send(GetScore()->m_hitter == 0 ? msgGame::kReturnOutA : msgGame::kReturnOutB, kEventSendNow);
    }
}
