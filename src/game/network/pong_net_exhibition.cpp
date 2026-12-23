/**
 * pong_net_exhibition.cpp — PongNetExhibitionCoordinator
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_exhibition.hpp"

#include <cstring>

#include "game/network/net_io_bit_buffer.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_message_requester.hpp"
#include "game/network/pong_net_messages_match.hpp"
#include "game/network/pong_net_messages_session.hpp"
#include "game/network/pong_net_session_gamers.hpp"
#include "game/network/pong_net_statistics.hpp"

extern "C" void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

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

constexpr int kOwnIndex = 0x1DBBC;       // in the session manager: of this machine in the first session
constexpr int kOpponentIndex = 0x1F4B4;  // in the first session, -1 without one
constexpr int kSessionState = 0x110;     // in a session, 3 once it has started

constexpr int kFirstPlayer = 0, kSecondPlayer = 1;   // numbers in the first session, the host is the first one

// Events. The names are conclusions from the use here.
constexpr int kLocalPlayerWon = 0x856;
constexpr int kOpponentWon = 0x857;
constexpr int kMatchScoreChanged = 0x864;
constexpr int kLookForMatch = 0x3834;
constexpr int kOpponentForfeited = 0x3820;
constexpr int kWatchedPlayerLeft = 0x3821;

bool IsMatchHost() {
    return Field<bool>(GetMatchSettings(), 0x14D);
}

bool IsMatchOver() {
    return static_cast<const MatchScore*>(GetMatch())->IsMatchOver();
}

const netMatchState& GetMatchState() {
    return Field<netMatchState>(GetMatch(), 4);
}

int32_t GetOwnIndex() {
    return Field<int32_t>(GetSessionManager(), kOwnIndex);
}

int32_t GetOpponentIndex() {
    return Field<int32_t>(GetSessionManager(), kOpponentIndex);
}

/** Index of the winner in the first session. Spectators have no number there. */
int LocalPlayerIndex() {
    return IsLocalGamerWatching() ? (IsMatchHost() ? kFirstPlayer : kSecondPlayer) : GetOwnIndex();
}

int OtherPlayerIndex() {
    return IsLocalGamerWatching() ? (IsMatchHost() ? kSecondPlayer : kFirstPlayer) : GetOpponentIndex();
}

} // namespace

PongNetExhibitionCoordinator::PongNetExhibitionCoordinator() {
    // TODO: the constructor of the score, 0x82100B78, is not written. It also sets
    // up timers behind the score, which are not used here.
    m_score.m_servesThisGame = -1;
    m_score.m_unk68 = -1;
    m_score.m_bNoMessages = 1;
}

/** PongNetExhibitionCoordinator::~PongNetExhibitionCoordinator @ 0x823A41C8 | size: 0x90 */
PongNetExhibitionCoordinator::~PongNetExhibitionCoordinator() {
    SpectateRequest::End(m_pSpectateRequest);
}

/** PongNetExhibitionCoordinator::Reset @ 0x823A4490 | size: 0x74 */
void PongNetExhibitionCoordinator::Reset() {
    PongNetGameModeCoordinator::Reset();
    m_winner = -1;
    m_loser = -1;
    m_isFinished = false;
    m_isFinalized = false;
    m_score.Reset();
    SpectateRequest::End(m_pSpectateRequest);
}

/** PongNetExhibitionCoordinator::Update @ 0x823A53B0 | size: 0x1E8 */
void PongNetExhibitionCoordinator::Update() {
    PongNetGameModeCoordinator::Update();

    const bool isWatching = IsLocalGamerWatching();
    if (m_sessions[isWatching ? kSpectatorSession : kMatchSession].m_state != SessionEntry::kNotified6) {
        return;
    }
    if (isWatching) {
        UpdateSpectateRequest(xact::GetTickCountMs());
        return;
    }
    constexpr int kIsMember = 0x1C1;   // in a gamer: of the first session
    auto& opponent = Field<int32_t>(GetSessionManager(), kOpponentIndex);
    if (opponent != -1) {
        void* gamer = GetSessionGamer(kMatchSession, opponent);
        if (gamer == nullptr || !Field<bool>(gamer, kIsMember)) {
            opponent = -1;
        }
        return;
    }
    for (SessionGamerNode* node = SessionGamerNode::First(GetSession(kMatchSession)); node != nullptr;
         node = node->Next()) {
        void* gamer = node->GetGamer();
        if (gamer != nullptr && gamer != GetLocalGamer()) {
            opponent = GetGamerValue(gamer, kMatchIndex);
            return;
        }
    }
}

