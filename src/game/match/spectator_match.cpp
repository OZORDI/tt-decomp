/**
 * spectator_match.cpp — gmLogicSpectator, the logic of a match that is only watched
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * What the states have in common. They are in spectator_match_states.cpp.
 */

#include "spectator_match_states.hpp"
#include "game/ball/pong_ball.hpp"

#include "game/data/gd_options_data.hpp"
#include "game/dialog/dialog_manager.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/pong_controls.hpp"
#include "rage/time_manager.hpp"
#include "game/match/event_targets.hpp"
#include "game/match/pong_message.hpp"
#include "game/cutscene/cutscene_manager.hpp"
#include "game/data/gd_game_data.hpp"

using namespace matchLogic;

float gmLogicSpectator::s_postPointDelay = 1.0f;    // @ 0x825C2DB8
bool  gmLogicSpectator::s_isLet = false;            // @ 0x82606672

// ── creation ────────────────────────────────────────────────────────────────

/** gmLogicSpectator::CreateStates @ 0x8238C230 | size: 0x630 */
void gmLogicSpectator::CreateStates(void* /*argument*/) {
    m_stateCount = kStateCount;
    m_pStates = new fsmState*[kStateCount];
    m_pStates[kPreInit] = new statePreInit(this);
    m_pStates[kInit] = new stateInit(this);
    m_pStates[kPreMatch] = new statePreMatch(this);
    m_pStates[kPreGame] = new statePreGame(this);
    m_pStates[kPreGameSync] = new statePreGameSync(this);
    m_pStates[kPreServe] = new statePreServe(this);
    m_pStates[kServeToss] = new stateServeToss(this);
    m_pStates[kServeBounce] = new stateServeBounce(this);
    m_pStates[kServeHit] = new stateServeHit(this);
    m_pStates[kAwaitReturnHit] = new stateAwaitReturnHit(this);
    m_pStates[kReturnHit] = new stateReturnHit(this);
    m_pStates[kScoring] = new stateScoring(this);
    m_pStates[kPostPoint] = new statePostPoint(this);
    m_pStates[kReplay] = new stateReplay(this);
    m_pStates[kPostPointCS] = new statePostPointCS(this);
    m_pStates[kPostGame] = new statePostGame(this);
    m_pStates[kMatchEnded] = new stateMatchEnded(this);
    m_pStates[kQuit] = new stateQuit(this);
    m_isSinglesMatch = true;
}

/** gmLogicSpectator::Reset @ 0x8238C860 | size: 0x88 */
void gmLogicSpectator::Reset() {
    fsmMachine::Reset();
    MatchData* const pScore = GetScore();
    pScore->m_hitter = -1;
    pScore->m_server = -1;
    pScore->m_pointWinner = MatchData::kNoWinner;
    pScore->Reset();
    m_score = netScoreEvent();
}

// ── network ─────────────────────────────────────────────────────────────────

/** gmLogicSpectator::AttachClient @ 0x8238CAF0 | size: 0x90 */
void gmLogicSpectator::AttachClient() {
    PongNet* const pNet = PongNet::Get();
    const bool isInUse = pNet->m_clientIndex == PongNet::kSpectator;
    m_pClient = static_cast<SpectatorNetworkClient*>(isInUse ? pNet->GetClient()
                                                             : pNet->SetClient(PongNet::kSpectator));
    if (!isInUse || !m_pClient->m_isActive) {
        m_pClient->Start(this, NetworkClient::kSpectator);
    }
}

/** Expanded inline in the original. */
bool gmLogicSpectator::IsConnected() const {
    return m_pClient != nullptr && m_pClient->m_connection != NetworkClient::kNoConnection;
}

/**
 * gmLogicSpectator::ChooseServer @ 0x8238CE10 | size: 0xFC
 *
 * The serve changes after a number of points and with every game. Which of the two
 * players began depends on which one this machine calls the host.
 */
