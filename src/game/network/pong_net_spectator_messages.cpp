/**
 * pong_net_spectator_messages.cpp — SpectatorNetworkClient: messages of the other machines
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The messages of a match go to the clock and are used m_delay seconds after they
 * happened there. That is time enough to send lost messages again.
 */
#include <cmath>

#include "game/match/pong_message_ids.hpp"
#include "game/match/spectator_match.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_data_transfer.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_messages_match.hpp"
#include "game/network/pong_net_messages_rally.hpp"
#include "game/network/pong_net_messages_session.hpp"
#include "game/network/pong_net_messages_timing.hpp"
#include "game/network/pong_net_singles_client.hpp"
#include "game/network/pong_net_spectator_client.hpp"
#include "rage/debug_log.h"
#include "game/match/event_targets.hpp"

using rage::datBitBuffer;

namespace {

constexpr float kMillisecond = 0.001f;        // @ 0x8202D168
constexpr float kHalfMillisecond = 0.0005f;   // @ 0x8202D064, one way of a round trip in milliseconds

} // namespace

// ── Conditions ──────────────────────────────────────────────────────────────

/** True in the states of the logic in which the players are on the court. */
bool SpectatorNetworkClient::IsMatchRunning() const {
    constexpr int kPreServe = 5, kReturnHit = 10;
    return m_pGameLogic->m_currentState >= kPreServe && m_pGameLogic->m_currentState <= kReturnHit;
}

/** True for messages of the match once the match data is there. */
bool SpectatorNetworkClient::CanUseData(int connection) const {
    return m_hasMatchTime && connection == m_connection && connection != kNoConnection &&
           m_matchDataSync.m_state == netMatchDataSync::kReceived;
}

bool SpectatorNetworkClient::CanUsePlay(int connection) const {
    return CanUseData(connection) && IsMatchRunning();
}

// ── Common parts ────────────────────────────────────────────────────────────

/** Reads a message and moves its time by the delay. */
template <class Message>
Message* SpectatorNetworkClient::ReceiveDelayed(datBitBuffer& buffer) {
    Message* message = Message::Allocate();
    message->Read(buffer);
    message->m_time += m_delay;
    return message;
}

/**
 * Keeps a message in the clock until its time and passes it on. Copies in the original:
 *   0x823CD650  SpectatorBallHitMessage     0x823CDC70  ServeFaultMessage
 *   0x823CD750  PlayerMovementMessage       0x823CDD70  ServeLetMessage
 *   0x823CD858  PlayerStopMessage           0x823CDA60  ServeAbortMessage
 *   0x823CD960  ServeReadyMessage           0x823CE578  TwoMinuteWarningMessage
 *
 * All callers give true as the second argument, here and in RelayAndKeep. No copy reads it,
 * so the original does not show what it is for.
 */
template <class Message>
void SpectatorNetworkClient::RelayDelayed(datBitBuffer& buffer, bool /*alwaysTrue*/, int flags) {
    Message* message = ReceiveDelayed<Message>(buffer);
    GetClock()->Add(message);
    SendToSpectators(*message, flags);
}

/**
 * Keeps a message in the own queue and passes it on. A later message overwrites the first
 * one of the same class that still waits. Copies in the original:
 *   0x823CDB68  SignalReadyToServeMessage   0x823CDF40  SkipReplayMessage
 *   0x823CE048  EnteringReplayMessage       0x823CE150  ExitPostGameMessage
 *   0x823CE258  PostPointExitMessage
 */
template <class Message>
void SpectatorNetworkClient::RelayAndKeep(datBitBuffer& buffer, bool /*alwaysTrue*/, int flags) {
    Message* message = FindPending<Message>(m_queue);
    if (message == nullptr) {
        message = Message::Allocate();
        m_queue.Add(message);
    }
    message->Read(buffer);
    SendToSpectators(*message, flags);
}

void SpectatorNetworkClient::LogReceived(const char* format) const {
    rage_DebugLog(format, m_pGameLogic != nullptr
                              ? m_pGameLogic->GetStateName(m_pGameLogic->m_currentState)
                              : "owner not initialized");
}

