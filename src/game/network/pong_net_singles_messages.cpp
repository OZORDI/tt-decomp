/**
 * pong_net_singles_messages.cpp — SinglesNetworkClient: messages of the other machines
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include <cstdio>

#include "game/network/pong_net.hpp"
#include "game/network/pong_net_ball_hits.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_messages_match.hpp"
#include "game/network/pong_net_messages_rally.hpp"
#include "game/network/pong_net_messages_session.hpp"
#include "game/network/pong_net_singles_client.hpp"
#include "game/network/pong_remote_player.hpp"

extern "C" void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

int GetSlotCharacter(int slot);                          // @ 0x821C9B70

using pongnet::Field;
using pongnet::kSendNow;
using pongnet::kSendReliable;
using pongnet::NetBallOwner;
using pongnet::PongNet;
using pongnet::PooledMessage;
using rage::netBitBuffer;

namespace {

constexpr float kHalfMillisecond = 0.0005f;   // @ 0x8202D064, one way of a round trip in milliseconds

// Game events
constexpr int kEmoteUsed = 0x3847;
constexpr int kConnectionLost = 0x381C;

// Offsets in the player
constexpr int kPlayMode = 0x1CC;
constexpr int kRemotePlayer = 0x1F4;
constexpr int kEstimatedHitTime = 0x1724;
constexpr int kBallHitTime = 0x17E0;

/** Index in the player manager of a player that a message names, -1 without such a player. */
int PlayerIndexOf(uint8_t networkIndex) {
    pongPlayer* player = pongnet::FindPlayer(networkIndex);
    return player != nullptr ? pongnet::PlayerIndex(player) : -1;
}

/** True if this player hit the ball last. */
bool WasLastHitBy(int playerIndex) {
    return pongnet::GetBallHitManager()->m_hits.IsLastOf(playerIndex);
}

} // namespace

// ── Common parts ────────────────────────────────────────────────────────────

/** Uses a message and passes it on to the spectators. Several parts of OnMessage. */
template <class Message>
void SinglesNetworkClient::UseAndRelay(netBitBuffer& buffer, int flags) {
    const PooledMessage<Message> message;
    message->Read(buffer);
    message->Use();
    SendToSpectators(*message, flags);
}

/** Drops a message about the movement that comes after a later one. Two parts of OnMessage. */
template <class Message>
void SinglesNetworkClient::RelayAndUseMovement(netBitBuffer& buffer) {
    const uint16_t number = buffer.GetHeaderWord0();
    if (static_cast<int16_t>(number - m_lastMovement) <= 0) {
        return;
    }
    m_lastMovement = number;
    const PooledMessage<Message> message;
    message->Read(buffer);
    SendToSpectators(*message, 0);
    message->Use();
}

// ── Ball ────────────────────────────────────────────────────────────────────

/** SinglesNetworkClient::OnHitData @ 0x82395590 | size: 0x1BC */
int SinglesNetworkClient::OnHitData(netBitBuffer& buffer) {
    if (m_connection == kNoConnection || !m_hasMatchTime) {
        return kNoPlayer;
    }
    m_receivedHit.Read(buffer);
    const netBallHitData& hit = m_receivedHit.m_hit;
    nop_8240E6D0("received HitDataMessage %d %d %d %s", hit.GameCount(), hit.RallyCount(),
                 hit.UpdateCount(), pongnet::FormatCurrentTime());
    if (!m_receivedHit.CanUse()) {
        return kNoPlayer;
    }

    const uint8_t networkIndex = m_receivedHit.m_playerIndex;
    const int playerIndex = PlayerIndexOf(networkIndex);
    const pongnet::PongBallHitDataStack& received = pongnet::GetBallHitManager()->m_receivedHits;
    const bool isFinalKnown =
        received.m_count != 0 && received.m_records[received.m_count - 1]->m_hit.IsFinalized();
    if (!m_ballOwner.m_isOwner && !isFinalKnown) {
        m_receivedHit.Use();
        if (!WasLastHitBy(PlayerIndexOf(networkIndex))) {
            pongPlayer* player = pongnet::FindPlayer(networkIndex);
            AddHitMessage(networkIndex == 0,
                          player != nullptr ? Field<float>(player, kEstimatedHitTime) : -1.0f);
        }
    }
    return playerIndex;
}