void gmLogicSpectator::ChooseServer() {
    constexpr int32_t kWithPlaces = 2;      // SpectatorNetworkClient::m_matchDataKind
    constexpr int32_t kFiveServes = 1;      // gdOptionsValues::m_pointsPerServe

    if (m_pClient == nullptr || m_pClient->m_matchDataKind != kWithPlaces) {
        return;
    }
    MatchData* const pScore = GetScore();
    const int points = pScore->m_points[0] + pScore->m_points[1];
    const int games = pScore->m_games[0] + pScore->m_games[1];
    const int servesPerTurn = g_pOptionsData->m_values.m_pointsPerServe == kFiveServes ? 5 : 2;

    const bool isFirstTurn = points / servesPerTurn % 2 == 0;
    const bool isFirstGame = games % 2 == 0;
    bool isBeginner = isFirstTurn == isFirstGame;
    if (!g_pGameData->m_bHost) {
        isBeginner = !isBeginner;
    }
    pScore->m_server = isBeginner ? 0 : 1;
}

/** gmLogicSpectator::OnScore @ 0x8238D550 | size: 0x3C */
void gmLogicSpectator::OnScore(gmLogicSpectator* logic, const netScoreEvent* score) {
    logic->m_score = *score;
    Send(msgNet::kSpectatorReceivedScoreData, kEventSendNow);
}

// ── update ──────────────────────────────────────────────────────────────────

/** gmLogicSpectator::Update @ 0x8238C1E0 | size: 0x50 */
void gmLogicSpectator::Update() {
    if (m_pClient != nullptr) {
        m_pClient->Update();
    }
    fsmMachine::Update();
}

/** gmLogicSpectator::OnBeforeUpdate @ 0x8238C0E8 | size: 0xB4 */
void gmLogicSpectator::OnBeforeUpdate() {
    m_matchTime += g_timeManager.m_realFrameTime;
    g_pGameData->m_logicTime = m_matchTime;
    g_pGameData->m_bCanResume =
        g_pGameData->m_bTimedPoints &&
        (GetScore()->m_isTimeExpired || GetScore()->IsMatchOver() || m_forfeit != kNoForfeit);
}

/** gmLogicSpectator::OnAfterUpdate @ 0x8238C1A0 | size: 0x40 */
void gmLogicSpectator::OnAfterUpdate() {
    if (m_forfeit != kNoForfeit && m_currentState >= kPreMatch && m_currentState < kScoring) {
        AskAboutPeer(m_forfeitWinner);
    }
}

/** gmLogicSpectator::onIsStateChangeOK @ 0x8238C958 | size: 0x94 */
bool gmLogicSpectator::onIsStateChangeOK(int state) {
    if (state >= m_stateCount) {
        return false;
    }
    if ((m_forfeit != kNoForfeit && state == kPostPoint) || state == kScoring) {
        return true;
    }
    const gmLogic::stateBase* const pState = FindState();
    return pState != nullptr ? pState->CanTransitionTo(state) : state == kInit;
}

/** gmLogicSpectator::Abort @ 0x8238C8E8 | size: 0x6C */
void gmLogicSpectator::Abort() {
    static_cast<gmLogic::stateBase*>(m_pStates[m_currentState])->Abort();
    if (m_pClient != nullptr) {
        m_pClient->Reset();
        m_pClient = nullptr;
    }
}

// ── messages ────────────────────────────────────────────────────────────────

/** Whether this gamer is in a match, according to what the session knows of him. */
static bool IsLocalGamerInMatch() {
    constexpr int32_t kFirst = 5, kLast = 6;    // of GetGamerStep
    return GetGamerStep(GetLocalGamer()) >= kFirst &&
           GetGamerStep(GetLocalGamer()) <= kLast;
}

