/**
 * pong_net_round_robin.cpp — PongNetRoundRobinCoordinator
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net_round_robin.hpp"

#include "game/data/gd_game_data.hpp"
#include "game/network/pong_live_manager.hpp"
#include "game/match/match_score.hpp"
#include "game/network/net_io_bit_buffer.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_message_requester.hpp"
#include "game/network/pong_net_messages_session.hpp"
#include "game/network/pong_net_session_gamers.hpp"
#include "game/network/pong_net_spectator_client.hpp"
#include "game/network/pong_net_statistics.hpp"
#include "game/network/pong_network.hpp"
#include "game/pong_shell.hpp"
#include "rage/debug_log.h"
#include "rage/network/rl_gamer.hpp"
#include "rage/sys_param.hpp"
#include "xam/xapi.h"

extern "C" {
sysParam PARAM_alwayswritestats("alwayswritestats");    // @ 0x825D0FC8
}

using rage::datBitBuffer;

namespace {

constexpr int kMatchSession = 0;
constexpr int kSpectatorSession = 1;

// In the session manager
// In a gamer

// Events. The names are conclusions from the use here.

int32_t GetOwnIndex() {
    return g_pLiveManager->m_sessions[0].m_ownPlayer;
}

int32_t& OpponentIndex() {
    return g_pLiveManager->m_opponentPlayer;
}

bool IsMatchOver() {
    return GetMatch()->IsMatchOver();
}

/** Describes the running match. @ 0x823A01B0 | size: 0x238 */
netMatchScore GetLocalMatchScore(bool isFinal) {
    netMatchScore score;
    score.m_match = GetTournamentMatch(GetLocalGamer());
    const bool isLocalPlayerHome = PlayerRemoteFlag(FindPlayer(0)) == 0;

    // The local player is the first one in the match.
    const auto& match = *GetMatch();
    const int home = isLocalPlayerHome ? 0 : 1;
    const int away = 1 - home;
    score.m_gameCount = match.m_games[0] + match.m_games[1];
    for (int game = 0; game < 8; ++game) {
        score.m_homePoints[game] = match.m_gamePoints[home][game];
        score.m_awayPoints[game] = match.m_gamePoints[away][game];
    }
    score.m_homeGames = match.m_games[home];
    score.m_awayGames = match.m_games[away];
    score.m_homePlayer = static_cast<int16_t>(isLocalPlayerHome ? GetOwnIndex() : OpponentIndex());
    score.m_awayPlayer = static_cast<int16_t>(isLocalPlayerHome ? OpponentIndex() : GetOwnIndex());

    if (isFinal) {
        const int32_t winner = match.m_matchWinner;
        if (winner == 0 || winner == 1) {
            score.m_result = winner == home ? netMatchScore::kHomeWon : netMatchScore::kAwayWon;
        } else {
            score.m_result = netMatchScore::kTie;
        }
    }
    return score;
}

void LogTotals(const Gamer& gamer) {
    const Gamer::Totals& totals = gamer.m_totals;
    rage_DebugLog("WriteStats - Gamer:%s - yrWin=%d yrLoss=%d wkWin=%d wkLoss=%d", gamer.GetName(),
                  totals.m_yearlyWins, totals.m_yearlyLosses, totals.m_weeklyWins, totals.m_weeklyLosses);
}

} // namespace

/** PongNetRoundRobinCoordinator::~PongNetRoundRobinCoordinator @ 0x823A0438 | size: 0xA0 */
PongNetRoundRobinCoordinator::~PongNetRoundRobinCoordinator() {
    delete m_pData;
    m_pData = nullptr;
    SpectateRequest::End(m_pInternalRequest);
    SpectateRequest::End(m_pExternalRequest);
}

/** PongNetRoundRobinCoordinator::Reset @ 0x823A09B0 | size: 0x34 */
void PongNetRoundRobinCoordinator::Reset() {
    PongNetGameModeCoordinator::Reset();
    m_isFinalized = false;
}

// ─────────────────────────────────────────────────────────────────────────────
// Rounds
// ─────────────────────────────────────────────────────────────────────────────

