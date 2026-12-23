/**
 * pong_net_exhibition.cpp — PongNetExhibitionCoordinator
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_exhibition.hpp"

#include "game/data/gd_game_data.hpp"
#include "game/network/pong_live_manager.hpp"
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
#include "game/network/pong_network.hpp"
#include "rage/network/rl_gamer.hpp"
#include "xam/xapi.h"

extern "C" void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail


using rage::netBitBuffer;

namespace pongnet {

namespace {

constexpr int kMatchSession = 0;
constexpr int kSpectatorSession = 1;


constexpr int kFirstPlayer = 0, kSecondPlayer = 1;   // numbers in the first session, the host is the first one

// Events. The names are conclusions from the use here.
constexpr int kLocalPlayerWon = 0x856;
constexpr int kOpponentWon = 0x857;
constexpr int kMatchScoreChanged = 0x864;
constexpr int kLookForMatch = 0x3834;
constexpr int kOpponentForfeited = 0x3820;
constexpr int kWatchedPlayerLeft = 0x3821;

bool IsMatchHost() {
    return GetMatchSettings()->m_unk14D;
}

bool IsMatchOver() {
    return GetMatch()->IsMatchOver();
}

const netMatchState& GetMatchState() {
    return MatchStateOf(GetMatch());
}

int32_t GetOwnIndex() {
    return g_pLiveManager->m_sessions[0].m_ownPlayer;
}

int32_t GetOpponentIndex() {
    return g_pLiveManager->m_opponentPlayer;
}

/** Index of the winner in the first session. Spectators have no number there. */
int LocalPlayerIndex() {
    return g_pLiveManager->IsLocalGamerWatching() ? (IsMatchHost() ? kFirstPlayer : kSecondPlayer) : GetOwnIndex();
}

int OtherPlayerIndex() {
    return g_pLiveManager->IsLocalGamerWatching() ? (IsMatchHost() ? kSecondPlayer : kFirstPlayer) : GetOpponentIndex();
}

/** Writes the result of the match for one of the players. Inlined twice in WriteStats. */
void WriteResult(Gamer* gamer, bool hasWon) {
    const bool hasQuit = gamer->m_sessions[kMatchSession].m_hasQuit;
    if (!hasWon && hasQuit) {
        nop_8240E6D0("WriteStats - %s is also a quitter!", gamer->GetName());
    }

    ExhibitionStatsFor<live::kExhibitionYearWins> yearWins;
    ExhibitionStatsFor<live::kExhibitionYearLosses> yearLosses;
    ExhibitionStatsFor<live::kExhibitionYearQuits> yearQuits;
    ExhibitionStatsFor<live::kExhibitionWeekWins> weekWins;
    ExhibitionStatsFor<live::kExhibitionWeekLosses> weekLosses;
    ExhibitionStatsFor<live::kExhibitionWeekQuits> weekQuits;
    yearWins.Set(hasWon, GetYearWinPercentage(*gamer, hasWon), hasQuit);
    yearLosses.Set(hasWon, GetYearWinPercentage(*gamer, hasWon), hasQuit);
    weekWins.Set(hasWon, GetWeekWinPercentage(*gamer, hasWon), hasQuit);
    weekLosses.Set(hasWon, GetWeekWinPercentage(*gamer, hasWon), hasQuit);
    weekQuits.Set(hasWon, GetWeekWinPercentage(*gamer, hasWon), hasQuit);
    yearQuits.Set(hasWon, GetYearWinPercentage(*gamer, hasWon), hasQuit);
    WriteRows(gamer, {&yearWins, &yearLosses, &yearQuits, &weekWins, &weekLosses, &weekQuits});
}

} // namespace