/**
 * SinglesNetworkClient::AddHitMessage @ 0x823960C0 | size: 0x130
 *
 * Plans the hit of the other player. It takes the place of one that was planned before.
 */
void SinglesNetworkClient::AddHitMessage(bool isHomePlayer, float hitTime) {
    if (PongNet::Get()->FindPendingHitMessage() != nullptr) {
        PongNet::Get()->RemovePendingHitMessage();
    } else {
        nop_8240E6D0("adding hit message for %s %s", isHomePlayer ? "kHomePlayer" : "kAwayPlayer",
                     pongnet::FormatCurrentTime());
    }

    HitMessage* message = HitMessage::Allocate();
    constexpr int kShortestFlight = 0x11C;   // in the match settings, seconds between two hits
    const auto* lastHit = pongnet::GetBallHitManager()->m_hits.m_pLast;
    if (lastHit != nullptr && lastHit->m_event.m_time != -1.0f) {
        const float soonest =
            Field<float>(pongnet::GetMatchSettings(), kShortestFlight) + lastHit->m_event.m_time;
        if (hitTime < soonest) {
            nop_8240E6D0("ValidateHitTimeEstimate returnring soonest hit time %f, estimated %f",
                         static_cast<double>(soonest), static_cast<double>(hitTime));
            hitTime = soonest;
        }
    }
    message->Set(isHomePlayer ? 0 : 1, hitTime);
    pongnet::GetClock()->Add(message);
}

/** SinglesNetworkClient::HandleBallHitMessage @ 0x82395750 | size: 0x1C8 */
void SinglesNetworkClient::HandleBallHitMessage(netBitBuffer& buffer) {
    const PooledMessage<BallHitMessage> message;
    message->Read(buffer);
    if (!message->CanUse() || WasLastHitBy(PlayerIndexOf(message->m_playerIndex))) {
        return;
    }
    nop_8240E6D0("%s %s", "SinglesNetworkClient::HandleBallHitMessage", pongnet::FormatCurrentTime());

    Field<float>(pongnet::FindPlayer(message->m_playerIndex), kBallHitTime) = message->m_time;
    if (PongNet::Get()->FindPendingHitMessage() != nullptr) {
        PongNet::Get()->RemovePendingHitMessage();
    } else {
        char text[50];   // for a debug print that is not in the retail game
        snprintf(text, sizeof(text), "%s %s", message->m_playerIndex == 0 ? "kHomePlayer" : "kAwayPlayer",
                 pongnet::FormatCurrentTime());
    }
    HitMessage* hit = HitMessage::Allocate();
    hit->Set(message->m_playerIndex, message->m_time);
    pongnet::GetClock()->Add(hit);
}

/**
 * SinglesNetworkClient::OnSwingStarted @ 0x82395918 | size: 0x134
 *
 * The swing has to wait if the ball has not been hit by the player before, see
 * UsePendingSwing. A swing that waits already is lost with its message.
 */
int SinglesNetworkClient::OnSwingStarted(netBitBuffer& buffer) {
    nop_8240E6D0("HandleSwingStartMessage %s", pongnet::FormatCurrentTime());
    SwingStartedMessage* message = SwingStartedMessage::Allocate();
    message->Read(buffer);
    SendToSpectators(*message, 0);

    if (!WasLastHitBy(PlayerIndexOf(message->m_playerIndex) == 0 ? 1 : 0)) {
        m_pPendingSwing = message;
        return kNoPlayer;
    }
    message->Use();
    const int playerIndex = PlayerIndexOf(message->m_playerIndex);
    message->ReturnToPool();
    return playerIndex;
}