/** PongNetRoundRobinCoordinator::Update @ 0x823A1E98 | size: 0x380 */
void PongNetRoundRobinCoordinator::Update() {
    PongNetGameModeCoordinator::Update();
    if (g_pLiveManager->IsLocalGamerWatching()) {
        UpdateExternalRequest(GetTickCount());
        return;
    }
    if (m_sessions[kMatchSession].m_state != SessionEntry::kStarted) {
        return;
    }
    UpdateFinalize();

    // The next round begins when everybody who is left is ready for it.
    pongLiveManager* const manager = g_pLiveManager;
    bool isEverybodyReady = true;
    for (int i = 0; i < manager->GetMemberCount(kMatchSession); ++i) {
        const Gamer* const gamer = manager->GetMember(kMatchSession, i);
        if (gamer != nullptr && !gamer->m_isReady && gamer->m_sessions[0].m_isMember &&
            !gamer->m_sessions[0].m_hasQuit) {
            isEverybodyReady = false;
            break;
        }
    }
    if (isEverybodyReady) {
        for (int i = 0; i < manager->GetMemberCount(kMatchSession); ++i) {
            if (Gamer* const gamer = manager->GetMember(kMatchSession, i)) {
                gamer->m_isReady = false;
            }
        }
        while (m_pData->IsRoundFinished() && !m_pData->IsFinished()) {
            m_pData->AdvanceRound();
            if (m_pData->IsFinished()) {
                AnnounceWinner();
            } else if (IsHost()) {
                StartRound();
            }
        }
    }
    if (m_pInternalRequest != nullptr) {
        UpdateInternalRequest(GetTickCount());
    }
}

void PongNetRoundRobinCoordinator::StartRound() {
    rage_DebugLog("Sending next round match messages...");
    for (int i = 0; i < m_pData->m_matchesPerRound; ++i) {
        const Match& match = m_pData->GetRound(m_pData->m_round)[i];
        rage_DebugLog("Sending next round match messages for match %s", match.m_label);
        StartMatch(match);
    }
}

void PongNetRoundRobinCoordinator::AnnounceWinner() {
    rage_DebugLog("**** REACHED THE END OF THE ROUND ROBIN TOURNAMENT ****");
    const int32_t winner = m_pData->GetWinner();
    rage_DebugLog("**** Round Robin Winner = %d %s ****", winner,
                  g_pLiveManager->IsKnownPlayer(kMatchSession, winner) ? g_pLiveManager->GetSessionGamer(kMatchSession, winner)->GetName()
                                                       : "Nobody (tie)!!!");
    PostEvent(msgNet::kTourneyFinished, kEventToEveryone, winner);
    if (winner == GetOwnIndex()) {
        PostEvent(msgGame::kTourneyWinner, kEventToEveryone);
    }
}

/** PongNetRoundRobinCoordinator::UpdateFinalize @ 0x823A2218 | size: 0x158 */
void PongNetRoundRobinCoordinator::UpdateFinalize() {
    if (m_isFinalized) {
        return;
    }
    // Rounds are counted ahead of time to see whether the end is known.
    const netRoundRobinData copy = *m_pData;
    while (m_pData->IsRoundFinished() && !m_pData->IsFinished()) {
        m_pData->AdvanceRound();
    }
    if (m_pData->IsFinished()) {
        rage_DebugLog("UpdateFinalize() -- Tournament outcome is known, write stats/scores!");
        WriteStats();
        WriteRelativeScores();
        g_pLiveManager->EndSession();
        m_isFinalized = true;
        rage_DebugLog("UpdateFinalize() -- Tournament finalized!!");
    }
    *m_pData = copy;
}

/** PongNetRoundRobinCoordinator::CanContinue @ 0x823A2868 | size: 0x110 */
bool PongNetRoundRobinCoordinator::CanContinue() const {
    if (IsFinished()) {
        return false;
    }
    if (m_pData->m_round < m_pData->m_roundCount - 1) {
        return true;
    }
    const int session = g_pLiveManager->IsLocalGamerWatching() ? kSpectatorSession : kMatchSession;
    for (int i = 0; i < m_pData->m_playerCount; ++i) {
        Gamer* gamer = g_pLiveManager->GetSessionGamer(session, i);
        if (gamer != nullptr && IsPlaying(gamer) &&
            !gamer->m_sessions[session].m_hasQuit) {
            return true;
        }
    }
    return false;
}

/** PongNetRoundRobinCoordinator::IsReadyToStart @ 0x823A09E8 | size: 0x160 */
bool PongNetRoundRobinCoordinator::IsReadyToStart() {
    constexpr int kInMatch = 5, kMatchEnds = 7;   // of kGamerStep; the names follow from the use
    if (!g_pLiveManager->IsLocalGamerWatching()) {
        return IsHost() && AreAllPlayersReady();
    }
    if (!IsWatchingPossible()) {
        return false;
    }
    Gamer* gamer = g_pLiveManager->GetSessionGamer(kSpectatorSession, GetLocalGamer()->m_watchedPlayer);
    return gamer != nullptr && GetGamerStep(gamer) >= kInMatch && GetGamerStep(gamer) < kMatchEnds;
}

/** PongNetRoundRobinCoordinator::StartSession @ 0x823A0B58 | size: 0x110 */
void PongNetRoundRobinCoordinator::StartSession() {
    if (IsHost()) {
        for (int player = 0; player < m_pData->m_playerCount; ++player) {
            const Match& match = m_pData->m_matches[m_pData->m_players[player].m_match];
            const int side = match.FindSide(player);
            if (side == 0) {
                SendNextMatch(player, match.m_players[1], false, match.m_index);
            } else if (side == 1) {
                SendNextMatch(player, match.m_players[0], true, match.m_index);
            }
        }
    }
    PongNetGameModeCoordinator::StartSession();
}

