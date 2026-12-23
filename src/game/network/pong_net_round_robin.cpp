/**
 * pong_net_round_robin.cpp — PongNetRoundRobinCoordinator
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_round_robin.hpp"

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

extern "C" {
void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail
extern const char* g_optionAlwaysWriteStats[4];   // @ 0x825D0FC8 — name, value
}
extern void* g_pShell;                        // @ 0x825EAB30  the game loop

namespace xact {
uint32_t GetTickCountMs();                    // @ 0x82566F98
}
void pongLiveManager_EndSession(void* manager);   // @ 0x823ADD68
extern "C" bool xam_9608_g(const void* gamer);           // @ 0x82369608 — true if the gamer can use Live

using rage::netBitBuffer;

namespace pongnet {

namespace {

constexpr int kMatchSession = 0;
constexpr int kSpectatorSession = 1;

// In the session manager
constexpr int kOwnIndex = 0x1DBBC;       // of this machine in the first session
constexpr int kOpponentIndex = 0x1F4B4;  // in the first session, -1 without one
// In a gamer
constexpr int kIsMember = 0x1C1;         // of the first session
constexpr int kHasQuit = 0x1C2;
constexpr int kSessionFlagStride = 3;
constexpr int kIsReady = 0x1C6;          // from GamerReadyMessage
constexpr int kWatchedPlayer = 0x1D0;    // number in the second session, -1 without one

// Events. The names are conclusions from the use here.
constexpr int kLocalPlayerWonTournament = 0x859;
constexpr int kMatchScoreChanged = 0x864;
constexpr int kOpponentForfeited = 0x3820;
constexpr int kWatchedPlayerLeft = 0x3821;
constexpr int kWatchMatch = 0x382C;
constexpr int kNextMatchReady = 0x3831;   // "kTourneyNextMatchReady" in a debug text
constexpr int kTournamentOver = 0x3832;
constexpr int kWatchPeer = 0x3835;
constexpr int kWatchOtherPeer = 0x3839;

int32_t GetOwnIndex() {
    return Field<int32_t>(GetSessionManager(), kOwnIndex);
}

int32_t& OpponentIndex() {
    return Field<int32_t>(GetSessionManager(), kOpponentIndex);
}

bool IsMatchOver() {
    return static_cast<const MatchScore*>(GetMatch())->IsMatchOver();
}

/** Describes the running match. @ 0x823A01B0 | size: 0x238 */
netMatchScore GetLocalMatchScore(bool isFinal) {
    netMatchScore score;
    score.m_match = GetTournamentMatch(GetLocalGamer());
    const bool isLocalPlayerHome = PlayerRemoteFlag(FindPlayer(0)) == 0;

    // The local player is the first one in the match.
    const auto& match = *static_cast<const MatchScore*>(GetMatch());
    const int home = isLocalPlayerHome ? 0 : 1;
    const int away = 1 - home;
    score.m_gameCount = match.m_games[0] + match.m_games[1];
    for (int game = 0; game < 8; ++game) {
        score.m_homePoints[game] = match.m_unk24[home][game];
        score.m_awayPoints[game] = match.m_unk24[away][game];
    }
    score.m_homeGames = match.m_games[home];
    score.m_awayGames = match.m_games[away];
    score.m_homePlayer = static_cast<int16_t>(isLocalPlayerHome ? GetOwnIndex() : OpponentIndex());
    score.m_awayPlayer = static_cast<int16_t>(isLocalPlayerHome ? OpponentIndex() : GetOwnIndex());

    if (isFinal) {
        const int32_t winner = match.m_unk68;
        if (winner == 0 || winner == 1) {
            score.m_result = winner == home ? netMatchScore::kHomeWon : netMatchScore::kAwayWon;
        } else {
            score.m_result = netMatchScore::kTie;
        }
    }
    return score;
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
    if (IsLocalGamerWatching()) {
        UpdateExternalRequest(xact::GetTickCountMs());
        return;
    }
    if (m_sessions[kMatchSession].m_state != SessionEntry::kStarted) {
        return;
    }
    UpdateFinalize();

    // The next round begins when everybody who is left is ready for it.
    void* session = GetSession(kMatchSession);
    bool isEverybodyReady = true;
    for (SessionGamerNode* node = SessionGamerNode::First(session); node != nullptr; node = node->Next()) {
        void* gamer = node->GetGamer();
        if (gamer != nullptr && !Field<bool>(gamer, kIsReady) && Field<bool>(gamer, kIsMember) &&
            !Field<bool>(gamer, kHasQuit)) {
            isEverybodyReady = false;
            break;
        }
    }
    if (isEverybodyReady) {
        for (SessionGamerNode* node = SessionGamerNode::First(session); node != nullptr; node = node->Next()) {
            if (void* gamer = node->GetGamer()) {
                Field<bool>(gamer, kIsReady) = false;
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
        UpdateInternalRequest(xact::GetTickCountMs());
    }
}

void PongNetRoundRobinCoordinator::StartRound() {
    nop_8240E6D0("Sending next round match messages...");
    for (int i = 0; i < m_pData->m_matchesPerRound; ++i) {
        const Match& match = m_pData->GetRound(m_pData->m_round)[i];
        nop_8240E6D0("Sending next round match messages for match %s", match.m_label);
        StartMatch(match);
    }
}

void PongNetRoundRobinCoordinator::AnnounceWinner() {
    nop_8240E6D0("**** REACHED THE END OF THE ROUND ROBIN TOURNAMENT ****");
    const int32_t winner = m_pData->GetWinner();
    nop_8240E6D0("**** Round Robin Winner = %d %s ****", winner,
                 IsKnownPlayer(kMatchSession, winner) ? GamerName(GetSessionGamer(kMatchSession, winner))
                                                      : "Nobody (tie)!!!");
    PostEvent(kTournamentOver, kEvent80, winner);
    if (winner == GetOwnIndex()) {
        PostEvent(kLocalPlayerWonTournament, kEvent80);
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
        nop_8240E6D0("UpdateFinalize() -- Tournament outcome is known, write stats/scores!");
        WriteStats();
        WriteRelativeScores();
        pongLiveManager_EndSession(GetSessionManager());
        m_isFinalized = true;
        nop_8240E6D0("UpdateFinalize() -- Tournament finalized!!");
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
    const int session = IsLocalGamerWatching() ? kSpectatorSession : kMatchSession;
    for (int i = 0; i < m_pData->m_playerCount; ++i) {
        void* gamer = GetSessionGamer(session, i);
        if (gamer != nullptr && IsPlaying(gamer) &&
            !Field<bool>(gamer, kHasQuit + session * kSessionFlagStride)) {
            return true;
        }
    }
    return false;
}

/** PongNetRoundRobinCoordinator::IsReadyToStart @ 0x823A09E8 | size: 0x160 */
bool PongNetRoundRobinCoordinator::IsReadyToStart() {
    constexpr int kInMatch = 5, kMatchEnds = 7;   // of kGamerUnk41; the names follow from the use
    if (!IsLocalGamerWatching()) {
        return IsHost() && AreAllPlayersReady();
    }
    if (!IsWatchingPossible()) {
        return false;
    }
    void* gamer = GetSessionGamer(kSpectatorSession, Field<int32_t>(GetLocalGamer(), kWatchedPlayer));
    return gamer != nullptr && GetGamerUnk41(gamer) >= kInMatch && GetGamerUnk41(gamer) < kMatchEnds;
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
        nop_8240E6D0("Match %s was unplayable -- nobody left to play it (home=%d, away=%d)", match.m_label, home, away);
    } else if (hasHomeLeft) {
        nop_8240E6D0("Match %s was unplayable -- home player %d forfeit", match.m_label, home);
        SendNextMatch(away, home, false, match.m_index);
    } else if (hasAwayLeft) {
        nop_8240E6D0("Match %s was unplayable -- away player %d forfeit", match.m_label, away);
        SendNextMatch(home, away, false, match.m_index);
    } else {
        nop_8240E6D0("Match %s was unplayable but neither player foreit?? (home=%d, away=%d)", match.m_label, home, away);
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
    void* gamer = GetSessionGamer(kMatchSession, player);
    if (gamer != nullptr && IsGamerConnected(gamer)) {
        SendReliableMessage(FindGamerConnection(gamer), *message);
    }
}

/** PongNetRoundRobinCoordinator::OnNextMatch @ 0x823A30D0 | size: 0xD0 */
void PongNetRoundRobinCoordinator::OnNextMatch(NextMatchMessage& message) {
    constexpr int kUnk240 = 0x240;   // in the game loop; set before the first round, says a debug text
    SetPlaying(GetLocalGamer(), true);
    if (Field<bool>(g_pShell, kUnk240)) {
        nop_8240E6D0("HandleNextMatchMessage: Got first round next match message");
        PongNetGameModeCoordinator::OnNextMatch(message);
        return;
    }
    nop_8240E6D0("HandleNextMatchMessage: Got a next match message");
    m_nextOpponent = message.m_opponentIndex;
    m_isNextSenderHost = message.m_isSenderHost;
    m_nextMatch = message.m_match;
    StartPendingMatch();
}

/** PongNetRoundRobinCoordinator::StartPendingMatch @ 0x823A2978 | size: 0x1B0 */
void PongNetRoundRobinCoordinator::StartPendingMatch() {
    nop_8240E6D0("Advancing to next match in the tournament!");
    OpponentIndex() = m_nextOpponent;
    SetTournamentMatch(GetLocalGamer(), m_nextMatch);

    if (HasPlayerLeft(m_nextOpponent)) {
        nop_8240E6D0("Next opponent %d has forfeit, sitting out this round", m_nextOpponent);
        SendGamerReady(GamerId(GetLocalGamer()));
    } else {
        void* settings = GetMatchSettings();
        void* opponent = GetSessionGamer(kMatchSession, m_nextOpponent);
        Field<int32_t>(settings, 0x58) = Field<int32_t>(settings, 0x70) = GetGamerCharacter(opponent);
        Field<int32_t>(settings, 0x5C) = Field<int32_t>(settings, 0x74) = GetGamerUnk21(opponent);
        void* local = GetLocalGamer();
        Field<int32_t>(settings, 0x4C) = Field<int32_t>(settings, 0x64) = GetGamerCharacter(local);
        Field<int32_t>(settings, 0x50) = Field<int32_t>(settings, 0x68) = GetGamerUnk21(local);

        StartNextMatch(!m_isNextSenderHost);
        nop_8240E6D0("Sending kTourneyNextMatchReady");
        PostEvent(kNextMatchReady, kEvent80);
    }
    m_nextOpponent = -1;
    m_isNextSenderHost = false;
    m_nextMatch = -1;
}

// ─────────────────────────────────────────────────────────────────────────────
// Events and messages
// ─────────────────────────────────────────────────────────────────────────────

/** PongNetRoundRobinCoordinator::OnEvent @ 0x823A04D8 | size: 0x4D8 */
bool PongNetRoundRobinCoordinator::OnEvent(const pongGameEvent& event) {
    if (PongNetGameModeCoordinator::OnEvent(event)) {
        return true;
    }
    switch (event.m_id) {
    case kMatchScoreChanged:
        if (!IsLocalGamerWatching()) {
            OnMatchScoreChanged(event.GetArgument() != 0);
        }
        return true;
    case kWatchMatch:
        if (m_pInternalRequest == nullptr) {
            m_pInternalRequest = SpectateRequest::Begin(event.GetArgument());
            UpdateInternalRequest(xact::GetTickCountMs());
        }
        return true;
    case kWatchPeer:
    case kWatchOtherPeer:
        if (m_pExternalRequest == nullptr) {
            WatchPeer(event.GetArgument());
        }
        return true;
    case kTournamentOver:
        if (IsHost()) {
            const PooledMessage<TournamentCompleteMessage> message;
            message->m_unk08 = static_cast<int8_t>(event.GetArgument());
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
        SendGamerReady(GamerId(GetLocalGamer()));
    }
}

/** Leaves the player who is watched and looks for one in the match of another member of the second session. */
void PongNetRoundRobinCoordinator::WatchPeer(int spectatorIndex) {
    nop_8240E6D0("Requesting to spectate off of peer:%d", spectatorIndex);
    const int32_t watched = Field<int32_t>(GetLocalGamer(), kWatchedPlayer);
    if (watched != -1) {
        if (void* gamer = GetSessionGamer(kSpectatorSession, watched)) {
            const PooledMessage<RemoveSpectatorMessage> message;
            SendReliableMessage(FindGamerConnection(gamer), *message);
        }
        UseSpectatorClient()->ResetPeerConnection(true, false);
    }
    void* gamer = GetSessionGamer(kSpectatorSession, spectatorIndex);
    if (gamer == nullptr) {
        return;
    }
    const int32_t match = GetTournamentMatch(gamer);
    if (match >= 0) {
        nop_8240E6D0("Requesting to spectate off of peer:%d in match:%d", spectatorIndex, match);
        m_pExternalRequest = SpectateRequest::Begin(match);
        UpdateExternalRequest(xact::GetTickCountMs());
    }
}

/** PongNetRoundRobinCoordinator::OnMessage @ 0x823A2370 | size: 0x408 */
int PongNetRoundRobinCoordinator::OnMessage(void* unk, int connection, netBitBuffer& buffer) {
    constexpr int kHeaderBits = 0x30;
    const int32_t type = buffer.GetHeaderValue14();
    if (PongNetGameModeCoordinator::OnMessage(unk, connection, buffer) == kHandled) {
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
        *m_pData = message->m_roundRobin;
    } else {
        return kNotHandled;
    }
    return kHandled;
}

/** PongNetRoundRobinCoordinator::RequestGameModeData @ 0x823A2778 | size: 0x48 */
void PongNetRoundRobinCoordinator::RequestGameModeData() {
    m_pRequester->StartRequest(RoundRobinDataMessage::s_type.m_id, {this, &OnTournamentData});
}

/** PongNetRoundRobinCoordinator::OnTournamentData @ 0x823A27C0 | size: 0x70 */
void PongNetRoundRobinCoordinator::OnTournamentData(void* coordinator, bool isReceived, int /*connection*/,
                                                    netBitBuffer* buffer) {
    if (isReceived) {
        const PooledMessage<RoundRobinDataMessage> message;
        message->Read(*buffer);
        *static_cast<PongNetRoundRobinCoordinator*>(coordinator)->m_pData = message->m_roundRobin;
    }
}

/** PongNetRoundRobinCoordinator::OnForfeit @ 0x823A31A0 | size: 0x140 */
void PongNetRoundRobinCoordinator::OnForfeit(ForfeitMatchMessage& message, bool isMessage) {
    if (IsLocalGamerWatching()) {
        if (void* gamer = GetSessionGamer(kSpectatorSession, message.m_spectatorIndex)) {
            OnSpectatorForfeit(gamer);
        }
        return;
    }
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
        nop_8240E6D0("opponent quit -- but not signalling forfeit because match already ended");
    } else {
        PostEvent(kOpponentForfeited, kEvent80);
    }
}

/** PongNetRoundRobinCoordinator::OnSpectatorForfeit @ 0x823A3808 | size: 0x138 */
void PongNetRoundRobinCoordinator::OnSpectatorForfeit(void* gamer) {
    PongNetGameModeCoordinator::OnSpectatorForfeit(gamer);
    if (GetTournamentMatch(gamer) != GetTournamentMatch(GetLocalGamer())) {
        nop_8240E6D0("player:\"%s\" quit -- but not from match we're spectating", GamerName(gamer));
    } else if (!IsMatchOver()) {
        PostEvent(kWatchedPlayerLeft, EventTargetUnlessState8(), static_cast<int32_t>(FindGamerConnection(gamer)));
    }
    m_pData->SetForfeited(GetGamerValue(gamer, kSpectatorIndex));
    m_pData->UpdateRanks();
}

// ─────────────────────────────────────────────────────────────────────────────
// Watching
// ─────────────────────────────────────────────────────────────────────────────

/** PongNetRoundRobinCoordinator::UpdateInternalRequest @ 0x823A3940 | size: 0x2F4 */
void PongNetRoundRobinCoordinator::UpdateInternalRequest(uint32_t now) {
    if (m_pInternalRequest != nullptr) {
        UpdateSpectateRequest(m_pInternalRequest, SpectateKind::kInternal,
                              &m_pData->m_matches[m_pInternalRequest->m_match], now);
    }
}

/** PongNetRoundRobinCoordinator::UpdateExternalRequest @ 0x823A32E0 | size: 0x528 */
void PongNetRoundRobinCoordinator::UpdateExternalRequest(uint32_t now) {
    if (m_pExternalRequest != nullptr) {
        UpdateSpectateRequest(m_pExternalRequest, SpectateKind::kExternal,
                              &m_pData->m_matches[m_pExternalRequest->m_match], now);
    }
    while (m_pData->IsRoundFinished() && !m_pData->IsFinished()) {
        m_pData->AdvanceRound();
        if (!m_pData->IsFinished()) {
            nop_8240E6D0("**** ADVANCED TO ROUND %d OF THE ROUND ROBIN TOURNAMENT ****", m_pData->m_round);
            continue;
        }
        nop_8240E6D0("**** REACHED THE END OF THE ROUND ROBIN TOURNAMENT ****");
        const int32_t winner = m_pData->GetWinner();
        nop_8240E6D0("**** Round Robin Winner = %d %s ****", winner,
                     IsKnownPlayer(kSpectatorSession, winner) ? GamerName(GetSessionGamer(kSpectatorSession, winner))
                                                              : "Nobody (tie)!!!");
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Scores and statistics
// ─────────────────────────────────────────────────────────────────────────────

/** PongNetRoundRobinCoordinator::SendMatchScore @ 0x823A2B28 | size: 0xA0 */
void PongNetRoundRobinCoordinator::SendMatchScore(const netMatchScore& score) {
    SetMatchScore(score);
    nop_8240E6D0("Broadcasting match scores to all");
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
    constexpr int kPointCount = netRoundRobinData::kMaxGames;
    switch (score.m_result) {
    case netMatchScore::kHomeWon:
        nop_8240E6D0("Received final score message for %d (won) vs %d (lost) ", home, away);
        m_pData->SetWinner(match, home, homePoints, kPointCount, score.m_homeGames);
        m_pData->SetLoser(match, away, awayPoints, kPointCount, score.m_awayGames);
        break;
    case netMatchScore::kAwayWon:
        nop_8240E6D0("Received final score message for %d (lost) vs %d (won)", home, away);
        m_pData->SetWinner(match, away, awayPoints, kPointCount, score.m_awayGames);
        m_pData->SetLoser(match, home, homePoints, kPointCount, score.m_homeGames);
        break;
    case netMatchScore::kTie:
        nop_8240E6D0("Received final score message for %d vs %d (tied)", home, away);
        m_pData->SetTied(match, away, awayPoints, kPointCount, score.m_awayGames);
        m_pData->SetTied(match, home, homePoints, kPointCount, score.m_homeGames);
        break;
    default:
        nop_8240E6D0("Received intermediate score message for %d vs %d", home, away);
        m_pData->m_matches[match].SetPoints(home, homePoints, kPointCount, score.m_homeGames);
        m_pData->m_matches[match].SetPoints(away, awayPoints, kPointCount, score.m_awayGames);
        break;
    }
}

bool PongNetRoundRobinCoordinator::CanWriteStats() const {
    void* local = GetLocalGamer();
    if (local == nullptr) {
        nop_8240E6D0("WriteStats - done, stats not written because local user doesn't exist!!!");
        return false;
    }
    if (!IsRankedMatch()) {
        nop_8240E6D0("WriteStats - done, stats not written because it's not a Ranked Match");
        return false;
    }
    if (!IsGamerInSession(GetSession(kMatchSession), GamerId(local))) {
        nop_8240E6D0("WriteStats - done, stats not written because you're not a member of this session");
        return false;
    }
    if (!xam_9608_g(local)) {
        nop_8240E6D0("WriteStats -- done, user is offline, can't end or write stats");
        return false;
    }
    return true;
}

/** PongNetRoundRobinCoordinator::WriteStats @ 0x823A15A8 | size: 0x2C0 */
void PongNetRoundRobinCoordinator::WriteStats() {
    nop_8240E6D0("WriteStats - begin round robin stats update");
    if (!CanWriteStats()) {
        return;
    }
    const int playerCount = m_pData->m_playerCount;
    const bool isForced = g_optionAlwaysWriteStats[1] != nullptr;
    const bool isForFour = playerCount == 4 || isForced;
    const bool isForEight = playerCount == 8;
    if (isForFour || isForEight) {
        for (int i = 0; i < playerCount; ++i) {
            const bool hasLeft = HasPlayerLeft(i);
            const bool hasWon = m_pData->FindPlayer(i)->m_rank == 0;
            void* gamer = GetSessionGamer(kMatchSession, i);
            if (gamer != nullptr && !hasLeft) {
                WriteTournamentResult(gamer, !hasWon     ? TournamentResult::kLost
                                             : isForFour ? TournamentResult::kWonWithFourPlayers
                                                         : TournamentResult::kWonWithEightPlayers);
            }
        }
    }
    nop_8240E6D0("WriteStats - done!");
}

/** PongNetRoundRobinCoordinator::WriteQuitterStats @ 0x823A1868 | size: 0x630 */
void PongNetRoundRobinCoordinator::WriteQuitterStats(int player) {
    nop_8240E6D0("WriteStatsQuitter - someone quit, write their stats");
    if (!CanWriteStats()) {
        return;
    }
    void* gamer = GetSessionGamer(kMatchSession, player);
    if (gamer == nullptr) {
        nop_8240E6D0("WriteStatsQuitter - invalid gamer, not writing");
        return;
    }
    WriteTournamentResult(gamer, TournamentResult::kQuit);
    nop_8240E6D0("WriteStatsQuitter - done!");
}

/** PongNetRoundRobinCoordinator::WriteRelativeScores @ 0x823A3C38 | size: 0x3F4 */
void PongNetRoundRobinCoordinator::WriteRelativeScores() {
    if (Field<bool>(GetLocalGamer(), kHasQuit)) {
        nop_8240E6D0("WriteRelativeScore aborted -- local player already quit");
        return;
    }
    rage::rlStatsWriter writers[netRoundRobinData::kMaxPlayers];
    for (int i = 0; i < m_pData->m_playerCount; ++i) {
        void* gamer = GetSessionGamer(kMatchSession, i);
        const int32_t score = m_pData->m_playerCount - m_pData->FindPlayer(i)->m_rank - 1;
        if (HasPlayerLeft(i)) {
            // The original prints the name of the missing gamer, too.
            nop_8240E6D0("[Skipped Quitter!] Relative score for (peerIndex=%d) is %d", i, score);
        } else {
            WriteRelativeScore(writers[i], gamer, score, i);
        }
    }

    nop_8240E6D0("Begin writing relative scores...");
    bool isPending;
    do {
        isPending = false;
        for (int i = 0; i < m_pData->m_playerCount && !isPending; ++i) {
            writers[i].Update();
            isPending = writers[i].IsPending();
        }
    } while (isPending);
    nop_8240E6D0("Finished writing relative scores...");
}

/** PongNetRoundRobinCoordinator::WriteRelativeScoreOf @ 0x823A4030 | size: 0x198 */
void PongNetRoundRobinCoordinator::WriteRelativeScoreOf(int player) {
    if (Field<bool>(GetLocalGamer(), kHasQuit)) {
        nop_8240E6D0("WriteRelativeScore aborted -- local player already quit");
        return;
    }
    void* gamer = GetSessionGamer(kMatchSession, player);
    if (gamer == nullptr) {
        return;
    }
    rage::rlStatsWriter writer;
    WriteRelativeScore(writer, gamer, m_pData->m_playerCount - m_pData->FindPlayer(player)->m_rank - 1, player);
    nop_8240E6D0("Begin writing relative score...");
    do {
        writer.Update();
    } while (writer.IsPending());
    nop_8240E6D0("Finished writing relative score...");
}

} // namespace pongnet