/** PongNetExhibitionCoordinator::UpdateSpectateRequest @ 0x823A5AC0 | size: 0x300 */
void PongNetExhibitionCoordinator::UpdateSpectateRequest(uint32_t now) {
    if (m_pSpectateRequest != nullptr) {
        pongnet::UpdateSpectateRequest(m_pSpectateRequest, SpectateKind::kExternal, nullptr, now);
    }
}

/** PongNetExhibitionCoordinator::CanContinue @ 0x823A5978 | size: 0x144. Nobody has quit. */
bool PongNetExhibitionCoordinator::CanContinue() const {
    constexpr int kHasQuit = 0x1C2, kSessionFlagStride = 3;   // in a gamer
    if (IsFinished()) {
        return false;
    }
    const int session = IsLocalGamerWatching() ? kSpectatorSession : kMatchSession;
    for (int i = 0; i < GetPlayerCount(); ++i) {
        void* gamer = GetSessionGamer(session, i);
        if (gamer == nullptr || Field<bool>(gamer, kHasQuit + session * kSessionFlagStride)) {
            return false;
        }
    }
    return true;
}

/** PongNetExhibitionCoordinator::IsReadyToStart @ 0x823A4508 | size: 0xF8 */
bool PongNetExhibitionCoordinator::IsReadyToStart() {
    if (IsLocalGamerWatching()) {
        return IsWatchingPossible();
    }
    return IsHost() && AreAllPlayersReady();
}

/** PongNetExhibitionCoordinator::StartSession @ 0x823A4600 | size: 0xC4 */
void PongNetExhibitionCoordinator::StartSession() {
    PongNetGameModeCoordinator::StartSession();
    if (IsLocalGamerWatching()) {
        return;
    }
    if (IsHost()) {
        SetPlaying(GetLocalGamer(), true);
    }
    StartNextMatch(IsHost());
}

// ─────────────────────────────────────────────────────────────────────────────
// Events and messages
// ─────────────────────────────────────────────────────────────────────────────

/** PongNetExhibitionCoordinator::OnEvent @ 0x823A4258 | size: 0x234 */
bool PongNetExhibitionCoordinator::OnEvent(const pongGameEvent& event) {
    if (PongNetGameModeCoordinator::OnEvent(event)) {
        return true;
    }
    switch (event.m_id) {
    case kLocalPlayerWon:
        FinalizeMatch(LocalPlayerIndex());
        return true;
    case kOpponentWon:
        FinalizeMatch(OtherPlayerIndex());
        return true;
    case kLookForMatch:
        if (m_pSpectateRequest == nullptr) {
            m_pSpectateRequest = SpectateRequest::Begin(-1);
            UpdateSpectateRequest(xact::GetTickCountMs());
        }
        return true;
    case kMatchScoreChanged:
        SendScore(event.GetArgument() != 0);
        m_isFinished = IsMatchOver();
        return true;
    default:
        return false;
    }
}