/** PongNetRoundRobinCoordinator::StartMatch @ 0x823A2E80 | size: 0x174 */
void PongNetRoundRobinCoordinator::StartMatch(const Match& match) {
    const int home = match.m_players[0];
    const int away = match.m_players[1];
    if (!match.IsFinished()) {
        SendNextMatch(home, away, false, match.m_index);
        SendNextMatch(away, home, true, match.m_index);
        return;
    }
    const bool hasHomeLeft = HasPlayerLeft(home);
    const bool hasAwayLeft = HasPlayerLeft(away);
    if (hasHomeLeft && hasAwayLeft) {
        rage_DebugLog("Match %s was unplayable -- nobody left to play it (home=%d, away=%d)", match.m_label, home, away);
    } else if (hasHomeLeft) {
        rage_DebugLog("Match %s was unplayable -- home player %d forfeit", match.m_label, home);
        SendNextMatch(away, home, false, match.m_index);
    } else if (hasAwayLeft) {
        rage_DebugLog("Match %s was unplayable -- away player %d forfeit", match.m_label, away);
        SendNextMatch(home, away, false, match.m_index);
    } else {
        rage_DebugLog("Match %s was unplayable but neither player foreit?? (home=%d, away=%d)", match.m_label, home, away);
    }
}

/** PongNetRoundRobinCoordinator::SendNextMatch @ 0x823A2FF8 | size: 0xD8 */
void PongNetRoundRobinCoordinator::SendNextMatch(int player, int opponent, bool isSenderHost, int match) {
    const PooledMessage<NextMatchMessage> message;
    message->m_match = match;
    message->m_opponentIndex = opponent;
    message->m_isSenderHost = isSenderHost;
    if (player == GetOwnIndex()) {
        OnNextMatch(*message);
        return;
    }
    Gamer* gamer = g_pLiveManager->GetSessionGamer(kMatchSession, player);
    if (gamer != nullptr && IsGamerConnected(gamer)) {
        SendReliableMessage(FindGamerConnection(gamer), *message);
    }
}

/** PongNetRoundRobinCoordinator::OnNextMatch @ 0x823A30D0 | size: 0xD0 */
void PongNetRoundRobinCoordinator::OnNextMatch(NextMatchMessage& message) {
    SetPlaying(GetLocalGamer(), true);
    if (g_pShell->m_bInFrontEnd) {   // set before the first round, says the debug text
        rage_DebugLog("HandleNextMatchMessage: Got first round next match message");
        PongNetGameModeCoordinator::OnNextMatch(message);
        return;
    }
    rage_DebugLog("HandleNextMatchMessage: Got a next match message");
    m_nextOpponent = message.m_opponentIndex;
    m_isNextSenderHost = message.m_isSenderHost;
    m_nextMatch = message.m_match;
    StartPendingMatch();
}

/** PongNetRoundRobinCoordinator::StartPendingMatch @ 0x823A2978 | size: 0x1B0 */
void PongNetRoundRobinCoordinator::StartPendingMatch() {
    rage_DebugLog("Advancing to next match in the tournament!");
    OpponentIndex() = m_nextOpponent;
    SetTournamentMatch(GetLocalGamer(), m_nextMatch);

    if (HasPlayerLeft(m_nextOpponent)) {
        rage_DebugLog("Next opponent %d has forfeit, sitting out this round.", m_nextOpponent);
        SendGamerReady(GetLocalGamer()->GetId());
    } else {
        gdGameData* const settings = GetMatchSettings();
        Gamer* opponent = g_pLiveManager->GetSessionGamer(kMatchSession, m_nextOpponent);
        Gamer* const local = GetLocalGamer();
#if TT_PLATFORM_XBOX360
        settings->SetCharacter(1, GetGamerCharacter(opponent), GetGamerVariation(opponent));
#else
        settings->SetCharacter(1, KnownCharacter(GetGamerCharacter(opponent), 0),
                               KnownVariation(GetGamerVariation(opponent), 0));
#endif
        settings->SetCharacter(0, GetGamerCharacter(local), GetGamerVariation(local));

        StartNextMatch(!m_isNextSenderHost);
        rage_DebugLog("Sending kTourneyNextMatchReady");
        PostEvent(msgNet::kTourneyNextMatchReady, kEventToEveryone);
    }
    m_nextOpponent = -1;
    m_isNextSenderHost = false;
    m_nextMatch = -1;
}

// ─────────────────────────────────────────────────────────────────────────────
// Events and messages
// ─────────────────────────────────────────────────────────────────────────────