PongNetExhibitionCoordinator::PongNetExhibitionCoordinator() {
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

    const bool isWatching = g_pLiveManager->IsLocalGamerWatching();
    if (m_sessions[isWatching ? kSpectatorSession : kMatchSession].m_state != SessionEntry::kNotified6) {
        return;
    }
    if (isWatching) {
        UpdateSpectateRequest(GetTickCount());
        return;
    }
    auto& opponent = g_pLiveManager->m_opponentPlayer;
    if (opponent != -1) {
        Gamer* gamer = g_pLiveManager->GetSessionGamer(kMatchSession, opponent);
        if (gamer == nullptr || !gamer->m_sessions[0].m_isMember) {
            opponent = -1;
        }
        return;
    }
    for (Gamer* gamer : SessionGamers(GetSession(kMatchSession))) {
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
    if (IsFinished()) {
        return false;
    }
    const int session = g_pLiveManager->IsLocalGamerWatching() ? kSpectatorSession : kMatchSession;
    for (int i = 0; i < GetPlayerCount(); ++i) {
        Gamer* gamer = g_pLiveManager->GetSessionGamer(session, i);
        if (gamer == nullptr || gamer->m_sessions[session].m_hasQuit) {
            return false;
        }
    }
    return true;
}

/** PongNetExhibitionCoordinator::IsReadyToStart @ 0x823A4508 | size: 0xF8 */
bool PongNetExhibitionCoordinator::IsReadyToStart() {
    if (g_pLiveManager->IsLocalGamerWatching()) {
        return IsWatchingPossible();
    }
    return IsHost() && AreAllPlayersReady();
}

/** PongNetExhibitionCoordinator::StartSession @ 0x823A4600 | size: 0xC4 */
void PongNetExhibitionCoordinator::StartSession() {
    PongNetGameModeCoordinator::StartSession();
    if (g_pLiveManager->IsLocalGamerWatching()) {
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
            UpdateSpectateRequest(GetTickCount());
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
int PongNetExhibitionCoordinator::OnMessage(const rage::rlPeerAddress* from, int connection, netBitBuffer& buffer) {
    constexpr int kHeaderBits = 0x30;
    const int32_t type = buffer.GetHeaderValue14();
    if (PongNetGameModeCoordinator::OnMessage(from, connection, buffer) == kHandled) {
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
        const PooledMessage<SpectatorQuitMessage> message;
        message->Read(buffer);
        if (Gamer* gamer = g_pLiveManager->GetSessionGamer(kSpectatorSession, message->m_unk08)) {
            gamer->m_sessions[kSpectatorSession].m_hasQuit = true;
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
    m_pRequester->StartRequest(MatchDataMessage::s_type.m_id, kSpectatorSession, {this, &OnMatchData});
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
    if (g_pLiveManager->IsLocalGamerWatching()) {
        if (Gamer* gamer = g_pLiveManager->GetSessionGamer(kSpectatorSession, message.m_spectatorIndex)) {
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
void PongNetExhibitionCoordinator::OnSpectatorForfeit(Gamer* gamer) {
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
    if (m_score.m_matchWinner == 0) {
        FinalizeMatch(LocalPlayerIndex());
    } else if (m_score.m_matchWinner == 1) {
        FinalizeMatch(OtherPlayerIndex());
    }
}

/** PongNetExhibitionCoordinator::SendScore @ 0x823A61A8 | size: 0x15C */
void PongNetExhibitionCoordinator::SendScore(bool /*unused*/) {
    const bool isHost = IsMatchHost();
    if (!g_pLiveManager->IsLocalGamerWatching() && isHost) {
        const rage::rlSession::Config& slots = GetSession(kSpectatorSession)->GetOnlineSession().GetConfig();
        const int first = slots.m_privateSlots;
        const int end = first + slots.m_publicSlots;
        for (int i = first; i < end; ++i) {
            Gamer* gamer = g_pLiveManager->GetSessionGamer(kSpectatorSession, i);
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
    nop_8240E6D0("FinalizeMatch() -- begin, winnerPeerIndex=%d", winner);
    if (m_isFinalized) {
        nop_8240E6D0("FinalizeMatch() -- done, match was already finalized");
        return;
    }
    m_winner = winner;
    m_loser = winner == kFirstPlayer ? kSecondPlayer : kFirstPlayer;
    if (!g_pLiveManager->IsLocalGamerWatching()) {
        WriteStats();
        WriteRelativeScores();
    }
    if (GetSession(kMatchSession)->GetOnlineSession().IsInProgress()) {
        g_pLiveManager->EndSession();
    }
    m_isFinished = true;
    m_isFinalized = true;
    nop_8240E6D0("FinalizeMatch() -- done");
}

/** PongNetExhibitionCoordinator::WriteStats @ 0x823A46C8 | size: 0xCE8 */
void PongNetExhibitionCoordinator::WriteStats() {
    nop_8240E6D0("WriteStats - begin leaderboard stats update");
    if (m_hasWrittenStats) {
        nop_8240E6D0("WriteStats - done, stats not written because they were already written");
        return;
    }
    if (!g_pLiveManager->IsRankedMatch()) {
        nop_8240E6D0("WriteStats - done, stats not written because it's not a Ranked Match");
        return;
    }
    if (!static_cast<const rage::rlGamer*>(GetLocalGamer())->IsOnline()) {
        nop_8240E6D0("WriteStats -- done, user is offline, can't end or write stats");
        return;
    }
    const auto write = [](int player, bool hasWon) {
        Gamer* const gamer = g_pLiveManager->IsKnownPlayer(kMatchSession, player)
                                 ? g_pLiveManager->GetSessionGamer(kMatchSession, player)
                                 : nullptr;
        if (gamer != nullptr) {
            nop_8240E6D0("WriteStats - writing %s stats for (%s)", hasWon ? "winner" : "loser", gamer->GetName());
            WriteResult(gamer, hasWon);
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
        if (Gamer* gamer = g_pLiveManager->GetSessionGamer(kMatchSession, index)) {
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