// ── Players and ball ────────────────────────────────────────────────────────

void SpectatorNetworkClient::OnPlayerUpdate(datBitBuffer& buffer) {
    constexpr int kImportantParts = 0x7C;   // see SinglesNetworkClient::SendPlayerState

    auto* message = ReceiveDelayed<PlayerUpdateMessage>(buffer);
    GetClock()->Add(message);
    SendToSpectators(*message, (message->m_state.m_tag & kImportantParts) != 0 ? kSendReliable : 0);
}

void SpectatorNetworkClient::OnServeUnlock(datBitBuffer& buffer) {
    ServeUnlockMessage* message = ServeUnlockMessage::Allocate();
    message->Read(buffer);
    LockServe(FindPlayer(message->m_playerIndex));
    message->m_time += m_delay;
    GetClock()->Add(message);
    SendToSpectators(*message, kSendReliable);
}

void SpectatorNetworkClient::OnSwingStarted(datBitBuffer& buffer) {
    auto* message = SwingStartedMessage::Allocate();
    message->Read(buffer);
    message->m_hasPredictionBits = true;
    message->m_hitTime += m_delay;
    message->m_time += m_delay;
    GetClock()->Add(message);
    SendToSpectators(*message, 0);
}

void SpectatorNetworkClient::OnJunkSwingStarted(datBitBuffer& buffer) {
    auto* message = ReceiveDelayed<JunkSwingStartedMessage>(buffer);
    message->m_startsAtOnce = true;
    GetClock()->Add(message);
    SendToSpectators(*message, 0);
}

/** Messages about the players and the ball. True if it is one of them. */
bool SpectatorNetworkClient::OnPlayMessage(int32_t type, int connection, datBitBuffer& buffer) {
#if TT_PLATFORM_XBOX360
    const bool canUse = CanUsePlay(connection);
#else
    const bool canUse = CanUsePlay(connection) && HasBothPlayers();
#endif
    if (type == SpectatorBallHitMessage::s_type.m_id) {
        if (!IsMatchRunning()) {
            return false;
        }
        if (canUse) {
            RelayDelayed<SpectatorBallHitMessage>(buffer, true, 0);
        }
    } else if (type == PlayerUpdateMessage::s_type.m_id) {
        if (canUse) {
            OnPlayerUpdate(buffer);
        }
    } else if (type == PlayerMovementMessage::s_type.m_id) {
        if (canUse) {
            RelayDelayed<PlayerMovementMessage>(buffer, true, kSendReliable);
        }
    } else if (type == PlayerStopMessage::s_type.m_id) {
        if (canUse) {
            RelayDelayed<PlayerStopMessage>(buffer, true, kSendReliable);
        }
    } else if (type == ServeReadyMessage::s_type.m_id) {
        if (canUse) {
            RelayDelayed<ServeReadyMessage>(buffer, true, kSendReliable);
        }
    } else if (type == ServeStartedMessage::s_type.m_id) {
        if (canUse) {
            RelayDelayed<ServeStartedMessage>(buffer, true, kSendReliable);
        }
    } else if (type == ServeAbortMessage::s_type.m_id) {
        if (canUse) {
            RelayDelayed<ServeAbortMessage>(buffer, true, kSendReliable);
        }
    } else if (type == SignalReadyToServeMessage::s_type.m_id) {
        if (connection == m_connection && connection != kNoConnection &&
            m_matchDataSync.m_state == netMatchDataSync::kReceived) {
            RelayAndKeep<SignalReadyToServeMessage>(buffer, true, kSendReliable);
        }
    } else if (type == ServeUnlockMessage::s_type.m_id) {
        if (canUse) {
            OnServeUnlock(buffer);
        }
    } else if (type == SwingStartedMessage::s_type.m_id) {
        if (canUse) {
            OnSwingStarted(buffer);
        }
    } else if (type == JunkSwingStartedMessage::s_type.m_id) {
        if (canUse) {
            OnJunkSwingStarted(buffer);
        }
    } else if (type == ScoreMessage::s_type.m_id) {
        if (canUse) {
            OnScore(buffer);
        }
    } else if (type == ServeFaultMessage::s_type.m_id) {
        if (CanUseData(connection)) {
            RelayDelayed<ServeFaultMessage>(buffer, true, kSendReliable);
        }
    } else if (type == ServeLetMessage::s_type.m_id) {
        if (CanUseData(connection)) {
            RelayDelayed<ServeLetMessage>(buffer, true, kSendReliable);
        }
    } else {
        return false;
    }
    return true;
}