/** SinglesNetworkClient::UsePendingSwing @ 0x82395A50 | size: 0xF0 */
void SinglesNetworkClient::UsePendingSwing() {
    if (m_pPendingSwing == nullptr ||
        !WasLastHitBy(PlayerIndexOf(m_pPendingSwing->m_playerIndex) == 0 ? 1 : 0)) {
        return;
    }
    m_pPendingSwing->Use();
    pongnet::GetBallHitManager()->OnMessage(SwingStartedMessage::s_type.m_id,
                                            PlayerIndexOf(m_pPendingSwing->m_playerIndex));
    m_pPendingSwing->ReturnToPool();
    m_pPendingSwing = nullptr;
}

// ── Serve and player ────────────────────────────────────────────────────────

/** Part of OnMessage */
void SinglesNetworkClient::OnPlayerUpdate(netBitBuffer& buffer) {
    constexpr int kImportantParts = 0x7C;   // see SendPlayerState

    const PooledMessage<PlayerUpdateMessage> message;
    message->Read(buffer);
    SendToSpectators(*message, (message->m_state.m_tag & kImportantParts) != 0 ? kSendReliable : 0);
    message->Use();
}

/** Uses the serve, or keeps it until the player is ready for it. Part of OnMessage. */
void SinglesNetworkClient::OnServeStarted(netBitBuffer& buffer) {
    constexpr int kServing = 3;   // play mode

    m_ballOwner.OnEvent(NetBallOwner::kServeReceived);
    ServeStartedMessage* message = ServeStartedMessage::Allocate();
    message->Read(buffer);

    pongPlayer* player = pongnet::FindPlayer(message->m_playerIndex);
    if (Field<int32_t>(player, kPlayMode) == kServing) {
        SendToSpectators(*message, kSendReliable);
        message->Use();
        message->ReturnToPool();
        return;
    }
    auto* remotePlayer = static_cast<pongRemotePlayer*>(pongnet::Pointer(player, kRemotePlayer));
    pongnet::netRemoteServe& serve = remotePlayer->m_serve;
    if (serve.m_pMessage != nullptr) {
        serve.m_pMessage->ReturnToPool();
    }
    serve.m_pMessage = message;
    serve.m_isPreparing = true;
    SendToSpectators(*message, kSendReliable);
}

/** Allows the serve here at the time when the answer arrives there. Part of OnMessage. */
void SinglesNetworkClient::OnRemoteServeReady(netBitBuffer& buffer) {
    const PooledMessage<RemoteServeReadyMessage> ready;
    ready->Read(buffer);
    const int roundTrip = GetPing(m_connection) + ready->m_unk0C;
    const float unlockTime = static_cast<float>(roundTrip) * kHalfMillisecond +
                             pongnet::GetNetworkTuning()->m_serveTimeDelay + pongnet::GetFrameTime();
    nop_8240E6D0("Received RemoteServeReadyMessage at %s", pongnet::FormatCurrentTime());
    nop_8240E6D0("Unlocking Serve at %s", pongnet::FormatTime(unlockTime));

    ServeUnlockMessage* unlock = ServeUnlockMessage::Allocate();
    unlock->Set(ready->m_playerIndex, unlockTime);
    pongnet::LockServe(pongnet::FindPlayer(unlock->m_playerIndex));
    pongnet::GetClock()->Add(unlock);
    SendToPeer(*unlock, kSendReliable);
    SendToSpectators(*unlock, kSendReliable);
}

/** Part of OnMessage */
void SinglesNetworkClient::OnServeUnlock(netBitBuffer& buffer) {
    pongnet::NetTimedMessageSortedQueue* clock = pongnet::GetClock();
    if (pongnet::NetTimedMessageNode* pending = clock->Find(ServeUnlockMessage::s_type)) {
        clock->Remove(pending);
    }
    ServeUnlockMessage* message = ServeUnlockMessage::Allocate();
    message->Read(buffer);
    pongnet::LockServe(pongnet::FindPlayer(message->m_playerIndex));
    nop_8240E6D0("Received ServeUnlockMessage at %s", pongnet::FormatCurrentTime());
    nop_8240E6D0("Unlocking Serve at %s", pongnet::FormatTime(message->m_time));
    clock->Add(message);
    SendToSpectators(*message, kSendReliable);
}