/** PongNetRoundRobinCoordinator::OnEvent @ 0x823A04D8 | size: 0x4D8 */
bool PongNetRoundRobinCoordinator::OnEvent(const pongMessage& event) {
    if (PongNetGameModeCoordinator::OnEvent(event)) {
        return true;
    }
    switch (event.m_id) {
    case msgGame::kScoreUpdated:
        if (!g_pLiveManager->IsLocalGamerWatching()) {
            OnMatchScoreChanged(event.GetArgument() != 0);
        }
        return true;
    case msgNet::kRequestInternalSpectatorJoin:
        if (m_pInternalRequest == nullptr) {
            m_pInternalRequest = SpectateRequest::Begin(event.GetArgument());
            UpdateInternalRequest(GetTickCount());
        }
        return true;
    case msgNet::kRequestExternalSpectatorJoin:
    case msgNet::kSetSpectatorToFollow:
        if (m_pExternalRequest == nullptr) {
            WatchPeer(event.GetArgument());
        }
        return true;
    case msgNet::kTourneyFinished:
        if (IsHost()) {
            const int32_t winner = event.GetArgument();
            const PooledMessage<TournamentCompleteMessage> message;
            message->m_winner = static_cast<int8_t>(winner);
            SendToOtherSessionMembers(*message);
        }
        return true;
    default:
        return false;
    }
}

void PongNetRoundRobinCoordinator::OnMatchScoreChanged(bool isFinal) {
    if (!IsSpectator(GetLocalGamer())) {
        SendMatchScore(GetLocalMatchScore(isFinal));
    }
    if (isFinal) {
        SendGamerReady(GetLocalGamer()->GetId());
    }
}

/** Leaves the player who is watched and looks for one in the match of another member of the second session. */
void PongNetRoundRobinCoordinator::WatchPeer(int spectatorIndex) {
    rage_DebugLog("Requesting to spectate off of peer:%d", spectatorIndex);
    const int32_t watched = GetLocalGamer()->m_watchedPlayer;
    if (watched != -1) {
        if (Gamer* gamer = g_pLiveManager->GetSessionGamer(kSpectatorSession, watched)) {
            const PooledMessage<RemoveSpectatorMessage> message;
            SendReliableMessage(FindGamerConnection(gamer), *message);
        }
        UseSpectatorClient()->ResetPeerConnection(true, false);
    }
    Gamer* gamer = g_pLiveManager->GetSessionGamer(kSpectatorSession, spectatorIndex);
    if (gamer == nullptr) {
        return;
    }
    const int32_t match = GetTournamentMatch(gamer);
#if !TT_PLATFORM_XBOX360
    if (match >= netRoundRobinData::kMaxMatches) {   // the other console has sent it
        return;
    }
#endif
    if (match >= 0) {
        rage_DebugLog("Requesting to spectate off of peer:%d in match:%d", spectatorIndex, match);
        m_pExternalRequest = SpectateRequest::Begin(match);
        UpdateExternalRequest(GetTickCount());
    }
}

/** PongNetRoundRobinCoordinator::OnMessage @ 0x823A2370 | size: 0x408 */
int PongNetRoundRobinCoordinator::OnMessage(const rage::rlPeerDescriptor* from, int connection, datBitBuffer& buffer) {
    constexpr int kHeaderBits = 0x30;
    const int32_t type = buffer.GetMessageType();
    if (PongNetGameModeCoordinator::OnMessage(from, connection, buffer) == kHandled) {
        return kHandled;
    }
    if (buffer.m_numBits >= kHeaderBits) {
        buffer.m_readBit = kHeaderBits;
    }

    if (type == MatchScoreMessage::s_type.m_id) {
        const PooledMessage<MatchScoreMessage> message;
        message->Read(buffer);
        message->Print();
        SetMatchScore(message->m_score);
    } else if (type == DenySpectatorMessage::s_type.m_id) {
        if (m_pInternalRequest != nullptr) {
            m_pInternalRequest->Answer(SpectateRequest::kDenied, "Internal spectator request:%d denied");
        } else if (m_pExternalRequest != nullptr) {
            m_pExternalRequest->Answer(SpectateRequest::kDenied, "External spectate request:%d denied");
        }
    } else if (type == AcceptSpectatorMessage::s_type.m_id) {
        if (m_pInternalRequest != nullptr) {
            m_pInternalRequest->Answer(SpectateRequest::kAccepted, "Internal spectate request:%d accepted");
        } else if (m_pExternalRequest != nullptr) {
            m_pExternalRequest->Answer(SpectateRequest::kAccepted, "External spectate request:%d accepted");
        }
        const PooledMessage<AcceptSpectatorMessage> message;
        message->Read(buffer);
        message->Print();
        message->Use();
    } else if (type == RequestDataMessage::s_type.m_id) {
        const PooledMessage<RequestDataMessage> request;
        request->Read(buffer);
        if (request->m_messageType != RoundRobinDataMessage::s_type.m_id) {
            return kNotHandled;
        }
        const PooledMessage<RoundRobinDataMessage> message;
        message->m_time = GetFrameTime();
        message->m_roundRobin = *m_pData;
        SendReliableMessage(connection, *message);
    } else if (type == RoundRobinDataMessage::s_type.m_id) {
        const PooledMessage<RoundRobinDataMessage> message;
        message->Read(buffer);
        message->Print();
#if !TT_PLATFORM_XBOX360
        if (!message->m_roundRobin.IsValid()) {
            return kHandled;
        }
#endif
        *m_pData = message->m_roundRobin;
    } else {
        return kNotHandled;
    }
    return kHandled;
}

