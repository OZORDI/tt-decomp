/**
 * pong_net_singles_client.cpp — life, connections and callbacks of SinglesNetworkClient
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The events are in pong_net_singles_events.cpp and the messages in
 * pong_net_singles_messages.cpp.
 */
#include "game/network/pong_net_singles_client.hpp"

#include <initializer_list>

#include "game/network/pong_net.hpp"
#include "game/network/pong_net_ball_hits.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_messages_match.hpp"
#include "game/network/pong_net_messages_session.hpp"

extern "C" void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

using pongnet::Field;
using pongnet::PongNet;
using pongnet::PooledMessage;

namespace {

constexpr int kIsHost = 0x14D;               // in the match settings, bool

/** Event for the code that shows who may serve; a conclusion from where it is posted. */
constexpr int kEmoteAcknowledged = 0x3846;

/** Game code of the original stores a pointer to this function in every client. */
int OnMessageThunk(NetworkClient* client, void* unk, int connection, rage::netBitBuffer* buffer) {
    return client->OnMessage(unk, connection, *buffer);
}

} // namespace

// ── NetSpectators ───────────────────────────────────────────────────────────

namespace pongnet {

int GetGamerConnection(void* gamer) {
    return gamer != nullptr ? FindGamerConnection(gamer) : kNoConnection;
}

/** NetSpectators::Find @ 0x82397038 | size: 0x70 */
int NetSpectators::Find(int connection) const {
    for (int i = 0; i < m_count; ++i) {
        if (GetGamerConnection(m_entries[i].m_pGamer) == connection) {
            return i;
        }
    }
    return kNotFound;
}

/** NetSpectators::Remove @ 0x823970A8 | size: 0x84 */
bool NetSpectators::Remove(int connection) {
    const int index = connection != kNoConnection ? Find(connection) : kNotFound;
    if (index < 0) {
        return false;
    }
    m_entries[index] = {};
    --m_count;
    m_entries[index] = m_entries[m_count];
    return true;
}

void NetSpectators::Add(void* gamer) {
    const int connection = FindGamerConnection(gamer);
    if (connection != kNoConnection && Find(connection) < 0) {
        m_entries[m_count++] = Entry{gamer, false};
    }
}

int NetSpectators::GetReadyConnection(int index) const {
    const int connection = GetGamerConnection(m_entries[index].m_pGamer);
    if (connection == kNoConnection) {
        return kNoConnection;
    }
    const int found = Find(connection);
    return found >= 0 && m_entries[found].m_hasMatchData ? connection : kNoConnection;
}

// ── Messages that wait in the match clock ───────────────────────────────────

namespace {

/** Removes the first message of a type that waits. */
template <class Message>
void RemovePending(NetTimedMessageSortedQueue* clock, bool use = false) {
    if (NetTimedMessageNode* node = clock->Find(Message::s_type)) {
        if (use) {
            node->m_pMessage->Use();
        }
        clock->Remove(node);
    }
}

} // namespace

/** PongNet::FindPendingHitMessage @ 0x82399478 | size: 0x78 */
PongNetMessage* PongNet::FindPendingHitMessage() {
    const NetTimedMessageNode* node = m_pClocks[0]->Find(HitMessage::s_type);
    return node != nullptr ? node->m_pMessage : nullptr;
}

/** PongNet::RemovePendingHitMessage @ 0x823994F0 | size: 0x68 */
void PongNet::RemovePendingHitMessage() {
    RemovePending<HitMessage>(m_pClocks[0]);
}

/** PongNet::RemovePendingTerminateRally @ 0x82398668 | size: 0x68 */
void PongNet::RemovePendingTerminateRally() {
    RemovePending<TerminateRallyMessage>(m_pClocks[0]);
}

/** RemovePendingReadyToServe @ 0x823999F8 | size: 0x90 */
void RemovePendingReadyToServe(NetTimedMessageSortedQueue* clock, bool use) {
    RemovePending<SignalReadyToServeMessage>(clock, use);
}

uint8_t NetworkIndex(int playerIndex) {
    constexpr int kNetworkIndex = 0x1D8;
    return static_cast<uint8_t>(Field<int32_t>(GetPlayer(playerIndex), kNetworkIndex));
}

} // namespace pongnet