// ── Score and replay ────────────────────────────────────────────────────────

/** A new score means that the last point is over, so nobody waits for its serve any more. */
void SpectatorNetworkClient::OnScore(datBitBuffer& buffer) {
    if (FindPending<SignalReadyToServeMessage>(m_queue) != nullptr) {
        RemovePendingReadyToServe(&m_queue, false);
    }
    ScoreMessage* message = ScoreMessage::Allocate();
    message->Read(buffer);
    message->m_onUse = netCallback{m_pGameLogic, reinterpret_cast<void*>(&gmLogicSpectator::OnScore),
                                   nullptr, netCallback::kWithEvent};
    message->m_time += m_delay;
    GetClock()->Add(message);
    SendToSpectators(*message, kSendReliable);
}

/** Messages about the pauses between the points. True if it is one of them. */
bool SpectatorNetworkClient::OnReplayMessage(int32_t type, int connection, datBitBuffer& buffer) {
    if (type == UserRequestReplayMessage::s_type.m_id) {
        const PooledMessage<UserRequestReplayMessage> message;
        message->Read(buffer);
        message->Use();
        SendToSpectators(*message, kSendReliable);
    } else if (type == SkipReplayMessage::s_type.m_id) {
        if (CanUseData(connection)) {
            RelayAndKeep<SkipReplayMessage>(buffer, true, kSendReliable);
            LogReceived("received SkipReplayMessage, state = %s");
        }
    } else if (type == EnteringReplayMessage::s_type.m_id) {
        if (CanUseData(connection)) {
            RelayAndKeep<EnteringReplayMessage>(buffer, true, kSendReliable);
            LogReceived("received EnteringReplayMessage, state = %s");
        }
    } else if (type == ExitPostGameMessage::s_type.m_id) {
        if (CanUseData(connection)) {
            RelayAndKeep<ExitPostGameMessage>(buffer, true, kSendReliable);
            LogReceived("received ExitPostGameMessage, state = %s");
        }
    } else if (type == PostPointExitMessage::s_type.m_id) {
        if (CanUseData(connection)) {
            RelayAndKeep<PostPointExitMessage>(buffer, true, kSendReliable);
            LogReceived("received ExitPostGameMessage, state = %s");
        }
    } else {
        return false;
    }
    return true;
}

// ── Data ────────────────────────────────────────────────────────────────────

void SpectatorNetworkClient::OnDataRequest(int connection, datBitBuffer& buffer) {
    if (IsGameLoading(false)) {
        RefuseDataRequest(*this, connection);
        return;
    }
    const PooledMessage<DataRequestMessage> message;
    message->Read(buffer);
    // The original looks for kNoConnection here instead of the connection. So a request of
    // a spectator is only served if another one has lost its connection.
    int receiver = kNoConnection;
    if (connection == m_connection) {
        receiver = connection;
    } else {
        const int spectator = m_spectators.Find(kNoConnection);
        if (spectator >= 0) {
            receiver = GetGamerConnection(m_spectators.m_entries[spectator].m_pGamer);
        }
    }
    if (connection != kNoConnection) {
        const auto isReady = reinterpret_cast<netDataRequest::IsReadyFunction>(&IsConnected);
        m_dataRequests.Add(message->m_dataId, receiver, {this, isReady});
    }
}