/** Messages about the players and the ball. True if it is one of them. Part of OnMessage. */
bool SinglesNetworkClient::OnPlayerMessage(int32_t type, netBitBuffer& buffer, int* hitPlayer) {
    // Most of these mean nothing before the clocks of the machines agree.
    if (type == HitDataMessage::s_type.m_id) {
        *hitPlayer = OnHitData(buffer);
    } else if (type == PlayerUpdateMessage::s_type.m_id) {
        if (m_hasMatchTime) {
            OnPlayerUpdate(buffer);
        }
    } else if (type == PlayerMovementMessage::s_type.m_id) {
        if (m_hasMatchTime) {
            RelayAndUseMovement<PlayerMovementMessage>(buffer);
        }
    } else if (type == PlayerStopMessage::s_type.m_id) {
        if (m_hasMatchTime) {
            RelayAndUseMovement<PlayerStopMessage>(buffer);
        }
    } else if (type == SignalReadyToServeMessage::s_type.m_id) {
        if (m_hasMatchTime) {
            UseAndRelay<SignalReadyToServeMessage>(buffer, kSendReliable);
        }
    } else if (type == ServeReadyMessage::s_type.m_id) {
        if (m_hasMatchTime) {
            UseAndRelay<ServeReadyMessage>(buffer, kSendReliable);
        }
    } else if (type == ServeAbortMessage::s_type.m_id) {
        if (m_hasMatchTime) {
            UseAndRelay<ServeAbortMessage>(buffer, kSendReliable);
        }
    } else if (type == ServeStartedMessage::s_type.m_id) {
        if (m_hasMatchTime) {
            OnServeStarted(buffer);
        }
    } else if (type == RemoteServeReadyMessage::s_type.m_id) {
        OnRemoteServeReady(buffer);
    } else if (type == ServeUnlockMessage::s_type.m_id) {
        OnServeUnlock(buffer);
    } else if (type == SwingStartedMessage::s_type.m_id) {
        nop_8240E6D0("SwingStartedMessage received %s", pongnet::FormatCurrentTime());
        if (m_hasMatchTime) {
            *hitPlayer = OnSwingStarted(buffer);
        }
    } else if (type == JunkSwingStartedMessage::s_type.m_id) {
        if (m_hasMatchTime) {
            UseAndRelay<JunkSwingStartedMessage>(buffer, 0);
        }
    } else {
        return false;
    }
    return true;
}

// ── State and data ──────────────────────────────────────────────────────────

/** False if the machines are being synchronised. Part of OnMessage. */
bool SinglesNetworkClient::OnStateSyncRequest(int connection, netBitBuffer& buffer) {
    const PooledMessage<StateSyncRequestMessage> message;
    message->Read(buffer);
    const float delay = static_cast<float>(message->m_pingMs + GetPing(connection)) * kHalfMillisecond;
    if (m_stateSync.m_unk3C != 0) {
        m_stateSync.m_extraTime = delay;
        m_stateSync.m_wasAnswered = true;
        return true;
    }
    const netCallback getState{this, reinterpret_cast<void*>(&GetLogicState), nullptr,
                               netCallback::kWithEvent};
    const netCallback getConnection{this, reinterpret_cast<void*>(&GetConnection), nullptr,
                                    netCallback::kWithEvent};
    if (!m_stateSync.StartSync(getState, getConnection, message->m_syncState, delay,
                               m_pGameLogic->GetStateName(message->m_syncState))) {
        return false;
    }
    m_stateSync.m_waitTime = message->m_waitTime;
    return true;
}