// ── SinglesNetworkClient: life ──────────────────────────────────────────────

/** SinglesNetworkClient::SinglesNetworkClient @ 0x82391D80 | size: 0x218 */
SinglesNetworkClient::SinglesNetworkClient() {
    ResetHits();
    m_messageHandler.m_unk04 = this;
    m_messageHandler.m_unk08 = reinterpret_cast<void*>(&OnMessageThunk);
}

/** SinglesNetworkClient::~SinglesNetworkClient @ 0x82391FE8 | size: 0x88 */
SinglesNetworkClient::~SinglesNetworkClient() = default;

/** SinglesNetworkClient::Start @ 0x82392070 | size: 0x78 */
bool SinglesNetworkClient::Start(netGameLogic* logic, int state) {
    const bool isSet = SetState(state);
    if (isSet) {
        m_pGameLogic = logic;
        m_stateSync.Start(nullptr);
        m_dataQuery.Start(nullptr);
    }
    return isSet;
}

/** SinglesNetworkClient::Update @ 0x823920E8 | size: 0x188 */
void SinglesNetworkClient::Update() {
    m_acks.Update();

    const NetTuningData* tuning = pongnet::GetNetworkTuning();
    if (m_state == kClient && m_connection != kNoConnection &&
        pongnet::GetClock()->m_unk50 > tuning->m_timeSyncLimit) {
        RequestMatchTimeSync(m_connection);
    }
    if (m_stateSync.m_unk3C != 0) {
        m_stateSync.Update();
    }
    if (m_dataQuery.m_unk214 != 0) {
        m_dataQuery.Update();
    }
    if (m_dataRequests.m_count != 0) {
        m_dataRequests.Update();
    }
    m_spectatorSyncs.Update();

    if (m_isLoadingQueried) {
        const float resendTime = tuning->m_loadingLockQueryResendTime;
        m_loadingQueryTimer += pongnet::GetMainClock()->m_frameLength;
        if (m_connection == kNoConnection) {
            m_isLoadingQueried = false;
            m_isLoadingQuerySent = false;
            m_loadingQueryTimer = resendTime;
            PongNet::Get()->m_loadingState = PongNet::kLoadingDone;
        } else if (!m_isLoadingQuerySent && m_loadingQueryTimer > resendTime) {
            m_loadingQueryTimer -= resendTime;
            RequestLoadingState();
        }
    }
    UsePendingSwing();
}

/** SinglesNetworkClient::Reset @ 0x82392270 | size: 0xA0 */
void SinglesNetworkClient::Reset() {
    ResetBase();
    ResetPeerConnection(true, false, false);
    m_loadingQueryTimer = pongnet::GetNetworkTuning()->m_loadingLockQueryResendTime;
    ForgetStreams();
}

/** SinglesNetworkClient::vfn_9 @ 0x823941D0 | size: 0x28 */
void SinglesNetworkClient::vfn_9() {
    m_isLoadingQueried = true;
    m_isLoadingQuerySent = false;
    m_loadingQueryTimer = pongnet::GetNetworkTuning()->m_loadingLockQueryResendTime;
}

void SinglesNetworkClient::ResetHits() {
    for (HitDataMessage* hit : {&m_receivedHit, &m_sentHit}) {
        ResetBallHitState(&hit->m_hit);
        hit->m_estimatedHitTime = -1.0f;
        hit->m_playerIndex = 0xFF;
    }
}

void SinglesNetworkClient::ForgetStreams() {
    m_lastMovement = 0;
    m_playerPositions.Clear();
    m_dataRequests.Clear();
    m_spectatorSyncs.Clear();
    ResetHits();
}

// ── SinglesNetworkClient: connections ───────────────────────────────────────

/** SinglesNetworkClient::Connect @ 0x82393E48 | size: 0xC4 */
void SinglesNetworkClient::Connect(int connection, bool isHost) {
    m_connection = connection;
    ForgetStreams();
    pongnet::AttachSinglesMatch(m_pGameLogic);
    Field<bool>(pongnet::GetMatchSettings(), kIsHost) = isHost;
    m_state = isHost ? kHost : kClient;
    m_hasMatchTime = isHost;
}