/** SpectatorNetworkClient::OnMatchData @ 0x823CC710 | size: 0x108 */
void SpectatorNetworkClient::OnMatchData(datBitBuffer& buffer) {
    constexpr int kWithPlaces = 2;

    const PooledMessage<MatchDataSyncResponseMessage> message;
    message->Read(buffer);
    message->Use();
    m_matchDataKind = message->m_matchDataKind;
    m_matchState = message->m_logicState;
    m_matchData.m_byteCount = 0;
    m_matchData.AppendBytes(message->m_data.m_data, message->m_data.m_byteCount);
    if (m_matchDataKind == kWithPlaces) {
        m_pPlaces = reinterpret_cast<const netPlayerPlace*>(m_matchData.m_data);
    }

    // The client of the logic is this one while the match is watched.
    auto* const logic = static_cast<gmLogicSpectator*>(m_pGameLogic);
    if (logic->m_pClient != nullptr) {
        const int32_t kind = logic->m_pClient->m_matchDataKind;
        PostEvent(msgNet::kSetSpectatorPlayerSides, kEventSendNow);
        if (kind == kWithPlaces) {
            logic->ChooseServer();
        }
    }
    m_matchDataSync.Reset(netMatchDataSync::kReceived);
    m_isMatchDataMissing = false;
}

/** Messages about the data of the match. True if it is one of them. */
bool SpectatorNetworkClient::OnDataMessage(int32_t type, int connection, datBitBuffer& buffer) {
    const bool isFromPeer = connection == m_connection && connection != kNoConnection;
    if (type == LoadDataQueryResponse::s_type.m_id) {
        if (isFromPeer) {
            const PooledMessage<LoadDataQueryResponse> message;
            message->Read(buffer);
            m_isLoadDataQueried = false;
            m_onLoadData.Invoke(&message->m_setup);
            message->Use();
        }
    } else if (type == DataRequestMessage::s_type.m_id) {
        OnDataRequest(connection, buffer);
    } else if (type == DataRequestFailedMessage::s_type.m_id) {
        ReceiveDataFailure(m_dataQuery, buffer);
    } else if (type == DataSendMessage::s_type.m_id) {
        ReceiveData(m_dataQuery, buffer);
    } else if (type == MatchDataSyncResponseMessage::s_type.m_id) {
        if (isFromPeer) {
            OnMatchData(buffer);
        }
    } else if (type == InternalMessageRelay::s_type.m_id) {
        if (isFromPeer && m_matchDataSync.m_state == netMatchDataSync::kReceived) {
            const PooledMessage<InternalMessageRelay> message;
            message->Read(buffer);
            SendToSpectators(*message, kSendReliable);
            message->Use();
        }
    } else if (type == TwoMinuteWarningMessage::s_type.m_id) {
        if (isFromPeer && m_matchDataSync.m_state == netMatchDataSync::kReceived) {
            RelayDelayed<TwoMinuteWarningMessage>(buffer, true, kSendReliable);
        }
    } else if (type == MatchStatsMessage::s_type.m_id) {
        if (isFromPeer) {
            const PooledMessage<MatchStatsMessage> message;
            message->Read(buffer);
            message->Use();
            SendToSpectators(*message, kSendReliable);
        }
    } else {
        return false;
    }
    return true;
}

// ── Connections ─────────────────────────────────────────────────────────────

/** The sender leaves the session: either the one that sends the match or a spectator. */
void SpectatorNetworkClient::OnSpectatorQuit(int connection, datBitBuffer& buffer) {
    const PooledMessage<SpectatorQuitMessage> message;
    message->Read(buffer);
    if (connection != m_connection) {
        m_spectators.Remove(connection);
        return;
    }
    GetMainClock()->m_peer.Reset();
    m_isSpectating = false;
    m_connection = kNoConnection;
    SendToSpectators(*message, kSendReliable);
    m_spectators.m_count = 0;
    ClearSpectatorCount(GetLocalGamer());
}

void SpectatorNetworkClient::OnConnectionClosed(int connection) {
    if (connection != m_connection) {
        if (m_spectators.Remove(connection)) {
            RemoveOneSpectator();
        }
        return;
    }
    ResetPeerConnection(true, true);
    rage_DebugLog("MRB- #2 msgNet::kOpponentDropSpectatorMode, winner=%d forfeit=%d", 1, 1);
    PostGameMessagef(msgNet::kOpponentDropSpectatorMode, SendNowUnlessLoading(), "ii", 1, 1);
}