/** Part of OnMessage */
void SinglesNetworkClient::OnDataRequest(int connection, netBitBuffer& buffer) {
    if (pongnet::IsLoopInState8(false)) {
        const PooledMessage<DataRequestFailedMessage> failed;
        failed->m_unk08 = 1;
        failed->m_time = pongnet::GetFrameTime();
        pongnet::SendMessage(connection, *failed, kSendReliable | kSendNow);
        return;
    }
    const PooledMessage<DataRequestMessage> message;
    message->Read(buffer);
    if (IsConnected(this, connection)) {
        const auto isReady = reinterpret_cast<pongnet::netDataRequest::IsReadyFunction>(&IsConnected);
        m_dataRequests.Add(message->m_unk08, connection, {this, isReady});
    }
}

/** Part of OnMessage */
void SinglesNetworkClient::OnDataSend(netBitBuffer& buffer) {
    constexpr int kWaitingForData = 2;

    if (m_dataQuery.m_unk214 != kWaitingForData) {
        return;
    }
    const PooledMessage<DataSendMessage> message;
    message->Read(buffer);
    m_dataQuery.m_block.AppendBytes(message->m_data.m_data, message->m_data.m_byteCount);
    m_dataQuery.m_result = NetDataQuery::kReceived;
}

/** Part of OnMessage */
void SinglesNetworkClient::OnLoadingStateRequest(int connection) {
    // The original does not set the time of the message.
    const PooledMessage<LoadingStateResponseMessage> message;
    message->m_unk08 = static_cast<uint16_t>(PongNet::Get()->m_loadingState);
    pongnet::SendMessage(connection, *message, kSendReliable);
}

/** Part of OnMessage */
void SinglesNetworkClient::OnLoadingStateResponse(netBitBuffer& buffer) {
    const PooledMessage<LoadingStateResponseMessage> message;
    message->Read(buffer);
    if (message->m_unk08 == PongNet::kLoadingWaiting || message->m_unk08 == PongNet::kLoadingDone) {
        m_isLoadingQueried = false;
        PongNet::Get()->m_loadingState = PongNet::kLoadingDone;
    }
    m_isLoadingQuerySent = false;
    m_loadingQueryTimer = 0.0f;
}

/** Tells the spectators what to load. Part of OnMessage. */
void SinglesNetworkClient::OnLoadDataQuery() {
    constexpr int kLevel = 0x28, kUnk50 = 0x50, kUnk5C = 0x5C, kIsHost = 0x14D;

    if (m_spectators.m_count == 0) {
        return;
    }
    void* settings = pongnet::GetMatchSettings();
    const PooledMessage<LoadDataQueryResponse> message;
    netMatchSetup& setup = message->m_setup;
    setup.m_players[0].m_character = static_cast<int8_t>(GetSlotCharacter(0));
    setup.m_players[0].m_unk01 = static_cast<int8_t>(Field<int32_t>(settings, kUnk50));
    setup.m_players[1].m_character = static_cast<int8_t>(GetSlotCharacter(1));
    setup.m_players[1].m_unk01 = static_cast<int8_t>(Field<int32_t>(settings, kUnk5C));
    setup.m_level = static_cast<int8_t>(Field<int32_t>(settings, kLevel));
    setup.m_unk05 = static_cast<int8_t>(PongNet::Get()->m_loadingState);
    setup.m_isHost = Field<bool>(settings, kIsHost);
    for (int i = 0; i < m_spectators.m_count; ++i) {
        const int connection = pongnet::GetGamerConnection(m_spectators.m_entries[i].m_pGamer);
        if (connection != kNoConnection) {
            pongnet::SendMessage(connection, *message, kSendReliable);
        }
    }
}