/** gmLogicSpectator::OnMessage @ 0x8238D660 | size: 0x32C */
void gmLogicSpectator::OnMessage(const pongMessage* message) {
    gmLogic::stateBase* const pState = FindState();
    switch (message->m_id) {
    case msgGame::kServeLet:
        s_isLet = true;
        break;
    case msgGame::kQuitSpectator:
        SetNextState(kQuit);
        break;
    case msgNet::kOpponentForfeitSpectatorMode:
        if (IsLocalGamerInMatch() && IsConnected()) {
            int32_t connection;
            message->ReadArguments("i", &connection);
            m_forfeit = kOpponentForfeit;
            m_forfeitWinner = connection == m_pClient->m_connection ? 1 : 0;
        }
        break;
    case msgNet::kOpponentDropSpectatorMode:
        if (IsLocalGamerInMatch()) {
            int32_t winner, isForfeit;
            message->ReadArguments("ii", &winner, &isForfeit);
            if (isForfeit != 0) {
                m_forfeit = winner != 0 ? kDroppedSecondWins : kDroppedFirstWins;
                m_forfeitWinner = winner != 0 ? 1 : 0;
            }
        }
        break;
    case msgNet::kSpectatorReceivedScoreData:
        SetNextState(kScoring);
        break;
    case msgGame::kExitGameState:
        if (m_forfeit != kNoForfeit) {
            rage_DebugLog("MRB- Clearing stale forfeit flag... (kExitGameState)");
            m_forfeit = kNoForfeit;
        }
        break;
    default:
        break;
    }

    if (pState != nullptr) {
        pState->OnMessage(message);
    }
    if (m_pClient != nullptr) {
        m_pClient->OnEvent(*message);
    }
}

// ── hits ────────────────────────────────────────────────────────────────────

/** gmLogicSpectator::CatchUp @ 0x8238D2D0 | size: 0xDC */
void gmLogicSpectator::CatchUp(int32_t player) {
    if (m_currentState == kServeToss) {
        SetNextState(kServeHit);
        ApplyTransition();
    }
    if (m_currentState == kServeHit) {
        SetNextState(kServeBounce);
        ApplyTransition();
    }
    if (m_currentState == kServeBounce) {
        SetNextState(kAwaitReturnHit);
        ApplyTransition();
    }
    SetNextState(kReturnHit);
    ApplyTransition();
    SyncRallyCount(player);
}

/** gmLogicSpectator::SyncRallyCount @ 0x8238D3B0 | size: 0x7C */
void gmLogicSpectator::SyncRallyCount(int32_t player) {
    MatchData* const pScore = GetScore();
    const int32_t count = g_playerShots[player].m_hit.m_rallyCount + 1;
    if (pScore->m_rallyCount != count) {
        rage_DebugLog("SyncRallyCount: setting rally count from %d to %d", pScore->m_rallyCount, count);
        pScore->m_rallyCount = count;
        if (!pScore->m_bNoMessages) {
            PostGameMessagef(msgGame::kRallyCount, kEventSendNow, "i", count);
        }
    }
}

/** gmLogicSpectator::CountHit @ 0x8238D4D0 | size: 0x80 */
void gmLogicSpectator::CountHit() {
    const int32_t count = ++GetScore()->m_rallyCount;
    if (!GetScore()->m_bNoMessages) {
        PostGameMessagef(msgGame::kRallyCount, kEventSendNow, "i", count);
    }
    const char* const pTime = FormatCurrentTime();
    rage_DebugLog("Spectator Rally Count %d, time %s", GetScore()->m_rallyCount, pTime);
}

// ── points ──────────────────────────────────────────────────────────────────

