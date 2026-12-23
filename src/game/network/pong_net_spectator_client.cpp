/**
 * pong_net_spectator_client.cpp — life, connections and events of SpectatorNetworkClient
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The messages are in pong_net_spectator_messages.cpp.
 */
#include "game/network/pong_net_spectator_client.hpp"

#include "game/creature/pong_creature.hpp"
#include "game/creature/pong_mover.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_data_transfer.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_messages_match.hpp"
#include "game/network/pong_net_messages_session.hpp"
#include "game/network/pong_remote_player.hpp"

void pongPlayer_SetPlayMode(pongPlayer* player, int32_t playMode);   // @ 0x82195C00

using pongnet::Field;
using pongnet::kSendNow;
using pongnet::kSendReliable;
using pongnet::PooledMessage;

namespace {

/** What the events do; the names are conclusions from that. */
enum SpectatorEvent : int {
    kUnk861 = 0x861,
    kRequestData = 0x3808,      // the argument is the event that fills the data on the other machine
    kDropSpectators = 0x3821,
    kLockTimeIf = 0x3824,       // locks the match time if the argument is not 0, else unlocks it
    kLockTime = 0x3825,
    kUnlockTime = 0x3826,
    kDataIsReady = 0x382A,
    kLeave = 0x382F,
};

} // namespace

// ── Life ────────────────────────────────────────────────────────────────────

/** SpectatorNetworkClient::SpectatorNetworkClient @ 0x823CA2A0 | size: 0x164 */
SpectatorNetworkClient::SpectatorNetworkClient() {
    m_messageHandler.m_pObject = this;
    m_messageHandler.m_pFunction = reinterpret_cast<void*>(&DispatchMessage);
}

/** SpectatorNetworkClient::~SpectatorNetworkClient @ 0x823CA458 | size: 0x6C */
SpectatorNetworkClient::~SpectatorNetworkClient() = default;

/** SpectatorNetworkClient::Start @ 0x823CA4C8 | size: 0x60 */
bool SpectatorNetworkClient::Start(gmLogic* logic, int state) {
    const bool isSet = SetState(state);
    if (isSet) {
        m_pGameLogic = logic;
        m_dataQuery.Start(nullptr);
    }
    return isSet;
}

/** SpectatorNetworkClient::Update @ 0x823CA530 | size: 0xB8 */
void SpectatorNetworkClient::Update() {
    m_acks.Update();
    if (m_connection != kNoConnection &&
        pongnet::GetClock()->m_unk50 > pongnet::GetNetworkTuning()->m_timeSyncLimit) {
        RequestMatchTimeSync(m_connection);
    }
    if (m_dataQuery.m_unk214 != 0) {
        m_dataQuery.Update();
    }
    if (m_dataRequests.m_count != 0) {
        m_dataRequests.Update();
    }
}

/** SpectatorNetworkClient::Reset @ 0x823CA5E8 | size: 0x3C */
void SpectatorNetworkClient::Reset() {
    ResetBase();
    ResetPeerConnection(false, false);
}

// ── Connections ─────────────────────────────────────────────────────────────

/** SpectatorNetworkClient::IsConnected @ 0x823CE798 | size: 0x44 */
bool SpectatorNetworkClient::IsConnected(SpectatorNetworkClient* client, int connection) {
    return connection == client->m_connection || client->m_spectators.Find(connection) >= 0;
}

/*
 * Copies of SpectatorNetworkClient::SendToSpectators in the original that are not inlined:
 *   0x823CDE70  UserRequestReplayMessage    0x823CE360  SpectatorQuitMessage
 *   0x823CE4A8  InternalMessageRelay
 */
void SpectatorNetworkClient::SendToSpectators(PongNetMessage& message, int flags) {
    m_spectators.SendToReady(message, flags);
}

void SpectatorNetworkClient::ForgetMatchData() {
    m_matchDataKind = 0;
    m_matchData.Clear();
    m_places = 0;
    m_matchState = -1;
}