/** PongNetRoundRobinCoordinator::RequestGameModeData @ 0x823A2778 | size: 0x48 */
void PongNetRoundRobinCoordinator::RequestGameModeData() {
    m_pRequester->StartRequest(RoundRobinDataMessage::s_type.m_id, kSpectatorSession, {this, &OnTournamentData});
}

/** PongNetRoundRobinCoordinator::OnTournamentData @ 0x823A27C0 | size: 0x70 */
void PongNetRoundRobinCoordinator::OnTournamentData(void* coordinator, bool isReceived, int /*connection*/,
                                                    datBitBuffer* buffer) {
    if (isReceived) {
        const PooledMessage<RoundRobinDataMessage> message;
        message->Read(*buffer);
#if !TT_PLATFORM_XBOX360
        if (!message->m_roundRobin.IsValid()) {
            return;
        }
#endif
        *static_cast<PongNetRoundRobinCoordinator*>(coordinator)->m_pData = message->m_roundRobin;
    }
}

/** PongNetRoundRobinCoordinator::OnForfeit @ 0x823A31A0 | size: 0x140 */
void PongNetRoundRobinCoordinator::OnForfeit(ForfeitMatchMessage& message, bool isMessage) {
    if (g_pLiveManager->IsLocalGamerWatching()) {
        if (Gamer* gamer = g_pLiveManager->GetSessionGamer(kSpectatorSession, message.m_spectatorIndex)) {
            OnSpectatorForfeit(gamer);
        }
        return;
    }
#if !TT_PLATFORM_XBOX360
    if (static_cast<uint32_t>(message.m_matchIndex) >= netRoundRobinData::kMaxPlayers) {
        return;
    }
#endif
    PongNetGameModeCoordinator::OnForfeit(message, isMessage);
    const int32_t quitter = message.m_matchIndex;
    m_pData->SetForfeited(quitter);
    m_pData->UpdateRanks();
    if (quitter != GetOwnIndex()) {
        WriteQuitterStats(quitter);
        WriteRelativeScoreOf(quitter);
    }
    if (quitter != OpponentIndex() || !isMessage) {
        return;
    }
    if (IsMatchOver()) {
        rage_DebugLog("opponent quit -- but not signalling forfeit because match already ended");
    } else {
        PostEvent(msgNet::kOpponentForfeit, kEventToEveryone);
    }
}

/** PongNetRoundRobinCoordinator::OnSpectatorForfeit @ 0x823A3808 | size: 0x138 */
void PongNetRoundRobinCoordinator::OnSpectatorForfeit(Gamer* gamer) {
    PongNetGameModeCoordinator::OnSpectatorForfeit(gamer);
    if (GetTournamentMatch(gamer) != GetTournamentMatch(GetLocalGamer())) {
        rage_DebugLog("player:\"%s\" quit -- but not from match we're spectating", gamer->GetName());
    } else if (!IsMatchOver()) {
        PostEvent(msgNet::kOpponentForfeitSpectatorMode, SendNowUnlessLoading(), static_cast<int32_t>(FindGamerConnection(gamer)));
    }
    m_pData->SetForfeited(GetGamerValue(gamer, kSpectatorIndex));
    m_pData->UpdateRanks();
}

// ─────────────────────────────────────────────────────────────────────────────
// Watching
// ─────────────────────────────────────────────────────────────────────────────

/** PongNetRoundRobinCoordinator::UpdateInternalRequest @ 0x823A3940 | size: 0x2F4 */
void PongNetRoundRobinCoordinator::UpdateInternalRequest(uint32_t now) {
    UpdateSpectateRequest(m_pInternalRequest, SpectateKind::kInternal, &m_pData->m_matches[m_pInternalRequest->m_match],
                          now);
}