/** Messages about the state and the data of the game. True if it is one. Part of OnMessage. */
bool SinglesNetworkClient::OnSyncMessage(int32_t type, int connection, netBitBuffer& buffer, int* result) {
    if (type == StateSyncRequestMessage::s_type.m_id) {
        if (!OnStateSyncRequest(connection, buffer)) {
            *result = kNotHandled;
        }
    } else if (type == StateSyncMessage::s_type.m_id) {
        const PooledMessage<StateSyncMessage> message;
        message->Read(buffer);
        m_stateSync.m_unk47 = 1;
        m_stateSync.SetNextState(NetStateSync::kWaitTime);
        m_stateSync.Update();
    } else if (type == DataRequestMessage::s_type.m_id) {
        OnDataRequest(connection, buffer);
    } else if (type == DataRequestFailedMessage::s_type.m_id) {
        const PooledMessage<DataRequestFailedMessage> message;
        message->Read(buffer);
        if (m_dataQuery.m_unk214 != 0) {
            m_dataQuery.m_result = NetDataQuery::kFailed;
        }
    } else if (type == DataSendMessage::s_type.m_id) {
        OnDataSend(buffer);
    } else if (type == LoadingStateRequestMessage::s_type.m_id) {
        OnLoadingStateRequest(connection);
    } else if (type == LoadingStateResponseMessage::s_type.m_id) {
        OnLoadingStateResponse(buffer);
    } else if (type == LoadDataQuery::s_type.m_id) {
        OnLoadDataQuery();
    } else if (type == MatchDataSyncMessage::s_type.m_id) {
        const PooledMessage<MatchDataSyncMessage> message;
        message->Read(buffer);
        message->Use();
        const auto isWaiting = reinterpret_cast<pongnet::netSpectatorSync::IsWaitingFunction>(&IsConnected);
        m_spectatorSyncs.Add(connection, {this, isWaiting});
        pongnet::SendMatchDataIfPossible(m_pGameLogic);
    } else {
        return false;
    }
    return true;
}

// ── Match and spectators ────────────────────────────────────────────────────

/** SinglesNetworkClient::UsePendingEmote @ 0x82395F78 | size: 0x144 */
void SinglesNetworkClient::UsePendingEmote() {
    constexpr int kReplayState = 0x15;

    if (m_pPendingEmote == nullptr || m_pGameLogic->m_currentState != kReplayState) {
        return;
    }
    m_pPendingEmote->Use();
    if (m_spectators.m_count != 0) {
        SendReplayScore(*m_pPendingEmote);
    }
    pongnet::PostEvent(kEmoteUsed, pongnet::kEvent40);
    m_pPendingEmote->ReturnToPool();
    m_pPendingEmote = nullptr;
}

/** SinglesNetworkClient::OnSpectatorConnectRequest @ 0x82395B40 | size: 0x250 */
void SinglesNetworkClient::OnSpectatorConnectRequest(void* /*unk*/, int connection, netBitBuffer& /*buffer*/) {
    void* gamer = pongnet::FindGamerWithConnection(connection);
    if (gamer != nullptr && CanAddSpectator(gamer, connection)) {
        AddSpectatorConnection(gamer);
        const PooledMessage<AcceptSpectatorMessage> message;
        message->SetFromMatch();
        if (connection != kNoConnection) {
            pongnet::SendMessage(connection, *message, kSendReliable);
        }
        return;
    }
    // The original does not set the time of the message.
    const PooledMessage<DenySpectatorMessage> message;
    if (connection != kNoConnection) {
        pongnet::SendMessage(connection, *message, kSendReliable);
    }
}

/**
 * Whether the machine takes one more spectator. A member of the session of the match may
 * have any place, others only one of the first two. Of the two players, the one with
 * fewer spectators takes the next. Part of OnSpectatorConnectRequest.
 */
bool SinglesNetworkClient::CanAddSpectator(void* gamer, int connection) const {
    constexpr int kPlacesForOthers = 2;

    const int count = m_spectators.m_count;
    if (count == pongnet::NetSpectators::kMaxSpectators ||
        m_spectators.Find(connection) != pongnet::NetSpectators::kNotFound) {
        return false;
    }
    if (count >= kPlacesForOthers && !pongnet::IsMatchSessionMember(gamer)) {
        return false;
    }
    void* opponent = pongnet::GetOpponentGamer();
    return opponent == nullptr ||
           pongnet::GetSpectatorCount(opponent) >= pongnet::GetSpectatorCount(pongnet::GetLocalGamer());
}