/** PongNetExhibitionCoordinator::OnMessage @ 0x823A5598 | size: 0x328 */
int PongNetExhibitionCoordinator::OnMessage(void* unk, int connection, netBitBuffer& buffer) {
    constexpr int kHeaderBits = 0x30;
    const int32_t type = buffer.GetHeaderValue14();
    if (PongNetGameModeCoordinator::OnMessage(unk, connection, buffer) == kHandled) {
        return kHandled;
    }
    if (buffer.m_numBits >= kHeaderBits) {
        buffer.m_readBit = kHeaderBits;
    }

    if (type == DenySpectatorMessage::s_type.m_id) {
        if (m_pSpectateRequest != nullptr) {
            m_pSpectateRequest->Answer(SpectateRequest::kDenied, "External spectate request:%d denied");
        }
    } else if (type == AcceptSpectatorMessage::s_type.m_id) {
        const PooledMessage<AcceptSpectatorMessage> message;
        message->Read(buffer);
        message->Print();
        message->Use();
        if (m_pSpectateRequest != nullptr) {
            m_pSpectateRequest->Answer(SpectateRequest::kAccepted, "External spectate request:%d accepted");
        }
    } else if (type == SpectatorQuitMessage::s_type.m_id) {
        constexpr int kHasQuitWatching = 0x1C5;   // in a gamer
        const PooledMessage<SpectatorQuitMessage> message;
        message->Read(buffer);
        if (void* gamer = GetSessionGamer(kSpectatorSession, message->m_unk08)) {
            Field<bool>(gamer, kHasQuitWatching) = true;
        }
    } else if (type == RequestDataMessage::s_type.m_id) {
        const PooledMessage<RequestDataMessage> request;
        request->Read(buffer);
        if (request->m_messageType != MatchDataMessage::s_type.m_id) {
            return kNotHandled;
        }
        const PooledMessage<MatchDataMessage> message;
        message->m_isHost = IsMatchHost();
        message->m_matchState = GetMatchState();
        SendReliableMessage(connection, *message);
    } else if (type == MatchDataMessage::s_type.m_id) {
        const PooledMessage<MatchDataMessage> message;
        message->Read(buffer);
        SetScore(message->m_isHost, message->m_matchState);
    } else {
        return kNotHandled;
    }
    return kHandled;
}

/** PongNetExhibitionCoordinator::RequestGameModeData @ 0x823A58C0 | size: 0x48 */
void PongNetExhibitionCoordinator::RequestGameModeData() {
    m_pRequester->StartRequest(MatchDataMessage::s_type.m_id, {this, &OnMatchData});
}

/** PongNetExhibitionCoordinator::OnMatchData @ 0x823A5908 | size: 0x68 */
void PongNetExhibitionCoordinator::OnMatchData(void* coordinator, bool isReceived, int /*connection*/,
                                               netBitBuffer* buffer) {
    if (isReceived) {
        const PooledMessage<MatchDataMessage> message;
        message->Read(*buffer);
        static_cast<PongNetExhibitionCoordinator*>(coordinator)->SetScore(message->m_isHost, message->m_matchState);
    }
}

/** PongNetExhibitionCoordinator::OnForfeit @ 0x823A5F18 | size: 0x114. The one who stays has won. */
void PongNetExhibitionCoordinator::OnForfeit(ForfeitMatchMessage& message, bool isMessage) {
    m_isFinished = true;
    if (IsLocalGamerWatching()) {
        if (void* gamer = GetSessionGamer(kSpectatorSession, message.m_spectatorIndex)) {
            OnSpectatorForfeit(gamer);
        }
        return;
    }
    PongNetGameModeCoordinator::OnForfeit(message, isMessage);
    const int32_t quitter = message.m_matchIndex;
    if (quitter == GetOpponentIndex() && isMessage) {
        if (IsMatchOver()) {
            nop_8240E6D0("opponent quit -- but not signalling forfeit because match already ended");
        } else {
            PostEvent(kOpponentForfeited, kEvent80);
        }
    }
    FinalizeMatch(quitter == kFirstPlayer ? kSecondPlayer : kFirstPlayer);
}