/** Messages about connections. True if it is one of them. */
bool SpectatorNetworkClient::OnConnectionMessage(int32_t type, int connection, datBitBuffer& buffer) {
    if (type == SpectatorQuitMessage::s_type.m_id) {
        OnSpectatorQuit(connection, buffer);
    } else if (type == DropSpectatorConnection::s_type.m_id) {
        const PooledMessage<DropSpectatorConnection> message;
        message->Read(buffer);
        ResetPeerConnection(true, message->m_viaForfeit);
        const int viaForfeit = message->m_viaForfeit ? 1 : 0;
        rage_DebugLog("MRB- msgNet::kOpponentDropSpectatorMode winner=%d forfeit=%d", 0, viaForfeit);
        PostGameMessagef(msgNet::kOpponentDropSpectatorMode, SendNowUnlessLoading(), "ii", 0, viaForfeit);
    } else {
        return false;
    }
    return true;
}

/** SpectatorNetworkClient::OnMessage @ 0x823CAA48 | size: 0x1880 */
int SpectatorNetworkClient::OnMessage(const rage::rlPeerDescriptor* from, int connection, datBitBuffer& buffer) {
    if (OnMessageBase(from, connection, buffer) == kHandled) {
        return kHandled;
    }
    const int32_t type = buffer.GetMessageType();
    if (type == g_netNotifyDropMessageType.m_id || type == g_netNotifyCloseMessageType.m_id ||
        type == g_netNotifyKillMessageType.m_id) {
        OnConnectionClosed(connection);
        return kHandled;
    }
    const bool isKnown = OnPlayMessage(type, connection, buffer) ||
                         OnReplayMessage(type, connection, buffer) ||
                         OnDataMessage(type, connection, buffer) ||
                         OnConnectionMessage(type, connection, buffer);
    return isKnown ? kHandled : kNotHandled;
}

/**
 * SpectatorNetworkClient::OnMatchTimeSync @ 0x823CC3C8 | size: 0x258
 *
 * Also finds out how much later than they happen the messages of the match are used:
 * the time that a lost message needs, but not less than the round trip and 0.1 seconds.
 */
void SpectatorNetworkClient::OnMatchTimeSync(datBitBuffer& buffer, int connection) {
    constexpr float kExtraMilliseconds = 100.0f;            // @ 0x8202D118
    constexpr float kRetransmissionFactor = 0.0015f;        // @ 0x8207A010, 1.5 times in seconds
    constexpr float kTolerance = 0.5f;

    if (m_state != kSpectator || connection == kNoConnection) {
        return;
    }
    const PooledMessage<MatchTimeSyncMessage> message;
    message->Read(buffer);
    message->Print();

    NetPeerTiming& peer = GetMainClock()->m_peer;
    const uint32_t senderPing = message->m_pingMs;
    const float oneWay = static_cast<float>(GetPing(connection) + senderPing) * kHalfMillisecond;
    peer.m_latency = 0.0f;
    peer.m_otherFrameRate = message->m_frameRate;
    SetDelayedMatchTime(false, message->m_senderTime, oneWay);
    m_hasMatchTime = true;

    if (!m_hasDelay) {
        m_delays.Reset();
        m_hasDelay = true;
        m_delay = (static_cast<float>(GetPing(connection) + senderPing) + kExtraMilliseconds) * kMillisecond;
        m_delays.AddSample(m_delay);
        return;
    }
    const auto retransmissionTime = static_cast<uint32_t>(
        GetConnections()->GetConnectionPolicies(connection)->m_retransTimeout);
    const float shortest =
        (static_cast<float>(GetPing(connection) + senderPing) + kExtraMilliseconds) * kMillisecond;
    float delay = static_cast<float>(retransmissionTime) * kRetransmissionFactor;
    if (!(delay > shortest)) {
        delay = shortest;
    }
    rage_DebugLog("setting delay %f, retrans time = %d", static_cast<double>(delay), retransmissionTime);
    m_delays.AddSample(delay);
    if (std::fabs(m_delay - m_delays.m_average) > m_delays.m_average * kTolerance) {
        m_delay = m_delays.m_average;
        m_delays.Reset();
        m_delays.AddSample(m_delay);
    }
}