/** SinglesNetworkClient::AddSpectatorConnection @ 0x82393F10 | size: 0x14C */
void SinglesNetworkClient::AddSpectatorConnection(void* gamer) {
    nop_8240E6D0("%s adding %d", "SinglesNetworkClient::AddSpectatorConnection",
                 pongnet::FindGamerConnection(gamer));
    m_spectators.Add(gamer);
    void* localGamer = pongnet::GetLocalGamer();
    SetGamerValue(localGamer, pongnet::kSpectatorCount, pongnet::GetSpectatorCount(localGamer) + 1);
}

/** SinglesNetworkClient::ResetPeerConnection @ 0x82394060 | size: 0x170 */
void SinglesNetworkClient::ResetPeerConnection(bool sendDisconnect, bool resetOwner, bool viaForfeit) {
    nop_8240E6D0("MRB- ResetPeerConnection(sendDisconnect=%d, resetOwner=%d, viaForfeit=%d)",
                 sendDisconnect, resetOwner, viaForfeit);
    if (m_connection != kNoConnection) {
        if (sendDisconnect) {
            // The original does not set the time of the message.
            const PooledMessage<DisconnectingSinglesClientMessage> message;
            SendToPeer(*message, 0);
        }
        m_connection = kNoConnection;
        pongnet::GetMainClock()->m_peer.Reset();
    }
    ResetSpectatorConnections(viaForfeit);
    if (resetOwner && m_pGameLogic != nullptr) {
        m_pGameLogic->Release();
        m_pGameLogic = nullptr;
    }
    pongnet::GetClock()->Clear();
}

/** SinglesNetworkClient::ResetSpectatorConnections @ 0x82396308 | size: 0x114 */
void SinglesNetworkClient::ResetSpectatorConnections(bool viaForfeit) {
    nop_8240E6D0("MRB- ResetSpectatorConnections( viaForfeit=%d )", viaForfeit);
    if (m_spectators.m_count == 0) {
        return;
    }
    const PooledMessage<DropSpectatorConnection> message;
    message->m_unk08 = viaForfeit;
    message->m_time = pongnet::GetFrameTime();
    for (int i = 0; i < m_spectators.m_count; ++i) {
        const int connection = pongnet::GetGamerConnection(m_spectators.m_entries[i].m_pGamer);
        if (connection != kNoConnection) {
            pongnet::SendMessage(connection, *message, pongnet::kSendReliable);
        }
    }
    m_spectators.m_count = 0;
    pongnet::ClearSpectatorCount(pongnet::GetLocalGamer());
}

/*
 * Copies of SinglesNetworkClient::SendToSpectators in the original, one for each class of message:
 *   0x82397358  ServeReadyMessage           0x823981C8  SignalReadyToServeMessage
 *   0x82397528  ServeAbortMessage           0x823985B0  SkipReplayMessage
 *   0x823976F8  PlayerUpdateMessage         0x82398900  InternalMessageRelay
 *   0x823978D0  PlayerMovementMessage       0x82398AD0  UserRequestReplayMessage
 *   0x82397AA0  PlayerStopMessage           0x82398DB0  ScoreMessage
 *   0x82397C70  ServeStartedMessage         0x82399198  ServeUnlockMessage
 *   0x82397E38  SwingStartedMessage         0x82398000  JunkSwingStartedMessage
 */

/** SinglesNetworkClient::IsConnected @ 0x82399998 | size: 0x48 */
bool SinglesNetworkClient::IsConnected(SinglesNetworkClient* client, int connection) {
    return connection == client->m_connection || client->m_spectators.Find(connection) >= 0;
}

void SinglesNetworkClient::SendToPeer(PongNetMessage& message, int flags) {
    if (m_connection != kNoConnection) {
        pongnet::SendMessage(m_connection, message, flags);
    }
}

/** Sends to the spectators that have the match data. The copies are listed above. */
void SinglesNetworkClient::SendToSpectators(PongNetMessage& message, int flags) {
    for (int i = 0; i < m_spectators.m_count; ++i) {
        const int connection = m_spectators.GetReadyConnection(i);
        if (connection != kNoConnection) {
            pongnet::SendMessage(connection, message, flags);
        }
    }
}

// ── SinglesNetworkClient: state for others ──────────────────────────────────