/** PongNetExhibitionCoordinator::OnSpectatorForfeit @ 0x823A6030 | size: 0x88 */
void PongNetExhibitionCoordinator::OnSpectatorForfeit(void* gamer) {
    PongNetGameModeCoordinator::OnSpectatorForfeit(gamer);
    if (!IsMatchOver()) {
        PostEvent(kWatchedPlayerLeft, EventTargetUnlessState8(), static_cast<int32_t>(FindGamerConnection(gamer)));
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Score
// ─────────────────────────────────────────────────────────────────────────────

/** PongNetExhibitionCoordinator::SetScore @ 0x823A5DC0 | size: 0x154 */
void PongNetExhibitionCoordinator::SetScore(bool isHost, const netMatchState& score) {
    if (isHost != IsMatchHost()) {
        m_score.SetExchanged(&score);
    } else {
        std::memcpy(m_score.m_points, &score, sizeof(score));
        if (!m_score.m_bNoMessages) {
            m_score.SendMessages();
        }
    }
    if (m_isFinalized) {
        return;
    }
    if (m_score.m_unk68 == 0) {
        FinalizeMatch(LocalPlayerIndex());
    } else if (m_score.m_unk68 == 1) {
        FinalizeMatch(OtherPlayerIndex());
    }
}

/** PongNetExhibitionCoordinator::SendScore @ 0x823A61A8 | size: 0x15C */
void PongNetExhibitionCoordinator::SendScore(bool /*unused*/) {
    constexpr int kFirstIndex = 0x198, kIndexCount = 0x194;   // in a session
    const bool isHost = IsMatchHost();
    if (!IsLocalGamerWatching() && isHost) {
        void* session = GetSession(kSpectatorSession);
        const int first = Field<int32_t>(session, kFirstIndex);
        const int end = first + Field<int32_t>(session, kIndexCount);
        for (int i = first; i < end; ++i) {
            void* gamer = GetSessionGamer(kSpectatorSession, i);
            // The original also asks for kGamerUnk41 >= 1 || kGamerUnk41 <= 5, which is always true.
            if (gamer == nullptr) {
                continue;
            }
            const PooledMessage<MatchDataMessage> message;
            message->m_isHost = isHost;
            message->m_matchState = GetMatchState();
            SendReliableMessage(FindGamerConnection(gamer), *message);
        }
    }
    SetScore(isHost, GetMatchState());
}

/** PongNetExhibitionCoordinator::FinalizeMatch @ 0x823A60B8 | size: 0xEC */
void PongNetExhibitionCoordinator::FinalizeMatch(int winner) {
    constexpr int kStarted = 3;
    nop_8240E6D0("FinalizeMatch() -- begin, winnerPeerIndex=%d", winner);
    if (m_isFinalized) {
        nop_8240E6D0("FinalizeMatch() -- done, match was already finalized");
        return;
    }
    m_winner = winner;
    m_loser = winner == kFirstPlayer ? kSecondPlayer : kFirstPlayer;
    if (!IsLocalGamerWatching()) {
        WriteStats();
        WriteRelativeScores();
    }
    if (Field<int32_t>(GetSession(kMatchSession), kSessionState) == kStarted) {
        pongLiveManager_EndSession(GetSessionManager());
    }
    m_isFinished = true;
    m_isFinalized = true;
    nop_8240E6D0("FinalizeMatch() -- done");
}

/** PongNetExhibitionCoordinator::WriteStats @ 0x823A46C8 | size: 0xCE8 */
void PongNetExhibitionCoordinator::WriteStats() {
    constexpr int kHasQuit = 0x1C2;   // in a gamer
    nop_8240E6D0("WriteStats - begin leaderboard stats update");
    if (m_hasWrittenStats) {
        nop_8240E6D0("WriteStats - done, stats not written because they were already written");
        return;
    }
    if (!IsRankedMatch()) {
        nop_8240E6D0("WriteStats - done, stats not written because it's not a Ranked Match");
        return;
    }
    if (!xam_9608_g(GetLocalGamer())) {
        nop_8240E6D0("WriteStats -- done, user is offline, can't end or write stats");
        return;
    }
    const auto write = [](int index, bool isWinner) {
        void* gamer = IsKnownPlayer(kMatchSession, index) ? GetSessionGamer(kMatchSession, index) : nullptr;
        if (gamer != nullptr) {
            nop_8240E6D0("WriteStats - writing %s stats for (%s)", isWinner ? "winner" : "loser", GamerName(gamer));
            WriteExhibitionResult(gamer, isWinner, Field<bool>(gamer, kHasQuit));
        }
    };
    write(m_loser, false);
    write(m_winner, true);
    m_hasWrittenStats = true;
    nop_8240E6D0("WriteStats - done!");
}

/** PongNetExhibitionCoordinator::WriteRelativeScores @ 0x823A6308 | size: 0x21C */
void PongNetExhibitionCoordinator::WriteRelativeScores() {
    rage::rlStatsWriter writers[2];
    const auto write = [](rage::rlStatsWriter& writer, int index, int32_t score) {
        if (void* gamer = GetSessionGamer(kMatchSession, index)) {
            WriteRelativeScore(writer, gamer, score, score);
        }
    };
    write(writers[0], m_winner, 1);
    write(writers[1], m_loser, 0);

    nop_8240E6D0("Begin writing relative scores...");
    do {
        writers[0].Update();
        writers[1].Update();
    } while (writers[0].IsPending() || writers[1].IsPending());
    nop_8240E6D0("Finished writing relative scores...");
}

} // namespace pongnet