/** SpectatorNetworkClient::Connect @ 0x823CC2C8 | size: 0x100 */
void SpectatorNetworkClient::Connect(int connection) {
    constexpr int kIsHost = 0x14D;   // in the match settings, bool

    m_matchDataSync.m_state = netMatchDataSync::kResetting;
    m_unk11B1 = false;
    m_hasDelay = false;
    m_delay = 0.0f;
    m_delays.Reset();
    ResetMatchTime();
    m_matchDataSync.Reset(netMatchDataSync::kNone);
    ForgetMatchData();
    m_dataRequests.Clear();
    m_hasMatchTime = false;
    pongnet::GetClock()->Clear();
    m_queue.Clear();
    for (netGamerId& gamer : m_gamers) {
        gamer.m_name[0] = '\0';
        gamer.m_id = 0;
    }
    m_unk11B1 = false;
    pongnet::GetMainClock()->m_peer.Reset();
    m_unk3E4 = false;
    m_spectators.m_count = 0;
    m_connection = connection;
    Field<bool>(pongnet::GetMatchSettings(), kIsHost) = false;
    m_state = kState3;
    m_hasMatchTime = false;
}

/** SpectatorNetworkClient::ResetPeerConnection @ 0x823CCCD8 | size: 0x21C */
void SpectatorNetworkClient::ResetPeerConnection(bool dropSpectators, bool viaForfeit) {
    m_matchDataSync.m_state = netMatchDataSync::kResetting;
    m_unk11B1 = false;
    pongnet::GetMainClock()->m_peer.Reset();
    m_unk3E4 = false;
    m_hasDelay = false;
    m_delay = 0.0f;
    m_connection = kNoConnection;
    m_delays.Reset();
    ResetMatchTime();
    pongnet::GetClock()->Clear();
    m_matchDataSync.Reset(netMatchDataSync::kNone);
    ForgetMatchData();
    m_dataRequests.Clear();
    m_queue.Clear();
    m_unk11B1 = false;

    if (m_spectators.m_count == 0 || !dropSpectators) {
        return;
    }
    const PooledMessage<DropSpectatorConnection> message;
    message->m_unk08 = viaForfeit;
    message->m_time = pongnet::GetFrameTime();
    SendToSpectators(*message, kSendReliable);
    m_spectators.m_count = 0;
    pongnet::ClearSpectatorCount(pongnet::GetLocalGamer());
}

/** SpectatorNetworkClient::RequestMatchData @ 0x823CC620 | size: 0xEC */
void SpectatorNetworkClient::RequestMatchData() {
    m_unk11B1 = true;
    const PooledMessage<MatchDataSyncMessage> message;
    message->m_time = pongnet::GetFrameTime();
    uint16_t sequence;   // not set without a connection
    if (m_connection != kNoConnection) {
        pongnet::SendMessage(m_connection, *message, kSendReliable, &sequence);
    }
    m_matchDataSync.m_state = netMatchDataSync::kRequested;
    m_matchDataSync.m_requestTime = pongnet::GetMainClock()->GetTime();
    m_matchDataSync.m_acknowledgeTime = FLT_MAX;
    const netCallback onAcknowledged{this, reinterpret_cast<void*>(&OnMatchDataRequestAcknowledged),
                                     nullptr, netCallback::kPlain};
    m_acks.Add(onAcknowledged, sequence);
}

/** SpectatorNetworkClient::OnMatchDataRequestAcknowledged @ 0x823CCEF8 | size: 0x8C */
void SpectatorNetworkClient::OnMatchDataRequestAcknowledged(SpectatorNetworkClient* client) {
    netMatchDataSync& sync = client->m_matchDataSync;
    if (sync.m_requestTime != FLT_MAX && sync.m_state == netMatchDataSync::kRequested) {
        sync.m_acknowledgeTime = pongnet::GetMainClock()->GetTime();
    } else {
        sync.Reset(netMatchDataSync::kNone);
    }
}

// ── Match ───────────────────────────────────────────────────────────────────

namespace {

/** Moves a player and his creature to a place. */
void PlacePlayer(pongPlayer* player, const netPlayerPlace& place) {
    constexpr int kCreature = 0x1C4, kRemotePlayer = 0x1F4;
    constexpr uint8_t kPlacedFlags = 1 << 1 | 1 << 4;
    constexpr float kFrameTime = 1.0f / 60.0f;   // @ 0x825CAEC0, writable in the original
    constexpr float kFrames = 10.0f;             // @ 0x825C8A50, writable in the original

    pongMover& mover = *static_cast<pongCreature*>(pongnet::Pointer(player, kCreature))->m_mover;
    mover.m_posX = place.m_x;
    mover.m_posZ = place.m_z;
    mover.m_unk18[0] = kFrameTime * kFrames;
    mover.m_unk18[2] = 0.0f;
    mover.m_unk18[3] = 0.0f;
    mover.m_flags |= kPlacedFlags;

    alignas(16) const vec3 position{place.m_x, pongnet::PlayerPosition(player)[1], place.m_z, 0.0f};
    static_cast<pongRemotePlayer*>(pongnet::Pointer(player, kRemotePlayer))->StopAt(position, true);
}

} // namespace