/** PongNetRoundRobinCoordinator::UpdateExternalRequest @ 0x823A32E0 | size: 0x528 */
void PongNetRoundRobinCoordinator::UpdateExternalRequest(uint32_t now) {
    if (m_pExternalRequest != nullptr) {
        UpdateSpectateRequest(m_pExternalRequest, SpectateKind::kExternal,
                              &m_pData->m_matches[m_pExternalRequest->m_match], now);
    }
    while (m_pData->IsRoundFinished() && !m_pData->IsFinished()) {
#if TT_PLATFORM_XBOX360
        m_pData->AdvanceRound();
#else
        if (!m_pData->AdvanceRound() && !m_pData->IsFinished()) {
            return;     // the numbers of rounds that were sent do not fit, this would never end
        }
#endif
        if (!m_pData->IsFinished()) {
            rage_DebugLog("**** ADVANCED TO ROUND %d OF THE ROUND ROBIN TOURNAMENT ****", m_pData->m_round);
            continue;
        }
        rage_DebugLog("**** REACHED THE END OF THE ROUND ROBIN TOURNAMENT ****");
        const int32_t winner = m_pData->GetWinner();
        rage_DebugLog("**** Round Robin Winner = %d %s ****", winner,
                      g_pLiveManager->IsKnownPlayer(kSpectatorSession, winner) ? g_pLiveManager->GetSessionGamer(kSpectatorSession, winner)->GetName()
                                                               : "Nobody (tie)!!!");
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Scores and statistics
// ─────────────────────────────────────────────────────────────────────────────

/** PongNetRoundRobinCoordinator::SendMatchScore @ 0x823A2B28 | size: 0xA0 */
void PongNetRoundRobinCoordinator::SendMatchScore(const netMatchScore& score) {
    SetMatchScore(score);
    rage_DebugLog("Broadcasting match scores to all");
    const PooledMessage<MatchScoreMessage> message;
    message->m_score = score;
    SendToAllMembers(*message);
}

/** PongNetRoundRobinCoordinator::SetMatchScore @ 0x823A2BC8 | size: 0x2B4 */
void PongNetRoundRobinCoordinator::SetMatchScore(const netMatchScore& score) {
    const int match = score.m_match;
    const int home = score.m_homePlayer;
    const int away = score.m_awayPlayer;
    const int32_t* homePoints = score.m_homePoints;
    const int32_t* awayPoints = score.m_awayPoints;
#if !TT_PLATFORM_XBOX360
    if (match < 0 || match >= netRoundRobinData::kMaxMatches) {
        return;
    }
#endif
    constexpr int kPointCount = netRoundRobinData::kMaxGames;
    const char* result = "INVALID!!!";
    switch (score.m_result) {
    case netMatchScore::kRunning:
        result = "on-going";
        break;
    case netMatchScore::kHomeWon:
        result = "homeWon";
        break;
    case netMatchScore::kAwayWon:
        result = "awayWon";
        break;
    case netMatchScore::kTie:
        result = "tie";
        break;
    }
    rage_DebugLog("HandleMatchScoreMessage: MatchIndex=%d: Name=%s, %d vs %d (%s) NumGames=%d", match,
                  m_pData->m_matches[match].m_label, home, away, result, score.m_gameCount);
    switch (score.m_result) {
    case netMatchScore::kHomeWon:
        rage_DebugLog("Received final score message for %d (won) vs %d (lost) ", home, away);
        m_pData->SetWinner(match, home, homePoints, kPointCount, score.m_homeGames);
        m_pData->SetLoser(match, away, awayPoints, kPointCount, score.m_awayGames);
        break;
    case netMatchScore::kAwayWon:
        rage_DebugLog("Received final score message for %d (lost) vs %d (won)", home, away);
        m_pData->SetWinner(match, away, awayPoints, kPointCount, score.m_awayGames);
        m_pData->SetLoser(match, home, homePoints, kPointCount, score.m_homeGames);
        break;
    case netMatchScore::kTie:
        rage_DebugLog("Received final score message for %d vs %d (tied)", home, away);
        m_pData->SetTied(match, away, awayPoints, kPointCount, score.m_awayGames);
        m_pData->SetTied(match, home, homePoints, kPointCount, score.m_homeGames);
        break;
    default:
        rage_DebugLog("Received intermediate score message for %d vs %d", home, away);
        m_pData->m_matches[match].SetPoints(home, homePoints, kPointCount, score.m_homeGames);
        m_pData->m_matches[match].SetPoints(away, awayPoints, kPointCount, score.m_awayGames);
        break;
    }
}

bool PongNetRoundRobinCoordinator::CanWriteStats() const {
    Gamer* local = GetLocalGamer();
    if (local == nullptr) {
        rage_DebugLog("WriteStats - done, stats not written because local user doesn't exist!!!");
        return false;
    }
    if (!g_pLiveManager->IsRankedMatch()) {
        rage_DebugLog("WriteStats - done, stats not written because it's not a Ranked Match");
        return false;
    }
    if (!GetSession(kMatchSession)->HasMember(local->GetId())) {
        rage_DebugLog("WriteStats - done, stats not written because you're not a member of this session!");
        return false;
    }
    if (!static_cast<const rage::rlGamer*>(local)->IsOnline()) {
        rage_DebugLog("WriteStats -- done, user is offline, can't end or write stats");
        return false;
    }
    return true;
}

/** The same checks as CanWriteStats, with messages of their own. */
bool PongNetRoundRobinCoordinator::CanWriteQuitterStats() const {
    Gamer* local = GetLocalGamer();
    if (local == nullptr) {
        rage_DebugLog("WriteStatsQuitter - done, stats not written because local user doesn't exist!!!");
        return false;
    }
    if (!g_pLiveManager->IsRankedMatch()) {
        rage_DebugLog("WriteStatsQuitter - done, stats not written because it's not a Ranked Match, or local player "
                      "already quit (loozer)!");
        return false;
    }
    if (!GetSession(kMatchSession)->HasMember(local->GetId())) {
        rage_DebugLog("WriteStatsQuitter - done, stats not written because you're not part of this session!");
        return false;
    }
    if (!static_cast<const rage::rlGamer*>(local)->IsOnline()) {
        rage_DebugLog("WriteStatsQuitter -- done, local user is offline, can't end or write stats");
        return false;
    }
    return true;
}

/** PongNetRoundRobinCoordinator::WriteFourPlayerWin @ 0x823A0C68 | size: 0x310 */
void PongNetRoundRobinCoordinator::WriteFourPlayerWin(Gamer* gamer) {
    TournamentStatsFor<live::kTournamentYearWins4> year;
    TournamentStatsFor<live::kTournamentWeekWins4> week;
    LogTotals(*gamer);
    const uint32_t yearPercentage = GetYearWinPercentage(*gamer, true);
    const uint32_t weekPercentage = GetWeekWinPercentage(*gamer, true);
    rage_DebugLog("Writing 4P Win Stats for (%s) - WinPctYr=%d WinPctWk=%d", gamer->GetName(), yearPercentage,
                  weekPercentage);

    year.Set(TournamentResult::kWonWithFourPlayers, yearPercentage);
    week.Set(TournamentResult::kWonWithFourPlayers, weekPercentage);
    WriteRows(gamer, {&year, &week});
}

/** PongNetRoundRobinCoordinator::WriteEightPlayerWin @ 0x823A0F78 | size: 0x310 */
void PongNetRoundRobinCoordinator::WriteEightPlayerWin(Gamer* gamer) {
    TournamentStatsFor<live::kTournamentYearWins8> year;
    TournamentStatsFor<live::kTournamentWeekWins8> week;
    LogTotals(*gamer);
    const uint32_t yearPercentage = GetYearWinPercentage(*gamer, true);
    const uint32_t weekPercentage = GetWeekWinPercentage(*gamer, true);
    rage_DebugLog("Writing 8P Win Stats for (%s) - WinPctYr=%d WinPctWk=%d", gamer->GetName(), yearPercentage,
                  weekPercentage);

    year.Set(TournamentResult::kWonWithEightPlayers, yearPercentage);
    week.Set(TournamentResult::kWonWithEightPlayers, weekPercentage);
    WriteRows(gamer, {&year, &week});
}

/** PongNetRoundRobinCoordinator::WriteLoss @ 0x823A1288 | size: 0x320 */
void PongNetRoundRobinCoordinator::WriteLoss(Gamer* gamer) {
    TournamentStatsFor<live::kTournamentYearLosses> year;
    TournamentStatsFor<live::kTournamentYearWinPercent> unusedYear;  // the original does not send these two
    TournamentStatsFor<live::kTournamentWeekLosses> week;
    TournamentStatsFor<live::kTournamentWeekWinPercent> unusedWeek;
    LogTotals(*gamer);
    const uint32_t yearPercentage = GetYearWinPercentage(*gamer, false);
    const uint32_t weekPercentage = GetWeekWinPercentage(*gamer, false);
    rage_DebugLog("Writing Loser Stats for (%s) - WinPctYr=%d WinPctWk=%d", gamer->GetName(), yearPercentage,
                  weekPercentage);

    year.Set(TournamentResult::kLost, yearPercentage);
    week.Set(TournamentResult::kLost, weekPercentage);
    WriteRows(gamer, {&year, &week});
}

/** PongNetRoundRobinCoordinator::WriteStats @ 0x823A15A8 | size: 0x2C0 */
void PongNetRoundRobinCoordinator::WriteStats() {
    rage_DebugLog("WriteStats - begin round robin stats update");
    if (!CanWriteStats()) {
        return;
    }
    const int playerCount = m_pData->m_playerCount;
    const bool isForced = PARAM_alwayswritestats.IsSet();
    const bool isForFour = playerCount == 4 || isForced;
    const bool isForEight = playerCount == 8;
    if (isForFour || isForEight) {
        for (int i = 0; i < playerCount; ++i) {
            const bool hasLeft = HasPlayerLeft(i);
            const bool hasWon = m_pData->FindPlayer(i)->m_rank == 0;
            Gamer* gamer = g_pLiveManager->GetSessionGamer(kMatchSession, i);
            if (gamer != nullptr && !hasLeft) {
                if (!hasWon) {
                    WriteLoss(gamer);
                } else if (isForFour) {
                    WriteFourPlayerWin(gamer);
                } else {
                    WriteEightPlayerWin(gamer);
                }
            }
        }
    }
    rage_DebugLog("WriteStats - done!");
}

/** PongNetRoundRobinCoordinator::WriteQuitterStats @ 0x823A1868 | size: 0x630 */
void PongNetRoundRobinCoordinator::WriteQuitterStats(int player) {
    rage_DebugLog("WriteStatsQuitter - someone quit, write their stats");
    if (!CanWriteQuitterStats()) {
        return;
    }
    TournamentStatsFor<live::kTournamentYearLosses> yearLosses;
    TournamentStatsFor<live::kTournamentYearDnf> yearQuits;
    TournamentStatsFor<live::kTournamentWeekLosses> weekLosses;
    TournamentStatsFor<live::kTournamentWeekDnf> weekQuits;
    Gamer* gamer = g_pLiveManager->GetSessionGamer(kMatchSession, player);
    if (gamer == nullptr) {
        rage_DebugLog("WriteStatsQuitter - invalid gamer, not writing");
        return;
    }
    LogTotals(*gamer);
    const uint32_t yearPercentage = GetYearWinPercentage(*gamer, false);
    const uint32_t weekPercentage = GetWeekWinPercentage(*gamer, false);
    rage_DebugLog("WriteStats - New WinPctYr=%d WinPctWk=%d", yearPercentage, weekPercentage);

    yearLosses.Set(TournamentResult::kQuit, yearPercentage);
    yearQuits.Set(TournamentResult::kQuit, yearPercentage);
    weekLosses.Set(TournamentResult::kQuit, weekPercentage);
    weekQuits.Set(TournamentResult::kQuit, weekPercentage);
    WriteRows(gamer, {&yearLosses, &yearQuits, &weekLosses, &weekQuits});
    rage_DebugLog("WriteStatsQuitter - done!");
}

/** PongNetRoundRobinCoordinator::WriteRelativeScores @ 0x823A3C38 | size: 0x3F4 */
void PongNetRoundRobinCoordinator::WriteRelativeScores() {
    if (GetLocalGamer()->m_sessions[0].m_hasQuit) {
        rage_DebugLog("WriteRelativeScore aborted -- local player already quit");
        return;
    }
    rage::rlStatsWriter writers[netRoundRobinData::kMaxPlayers];
    for (int i = 0; i < m_pData->m_playerCount; ++i) {
        Gamer* gamer = g_pLiveManager->GetSessionGamer(kMatchSession, i);
        const int32_t score = m_pData->m_playerCount - m_pData->FindPlayer(i)->m_rank - 1;
        if (HasPlayerLeft(i)) {
            const netCachedPlayer* const player = g_pLiveManager->FindCachedPlayer(i);
            rage_DebugLog("[Skipped Quitter!] Relative score for %s (peerIndex=%d) is %d",
                          player != nullptr ? player->m_name : "", i, score);
        } else {
            WriteRelativeScore(writers[i], gamer, score, i, i);
        }
    }

    rage_DebugLog("Begin writing relative scores...");
    bool isPending;
    do {
        isPending = false;
        for (int i = 0; i < m_pData->m_playerCount && !isPending; ++i) {
            writers[i].Update();
            isPending = writers[i].IsPending();
        }
    } while (isPending);
    rage_DebugLog("Finished writing relative scores...");
}

/** PongNetRoundRobinCoordinator::WriteRelativeScoreOf @ 0x823A4030 | size: 0x198 */
void PongNetRoundRobinCoordinator::WriteRelativeScoreOf(int player) {
    if (GetLocalGamer()->m_sessions[0].m_hasQuit) {
        rage_DebugLog("WriteRelativeScore aborted -- local player already quit");
        return;
    }
    Gamer* gamer = g_pLiveManager->GetSessionGamer(kMatchSession, player);
    if (gamer == nullptr) {
        return;
    }
#if !TT_PLATFORM_XBOX360
    if (m_pData->FindPlayer(player) == nullptr) {
        return;
    }
#endif
    rage::rlStatsWriter writer;
    WriteRelativeScore(writer, gamer, m_pData->m_playerCount - m_pData->FindPlayer(player)->m_rank - 1, player,
                       player);
    rage_DebugLog("Begin writing relative score...");
    do {
        writer.Update();
    } while (writer.IsPending());
    rage_DebugLog("Finished writing relative score...");
}