/** SinglesNetworkClient::IsHitMissing @ 0x823941F8 | size: 0x70 */
bool SinglesNetworkClient::IsHitMissing() const {
    const pongnet::NetBallHitManager* hits = pongnet::GetBallHitManager();
    if (m_ballOwner.m_isOwner) {
        return hits->m_ownHits.m_count <= 0;
    }
    return hits->m_receivedHits.m_count > 0;
}

/** SinglesNetworkClient::RequestLoadingState @ 0x82396598 | size: 0xF4 */
void SinglesNetworkClient::RequestLoadingState() {
    const PooledMessage<LoadingStateRequestMessage> message;
    SendToPeer(*message, pongnet::kSendReliable);
    m_isLoadingQuerySent = true;
}

/** SinglesNetworkClient::StorePlayerPositions @ 0x823966F0 | size: 0x138 */
void SinglesNetworkClient::StorePlayerPositions() {
    constexpr int kPlayMode = 0x1CC;
    struct PlayerPlace {
        float   m_x;
        float   m_z;
        int32_t m_playMode;
    };

    PlayerPlace places[2];
    for (int i = 0; i < 2; ++i) {
        pongPlayer* player = pongnet::FindPlayer(i);
        const float* position = pongnet::PlayerPosition(player);
        places[i] = {position[0], position[2], Field<int32_t>(player, kPlayMode)};
    }
    m_playerPositions.Clear();
    m_playerPositions.Append(places);
}

/** SinglesNetworkClient::SendMatchData @ 0x82395D90 | size: 0x1E8 */
void SinglesNetworkClient::SendMatchData() {
    StorePlayerPositions();

    const PooledMessage<MatchDataSyncResponseMessage> message;
    message->m_unk08 = 2;
    message->m_unk0C = m_pGameLogic->m_currentState;
    message->m_time = pongnet::GetFrameTime();
    message->m_matchState = Field<netMatchState>(pongnet::GetMatch(), 0x04);
    message->m_data.Clear();
    message->m_data.AppendBytes(m_playerPositions.m_data, m_playerPositions.m_byteCount);

    const int count = m_spectatorSyncs.m_count;
    for (int i = 0; i < count; ++i) {
        const pongnet::netSpectatorSync* sync = m_spectatorSyncs.Get(i);
        if (sync != nullptr && sync->m_startTime != FLT_MAX) {
            continue;   // has the data already
        }
        if (sync != nullptr && sync->m_connection != kNoConnection) {
            const int spectator = m_spectators.Find(sync->m_connection);
            if (spectator >= 0) {
                m_spectators.m_entries[spectator].m_hasMatchData = true;
            }
            pongnet::SendMessage(sync->m_connection, *message, pongnet::kSendReliable);
        }
        m_spectatorSyncs.Start(i);
    }
}

// ── SinglesNetworkClient: callbacks ─────────────────────────────────────────

/** SinglesNetworkClient::OnServeAcknowledged @ 0x823966B8 | size: 0x10 */
void SinglesNetworkClient::OnServeAcknowledged(SinglesNetworkClient* client) {
    client->m_ballOwner.OnEvent(pongnet::NetBallOwner::kServeAcknowledged);
}

/** SinglesNetworkClient::OnHitAcknowledged @ 0x823966C8 | size: 0x10 */
void SinglesNetworkClient::OnHitAcknowledged(SinglesNetworkClient* client) {
    client->m_ballOwner.OnEvent(pongnet::NetBallOwner::kHitAcknowledged);
}

/** SinglesNetworkClient::OnEmoteAcknowledged @ 0x823966D8 | size: 0x18 */
void SinglesNetworkClient::OnEmoteAcknowledged(SinglesNetworkClient* /*client*/) {
    pongnet::PostEvent(kEmoteAcknowledged, pongnet::kEvent40);
}

/** SinglesNetworkClient::GetLogicState @ 0x82396690 | size: 0x10 */
void SinglesNetworkClient::GetLogicState(SinglesNetworkClient* client, int32_t* state) {
    *state = client->m_pGameLogic->m_currentState;
}

/** SinglesNetworkClient::GetConnection @ 0x823966A0 | size: 0x14 */
void SinglesNetworkClient::GetConnection(SinglesNetworkClient* client, int32_t* connection) {
    *connection = client->m_connection;
}