/** SpectatorNetworkClient::PlacePlayers @ 0x823CC818 | size: 0x308 */
void SpectatorNetworkClient::PlacePlayers() {
    constexpr int kServingPlayer = 0x128;   // in the match, index in the player manager
    constexpr int kServing = 3;             // play mode

    pongPlayer* home = pongnet::FindPlayer(0);
    pongPlayer* away = pongnet::FindPlayer(1);
    const auto* places = static_cast<const netPlayerPlace*>(pongnet::FromGuest(m_places));
    PlacePlayer(home, places[0]);
    PlacePlayer(away, places[1]);

    const bool isHomeServing =
        pongnet::PlayerIndex(home) == Field<int32_t>(pongnet::GetMatch(), kServingPlayer);
    if (places[isHomeServing ? 0 : 1].m_playMode == kServing) {
        pongPlayer_SetPlayMode(isHomeServing ? home : away, kServing);
    }
}

/*
 * Copies of FindPending for m_queue in the original:
 *   0x823CE7E0  SignalReadyToServeMessage   0x823CE858  SkipReplayMessage
 *   0x823CE8D0  EnteringReplayMessage       0x823CE948  ExitPostGameMessage
 *   0x823CE9C0  PostPointExitMessage
 */

/** SpectatorNetworkClient::RemovePendingSkipReplay @ 0x823CCB20 | size: 0x68 */
void SpectatorNetworkClient::RemovePendingSkipReplay() {
    pongnet::RemovePending<SkipReplayMessage>(&m_queue);
}

/** SpectatorNetworkClient::RemovePendingPostPointExit @ 0x823CCB88 | size: 0x68 */
void SpectatorNetworkClient::RemovePendingPostPointExit() {
    pongnet::RemovePending<PostPointExitMessage>(&m_queue);
}

/** SpectatorNetworkClient::RemovePendingEnteringReplay @ 0x823CCBF0 | size: 0x68 */
void SpectatorNetworkClient::RemovePendingEnteringReplay() {
    pongnet::RemovePending<EnteringReplayMessage>(&m_queue);
}

/** SpectatorNetworkClient::UsePendingExitPostGame @ 0x823CCC58 | size: 0x7C */
void SpectatorNetworkClient::UsePendingExitPostGame() {
    pongnet::RemovePending<ExitPostGameMessage>(&m_queue, true);
}

// ── Events ──────────────────────────────────────────────────────────────────

void SpectatorNetworkClient::SendDataRequest(int32_t dataId) {
    const PooledMessage<DataRequestMessage> message;
    message->m_unk08 = static_cast<int16_t>(dataId);
    message->m_time = pongnet::GetFrameTime();
    if (m_connection != kNoConnection) {
        pongnet::SendMessage(m_connection, *message, kSendReliable | kSendNow);
    }
}

void SpectatorNetworkClient::Leave() {
    if (m_connection == kNoConnection) {
        return;
    }
    // The original does not set the time of the message.
    const PooledMessage<RemoveSpectatorMessage> message;
    pongnet::SendMessage(m_connection, *message, kSendReliable);
    pongnet::GetMainClock()->m_peer.Reset();
    m_unk3E4 = false;
    m_connection = kNoConnection;
}

/** SpectatorNetworkClient::OnEvent @ 0x823CA630 | size: 0x414 */
bool SpectatorNetworkClient::OnEvent(const pongGameEvent& event) {
    if (OnEventBase(event)) {
        return true;
    }
    switch (event.m_id) {
    case kRequestData:
        SendDataRequest(event.GetArgument());
        break;
    case kDataIsReady:
        pongnet::SendRequestedData(m_dataRequests);
        break;
    case kLeave:
        Leave();
        break;
    case kUnk861:
        ResetPeerConnection(true, false);
        break;
    case kDropSpectators:
        ResetPeerConnection(false, true);
        break;
    case kLockTimeIf: {
        const int32_t isLocked = event.GetArgument();
        ResetMatchTime();
        if (isLocked != 0) {
            LockMatchTime();
        } else {
            UnlockMatchTime();
        }
        break;
    }
    case kUnlockTime:
        UnlockMatchTime();
        break;
    case kLockTime:
        LockMatchTime();
        break;
    default:
        break;
    }
    return true;
}