/** gmLogicSpectator::ApplyScore @ 0x8238D590 | size: 0xCC */
void gmLogicSpectator::ApplyScore() {
    constexpr uint8_t kNobody = 0xFF;

    GetScore()->m_pointWinner = m_score.m_pointWinner == kNobody ? MatchData::kNoWinner : m_score.m_pointWinner;
    s_postPointDelay = m_score.m_postPointDelay;
    s_isLet = m_score.m_isLet;

    postPointDecision& replay = GetPostPointMgr()->m_replay;
    if (!replay.m_isFinal) {
        replay.m_isFinal = m_score.m_isReplayChosen;
        replay.m_player = -1;
        replay.m_isChosen = m_score.m_isReplayChosen;
        replay.m_isMade = true;
    }
    postPointDecision& emote = GetPostPointMgr()->m_emote;
    if (!emote.m_isFinal) {
        emote.m_isMade = true;
        emote.m_isChosen = m_score.m_isEmoteChosen;
        emote.m_player = m_score.m_emotePlayer;
        emote.m_isFinal = true;
    }
    if (m_score.m_isTimeExpired) {
        ExpireTimer();
    }
}

/** gmLogicSpectator::ExpireTimer @ 0x8238D430 | size: 0xA0 */
void gmLogicSpectator::ExpireTimer() {
    if (GetScore()->m_isTimeExpired) {
        return;
    }
    Send(msgGame::kTimeExpired, SendNowUnlessLoading());
    if (!IsGameLoading(false)) {
        Send(msgAudio::kTimerExpired, kEventSendNow);
    }
    GetScore()->m_isTimeExpired = true;
}

/** gmLogicSpectator::AwardPoint @ 0x8238CB80 | size: 0x290 */
void gmLogicSpectator::AwardPoint() {
    constexpr int32_t kTimedMatchGames = 7;     // more than that are not played

    GetScore()->m_isPointOver = true;
    ApplyScore();
    MatchData* pScore = GetScore();
    if (pScore->m_pointWinner == MatchData::kNoWinner) {
        return;
    }
    if (pScore->m_pointWinner == 0) {
        if (!pScore->m_isForfeited) {
            ++pScore->m_points[0];
        }
        if (!pScore->m_bNoMessages) {
            Send(msgGame::kPointScoredA, kEventSendNowToEveryone);
        }
    } else {
        ++pScore->m_points[1];
        if (!pScore->m_bNoMessages) {
            Send(msgGame::kPointScoredB, kEventSendNowToEveryone);
        }
    }
    if (!m_score.m_isReplayChosen) {
        CancelReplayRequests();
    }
    g_pGameData->m_gamePace[0] = 0.0f;
    g_pGameData->m_gamePace[1] = 0.0f;

    pScore = GetScore();
    const int32_t game = pScore->m_games[0] + pScore->m_games[1];
    if (game < MatchData::kGameSlots) {
        pScore->m_gamePoints[0][game] = pScore->m_points[0];
        pScore->m_gamePoints[1][game] = pScore->m_points[1];
    }
    pScore->SumPoints();

    if (pScore->IsGameOver()) {
        pScore->EndGame();
        if (g_pGameData->m_bTimedPoints && GetScore()->m_games[0] + GetScore()->m_games[1] >= kTimedMatchGames) {
            rage_DebugLog("MRB- Maximum games played limit (%d) was reached! Match Over. Calling Time Up.",
                          kTimedMatchGames);
            ExpireTimer();
        }
    } else {
        if (MidGame(this, pScore->m_pointWinner)) {
            Send(msgGame::kMidGame, kEventToEveryone);
        }
        if (GetScore()->IsDeuce()) {
            Send(msgGame::kDeuce, kEventToEveryone);
        }
        if (GetScore()->IsMatchPoint()) {
            Send(GetScore()->m_pointWinner == 0 ? msgGame::kMatchPointA : msgGame::kMatchPointB, kEventToEveryone);
        } else if (GetScore()->IsGamePoint()) {
            Send(GetScore()->m_pointWinner == 0 ? msgGame::kGamePointA : msgGame::kGamePointB, kEventToEveryone);
        }
    }
    PostGameMessagef(msgGame::kScoreUpdated, kEventSendNowToEveryone, "i", 0);

    // What the players' machines say counts.
    GetScore()->m_points[0] = m_score.m_points[0];
    GetScore()->m_points[1] = m_score.m_points[1];
}

// ── somebody leaves ─────────────────────────────────────────────────────────