/** Part of OnMessage */
void SinglesNetworkClient::OnGameEventRelay(netBitBuffer& buffer) {
    const PooledMessage<InternalMessageRelay> message;
    message->Read(buffer);
    SendToSpectators(*message, 0);
    message->Use();
}

/** Part of OnMessage */
void SinglesNetworkClient::OnConnectionClosed(int connection) {
    if (connection != m_connection) {
        if (m_spectators.Remove(connection)) {
            pongnet::RemoveOneSpectator();
        }
    } else if (m_pGameLogic != nullptr) {
        pongnet::PostEvent(kConnectionLost, pongnet::kEvent80);
        ResetPeerConnection(false, true, true);
    }
}

/** Messages about the match and its spectators. True if it is one. Part of OnMessage. */
bool SinglesNetworkClient::OnMatchMessage(int32_t type, void* unk, int connection,
                                          netBitBuffer& buffer) {
    if (type == SkipReplayMessage::s_type.m_id) {
        const PooledMessage<SkipReplayMessage> message;
        message->Read(buffer);
        message->Print();
        message->Use();
        SendToSpectators(*message, kSendReliable);
    } else if (type == UserRequestReplayMessage::s_type.m_id) {
        UseAndRelay<UserRequestReplayMessage>(buffer, kSendReliable);
    } else if (type == DisconnectingSinglesClientMessage::s_type.m_id) {
        m_connection = kNoConnection;
        pongnet::GetMainClock()->m_peer.Reset();
        Reset();
    } else if (type == PointDeclaredMessage::s_type.m_id) {
        const PooledMessage<PointDeclaredMessage> message;
        message->Read(buffer);
        message->Use();
    } else if (type == BallHitMessage::s_type.m_id) {
        HandleBallHitMessage(buffer);
    } else if (type == ReplayEmoteMessage::s_type.m_id) {
        m_pPendingEmote = ReplayEmoteMessage::Allocate();
        m_pPendingEmote->Read(buffer);
        int8_t& player = m_pPendingEmote->m_unk08;
        if (player != -1) {
            player = player == 0 ? 1 : 0;   // the two players are the other way round there
        }
        UsePendingEmote();
    } else if (type == SpectatorConnectRequest::s_type.m_id) {
        OnSpectatorConnectRequest(unk, connection, buffer);
    } else if (type == RemoveSpectatorMessage::s_type.m_id || type == SpectatorQuitMessage::s_type.m_id) {
        if (m_spectators.Remove(connection)) {
            pongnet::RemoveOneSpectator();
        }
    } else if (type == InternalMessageRelay::s_type.m_id) {
        OnGameEventRelay(buffer);
    } else {
        return false;
    }
    return true;
}

/** SinglesNetworkClient::OnMessage @ 0x82394268 | size: 0x1328 */
int SinglesNetworkClient::OnMessage(void* unk, int connection, netBitBuffer& buffer) {
    const int32_t type = buffer.GetHeaderValue14();
    const bool wasOwner = m_ballOwner.m_isOwner;
    if (OnMessageBase(unk, connection, buffer) == kHandled) {
        return kHandled;
    }
    if (connection == kNoConnection) {
        return kNotHandled;
    }

    if (type == g_netNotifyDropMessageType.m_id || type == g_netNotifyCloseMessageType.m_id ||
        type == g_netNotifyKillMessageType.m_id) {
        OnConnectionClosed(connection);
        return kHandled;
    }
    int hitPlayer = kNoPlayer;
    int result = kHandled;
    if (OnPlayerMessage(type, buffer, &hitPlayer)) {
        if (!wasOwner && hitPlayer != kNoPlayer && static_cast<uint32_t>(hitPlayer) <= 1) {
            pongnet::GetBallHitManager()->OnMessage(type, hitPlayer);
        }
    } else if (!OnSyncMessage(type, connection, buffer, &result) &&
               !OnMatchMessage(type, unk, connection, buffer)) {
        result = kNotHandled;
    }
    return result;
}