/** Expanded inline in the original. */
void gmLogicSpectator::Quit() {
    constexpr int32_t kQuitOnline = 4;

    SetNextState(kQuit);
    Abort();
    ShowMatchExpired();
    g_pGameData->m_quitReason = kQuitOnline;
}

/** A dialog that the gamer can only close. */
static dialogRequest MakeDialogRequest(int32_t text) {
    constexpr int32_t kDialogType = 6, kPromptText = 3;

    dialogRequest request;
    request.m_type = kDialogType;
    request.m_dialogId = text;
    request.m_promptText = kPromptText;
    request.m_controller = g_pInputDataMgr->m_playerControllers[0];
    request.m_pausesGame = true;
    return request;
}

/** gmLogicSpectator::ShowMatchExpired @ 0x8238D190 | size: 0x140 */
void gmLogicSpectator::ShowMatchExpired() {
    constexpr int32_t kMatchExpiredText = 0xAE;

    rage_DebugLog("MRB- Spec match expired. Triggering post game ui cs");
    if (!g_pCutScenePlayer->m_isPlaying) {
        Send(msgCS::kPlayCSPostGameUI, kEventSendNow);
    }
    g_pDialogManager->Add(MakeDialogRequest(kMatchExpiredText), true, nullptr);
    g_pDialogManager->EnterDialogState();
}

/** gmLogicSpectator::AskAboutPeer @ 0x8238CF10 | size: 0x138 */
void gmLogicSpectator::AskAboutPeer(int32_t /*winner*/) {     // OnPeerDialogClosed reads the member instead
    constexpr int32_t kConnectionLostText = 0x9D;

    if (GetScore()->IsMatchOver() || m_requestedState == kQuit) {
        m_forfeit = kNoForfeit;
        return;
    }
    dialogRequest request = MakeDialogRequest(kConnectionLostText);
    request.m_callback = {this, reinterpret_cast<void*>(&OnPeerDialogClosed), nullptr, netCallback::kPlain};
    g_pDialogManager->Add(request, true, nullptr);
    g_pDialogManager->EnterDialogState();
}

/** gmLogicSpectator::OnPeerDialogClosed @ 0x8238D048 | size: 0x148 */
void gmLogicSpectator::OnPeerDialogClosed(gmLogicSpectator* logic) {
    if (logic->m_pClient != nullptr) {
        logic->m_pClient->Reset();
        logic->m_pClient = nullptr;
    }
    const int32_t winner = logic->m_forfeitWinner != 0 ? 1 : 0;
    CancelReplayRequests();
    GetScore()->m_isPointOver = true;
    GetScore()->m_matchWinner = winner;
    if (!GetScore()->m_bNoMessages) {
        Send(winner == 0 ? msgGame::kMatchWinnerA : msgGame::kMatchWinnerB, kEventToEveryone, -1);
    }
    GetScore()->m_isForfeited = true;
    Send(logic->m_forfeitWinner == 0 ? msgGame::kPointScoredA : msgGame::kPointScoredB, kEventSendNowToEveryone);
    PostGameMessagef(msgGame::kScoreUpdated, kEventSendNowToEveryone, "i", 1);
    logic->SetNextState(kPostPoint);
    logic->m_forfeit = kNoForfeit;
}

// ── stateBase ───────────────────────────────────────────────────────────────

/** gmLogicSpectator::stateBase::onEnterState @ 0x8238D9A8 | size: 0x70 */
void gmLogicSpectator::stateBase::onEnterState(int /*previousState*/) {
    const char* const pTime = FormatCurrentTime();
    rage_DebugLog("Entering Spectator state %s, time %s", GetName(), pTime);
}

/** gmLogicSpectator::stateBase::onExitState @ 0x8238DA18 | size: 0x70 */
void gmLogicSpectator::stateBase::onExitState(int /*nextState*/) {
    const char* const pTime = FormatCurrentTime();
    rage_DebugLog("Exiting Spectator state %s, time %s", GetName(), pTime);
}
