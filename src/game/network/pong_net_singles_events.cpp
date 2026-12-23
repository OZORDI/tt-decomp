/**
 * pong_net_singles_events.cpp — SinglesNetworkClient: game events become messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_ball_hits.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_messages_match.hpp"
#include "game/network/pong_net_messages_rally.hpp"
#include "game/network/pong_net_singles_client.hpp"

extern "C" {
void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail
extern float   lbl_825C9A18;                  // @ 0x825C9A18, 1.0 in the image, meaning unknown
extern float   lbl_825C9A1C;                  // @ 0x825C9A1C, -1.0 in the image, meaning unknown
extern float   lbl_825C9A20;                  // @ 0x825C9A20, -1.0; time of the last replay request
extern uint8_t lbl_826063A2;                  // @ 0x826063A2, meaning unknown
}

int  GetPlayerID(void* message, uint32_t reportError);    // @ 0x8225E408
void SinglesNetworkClient_5010_wrh(void* player, netDataBlock* state);   // @ 0x82195010, writes the state of a player
bool gdBallPredictData_2A50_g(netPlayerHitRecord* record, float mergeTime,
                              const netBallHitData* hit, bool startCorrection);   // @ 0x82282A50

using pongnet::Field;
using pongnet::kSendNow;
using pongnet::kSendReliable;
using pongnet::NetBallOwner;
using pongnet::NetworkIndex;
using pongnet::PongNet;
using pongnet::PooledMessage;

namespace {

/** Game events. The names say what the client does with them. */
enum GameEvent : uint16_t {
    kUnk0001 = 0x0001,
    kUnk0002 = 0x0002,
    kBallHitByPlayer0 = 0x0003,
    kBallHitByPlayer1 = 0x0004,
    kBallHit = 0x0021,
    kEndRally = 0x0025,
    kReadyToServe0 = 0x081E,
    kReadyToServe1 = 0x081F,
    kServeLet = 0x0823,
    kServeFault = 0x0824,
    kRallyReset = 0x0844,
    kPostPointExit = 0x0848,
    kSkipReplay = 0x084D,
    kEnteringReplay = 0x0850,
    kUseReadyToServe = 0x0851,
    kResetClient = 0x0852,
    kTwoMinuteWarning = 0x0867,
    kServeHitDone = 0x1015,
    kServeReady = 0x101B,
    kExitPostGame = 0x2008,
    kMatchStats = 0x2022,
    kRequestData = 0x3808,
    kServeAbort = 0x380A,
    kServeStarted = 0x380B,
    kRemoteServeReady = 0x380C,
    kJunkSwing = 0x380E,
    kSwingStarted = 0x380F,
    kHitUpdated = 0x3810,
    kUnk3811 = 0x3811,
    kUnk3812 = 0x3812,
    kPlayerState = 0x3813,
    kGetServeInfo = 0x3815,      // an id of requested data, see NetDataRequestQueue
    kGetReplayInfo = 0x3816,     // the same
    kGetLogicState = 0x3817,     // the same
    kUnk3819 = 0x3819,
    kUnk381A = 0x381A,
    kUseReceivedHit = 0x381B,
    kPointDeclared = 0x381E,
    kPeerLost = 0x3820,
    kSignalReadyToServe = 0x3823,
    kResetMatchTime = 0x3824,
    kLockMatchTime = 0x3825,
    kUnlockMatchTime = 0x3826,
    kDataIsReady = 0x382A,
    kRelayEvent = 0x383D,
    kRequestReplay = 0x3840,
    kReplayEmote = 0x3845,
    kPlayerMoved = 0x384A,
    kPlayerStopped = 0x384B,
};

/** Player that the event is about. */
int PlayerOf(const pongGameEvent& event) {
    return GetPlayerID(const_cast<pongGameEvent*>(&event), 1);
}

/** Argument of an event. The original reads the arguments with the format "i". */
int32_t Argument(const pongGameEvent& event, int index = 0) {
    return static_cast<int32_t>(event.m_arguments[index]);
}

/** Text with the kinds of the arguments of an event, for example "ii". */
struct gameEventGroup {
    uint32_t m_unk00[3];
    const char* (*m_getFormat)(gameEventGroup* group, int eventId);   // +0x0C
};
constexpr int kEventGroupCount = 12;
gameEventGroup s_eventGroups[kEventGroupCount];   // @ 0x82619DC0, empty in the image

const char* GetEventFormat(uint16_t eventId) {
    const int group = eventId >> 11;
    return group < kEventGroupCount ? s_eventGroups[group].m_getFormat(&s_eventGroups[group], eventId)
                                    : "???";
}

} // namespace

// ── Sending ─────────────────────────────────────────────────────────────────

template <class Message>
void SinglesNetworkClient::SendToAll(Message& message, int flags) {
    SendToPeer(message, flags);
    SendToSpectators(message, flags);
}

void SinglesNetworkClient::SendWithAcknowledgement(PongNetMessage& message, void* onAcknowledged) {
    uint16_t sequence = 0;
    if (m_connection != kNoConnection) {
        pongnet::SendMessage(m_connection, message, kSendReliable, &sequence);
    }
    m_acks.Add(netCallback{this, onAcknowledged, nullptr, netCallback::kPlain}, sequence);
}

/** Sends the hit of a serve for the last time. Part of OnEvent. */
void SinglesNetworkClient::SendFinalHit(int playerIndex) {
    if (lbl_8261A3D0[playerIndex].m_hit.IsServe()) {
        return;
    }
    m_sentHit.Set(NetworkIndex(playerIndex));
    nop_8240E6D0("Sending Finalized Ball Hit Data This Frame %d %d %d %s", m_sentHit.m_hit.GameCount(),
                 m_sentHit.m_hit.RallyCount(), m_sentHit.m_hit.UpdateCount(), pongnet::FormatCurrentTime());
    SendWithAcknowledgement(m_sentHit, reinterpret_cast<void*>(&OnHitAcknowledged));
}

/** Sends the hit as it is now. Only the first one of a hit has to arrive. Part of OnEvent. */
void SinglesNetworkClient::SendHitUpdate(int playerIndex) {
    m_ballOwner.OnEvent(NetBallOwner::kHitUpdated);
    if (!pongnet::GetBallHitManager()->m_isSampleDue) {
        return;
    }
    m_sentHit.Set(NetworkIndex(playerIndex));
    const bool isFirst = m_sentHit.m_hit.UpdateCount() == 0;
    nop_8240E6D0(isFirst ? "Sending Initial Ball Hit Data This Frame %d %d %d %s"
                         : "Sending Ball Hit Data This Frame %d %d %d %s",
                 m_sentHit.m_hit.GameCount(), m_sentHit.m_hit.RallyCount(), m_sentHit.m_hit.UpdateCount(),
                 pongnet::FormatCurrentTime());
    SendToPeer(m_sentHit, isFirst ? kSendReliable : 0);
}

/** Part of OnEvent */
void SinglesNetworkClient::SendPlayerState(int playerIndex) {
    constexpr int kImportantParts = 0x7C;   // of the tag; it says which parts the state has

    const PooledMessage<PlayerUpdateMessage> message;
    message->m_time = pongnet::GetFrameTime();
    message->m_playerIndex = NetworkIndex(playerIndex);
    message->m_state.Clear();
    if (pongPlayer* player = pongnet::FindPlayer(message->m_playerIndex)) {
        SinglesNetworkClient_5010_wrh(player, &message->m_state);
    }
    SendToAll(*message, (message->m_state.m_tag & kImportantParts) != 0 ? kSendReliable : 0);
}

/** Part of OnEvent */
void SinglesNetworkClient::SendPlayerStop(int playerIndex) {
    constexpr int kCharacter = 0x1C4, kMover = 0xA4, kPosition = 0x40;
    constexpr int kState = 0x0C, kPostPoint = 5;

    const PooledMessage<PlayerStopMessage> message;
    message->m_playerIndex = NetworkIndex(playerIndex);
    void* character = pongnet::Pointer(pongnet::FindPlayer(message->m_playerIndex), kCharacter);
    message->m_position = Field<PlayerMovementMessage::Vector>(pongnet::Pointer(character, kMover), kPosition);
    void* logic = pongnet::GetNetworkCoordinator();
    message->m_unk21 = pongnet::GetNetworkMode() == 0 && logic != nullptr &&
                       Field<int32_t>(logic, kState) == kPostPoint;
    SendToAll(*message, 0);
}

/** Part of OnEvent */
void SinglesNetworkClient::SendReadyToServe(int slot) {
    constexpr int kRemoteFlag = 0x1D4;

    m_ballOwner.Reset();
    const PooledMessage<SignalReadyToServeMessage> message;
    message->Set(NetworkIndex(slot));
    SendToAll(*message, kSendReliable);
    const bool isRemote = Field<int32_t>(pongnet::GetPlayer(slot), kRemoteFlag) != 0;
    m_ballOwner.OnEvent(isRemote ? NetBallOwner::kOwnServe : NetBallOwner::kServeOfOther);
}

/** Part of OnEvent */
void SinglesNetworkClient::SendRemoteServeReady(int playerIndex) {
    const PooledMessage<RemoteServeReadyMessage> message;
    const uint16_t ping = GetPing(m_connection);
    message->Set(NetworkIndex(playerIndex), pongnet::GetFrameTime());
    message->m_unk0C = ping;
    SendToPeer(*message, kSendReliable);
}

/** Moves the ball to where the last received hit sends it. Part of OnEvent. */
void SinglesNetworkClient::UseReceivedHit(int playerIndex) {
    pongnet::NetBallHitManager* hits = pongnet::GetBallHitManager();
    if (m_ballOwner.m_isOwner || !hits->m_hits.IsLastOf(playerIndex) ||
        !hits->m_swings.IsLastOf(playerIndex)) {
        return;
    }
    const pongnet::PongBallHitDataStack& received = hits->m_receivedHits;
    const netBallHitData* hit =
        received.m_count != 0 ? &received.m_records[received.m_count - 1]->m_hit : nullptr;
    gdBallPredictData_2A50_g(&lbl_8261A3D0[playerIndex], pongnet::GetNetworkTuning()->m_mergeTime, hit,
                             false);
}

/** Sends any game event to the other machines, and handles it here, too. Part of OnEvent. */
void SinglesNetworkClient::RelayGameEvent(const pongGameEvent& event) {
    const PooledMessage<InternalMessageRelay> message;
    const auto eventId = static_cast<uint16_t>(Argument(event));
    message->Set(eventId, GetEventFormat(eventId), 8, &event.m_arguments[1]);
    SendToAll(*message, 0);
    message->Use();
}

/** Part of OnEvent */
void SinglesNetworkClient::ForgetPeer() {
    m_connection = kNoConnection;
    pongnet::GetMainClock()->m_peer.Reset();
    pongnet::GetClock()->Clear();
    ForgetStreams();
}

// ── Events while there is another player ────────────────────────────────────

/** Events of a player. True if it is one of them. Part of OnEvent. */
bool SinglesNetworkClient::OnPlayerEvent(const pongGameEvent& event) {
    switch (event.m_id) {
    case kServeHitDone:
        SendFinalHit(PlayerOf(event));
        return true;

    case kServeReady: {
        const PooledMessage<ServeReadyMessage> message;
        message->Set(NetworkIndex(PlayerOf(event)));
        SendToAll(*message, kSendReliable);
        return true;
    }
    case kServeAbort: {
        const PooledMessage<ServeAbortMessage> message;
        message->Set(NetworkIndex(PlayerOf(event)));
        SendToPeer(*message, kSendReliable | kSendNow);
        SendToSpectators(*message, kSendReliable);
        return true;
    }
    case kHitUpdated:
        SendHitUpdate(PlayerOf(event));
        return true;

    case kPlayerState:
        SendPlayerState(PlayerOf(event));
        return true;

    case kPlayerMoved: {
        const PooledMessage<PlayerMovementMessage> message;
        message->Set(NetworkIndex(PlayerOf(event)));
        SendToAll(*message, 0);
        return true;
    }
    case kPlayerStopped:
        SendPlayerStop(PlayerOf(event));
        return true;

    case kServeStarted: {
        const PooledMessage<ServeStartedMessage> message;
        message->Set(NetworkIndex(PlayerOf(event)));
        SendWithAcknowledgement(*message, reinterpret_cast<void*>(&OnServeAcknowledged));
        SendToSpectators(*message, kSendReliable);
        return true;
    }
    case kSwingStarted: {
        m_ballOwner.OnEvent(NetBallOwner::kSwingStarted);
        nop_8240E6D0("SwingStartedMessage being sent %s", pongnet::FormatCurrentTime());
        const PooledMessage<SwingStartedMessage> message;
        message->Set(NetworkIndex(PlayerOf(event)));
        SendToAll(*message, 0);
        return true;
    }
    case kJunkSwing: {
        const PooledMessage<JunkSwingStartedMessage> message;
        message->m_playerIndex = NetworkIndex(PlayerOf(event));
        message->m_unk09 = 0;
        message->m_time = pongnet::GetFrameTime();
        SendToAll(*message, 0);
        return true;
    }
    case kReadyToServe0:
        SendReadyToServe(0);
        return true;

    case kReadyToServe1:
        SendReadyToServe(1);
        return true;

    case kRemoteServeReady:
        SendRemoteServeReady(PlayerOf(event));
        return true;

    case kUnk3811:
        m_ballOwner.OnEvent(NetBallOwner::kUnk8);
        return true;

    case kUnk3812:
        m_ballOwner.OnEvent(NetBallOwner::kUnk10);
        return true;

    case kUnk3819:
        m_ballOwner.OnEvent(NetBallOwner::kUnk7);
        return true;

    case kUnk381A:
        m_ballOwner.OnEvent(NetBallOwner::kUnk5);
        return true;

    case kUseReceivedHit:
        UseReceivedHit(PlayerOf(event));
        return true;

    default:
        return false;
    }
}

/** Events of the match. True if it is one of them. Part of OnEvent. */
bool SinglesNetworkClient::OnMatchEvent(const pongGameEvent& event) {
    switch (event.m_id) {
    case kRequestData: {
        const PooledMessage<DataRequestMessage> message;
        message->m_time = pongnet::GetFrameTime();
        message->m_unk08 = static_cast<int16_t>(Argument(event));
        SendToPeer(*message, kSendReliable | kSendNow);
        return true;
    }
    case kSkipReplay: {
        // The original does not set the time of the message.
        const PooledMessage<SkipReplayMessage> message;
        SendToAll(*message, kSendReliable);
        return true;
    }
    case kRallyReset:
        PongNet::Get()->RemovePendingTerminateRally();
        ResetHits();
        return true;

    case kBallHitByPlayer0:
    case kBallHitByPlayer1:
        PongNet::Get()->RemovePendingTerminateRally();
        return true;

    case kPointDeclared: {
        PongNet::Get()->RemovePendingTerminateRally();
        const PooledMessage<PointDeclaredMessage> message;
        message->m_unk08 = static_cast<uint16_t>(Argument(event));
        SendToPeer(*message, kSendReliable);
        return true;
    }
    case kSignalReadyToServe: {
        pongnet::RemovePendingReadyToServe(pongnet::GetClock(), false);
        SignalReadyToServeMessage* message = SignalReadyToServeMessage::Allocate();
        message->Set(static_cast<uint8_t>(Argument(event)));
        message->m_time = FLT_MAX;   // waits for kUseReadyToServe
        pongnet::GetClock()->Add(message);
        return true;
    }
    case kUseReadyToServe:
        pongnet::RemovePendingReadyToServe(pongnet::GetClock(), true);
        return true;

    case kRelayEvent:
        RelayGameEvent(event);
        return true;

    case kRequestReplay: {
        lbl_825C9A20 = pongnet::GetFrameTime();
        // The original does not set the time of the message.
        const PooledMessage<UserRequestReplayMessage> message;
        SendToAll(*message, kSendReliable);
        return true;
    }
    case kPeerLost:
        ForgetPeer();
        return true;

    default:
        return false;
    }
}

// ── Events with and without another player ──────────────────────────────────

/** Part of OnEvent */
void SinglesNetworkClient::SendBallHit(const pongGameEvent& event) {
    if (m_connection != kNoConnection && Argument(event) != 0) {
        const PooledMessage<BallHitMessage> message;
        message->Set(NetworkIndex(PlayerOf(event)), pongnet::GetFrameTime());
        SendToPeer(*message, kSendReliable);
    }
    if (m_spectators.m_count != 0) {
        const PooledMessage<SpectatorBallHitMessage> message;
        const float time = pongnet::GetClock()->GetTime();
        message->Set(NetworkIndex(PlayerOf(event)), time);
        SendToSpectators(*message, 0);
    }
}

void SinglesNetworkClient::SendReplayScore(const ReplayEmoteMessage& emote) {
    constexpr int kUnk04 = 0x04, kUnk08 = 0x08, kUnk66 = 0x66, kUnk12C = 0x12C;

    void* match = pongnet::GetMatch();
    const PooledMessage<ScoreMessage> message;
    netScoreEvent& score = message->m_event;
    score.m_unk00 = -1;
    score.m_unk04 = static_cast<uint8_t>(Field<int32_t>(match, kUnk12C));
    score.m_unk05 = static_cast<uint8_t>(Field<int32_t>(match, kUnk04));
    score.m_unk06 = static_cast<uint8_t>(Field<int32_t>(match, kUnk08));
    score.m_unk07 = Field<uint8_t>(match, kUnk66) != 0;
    score.m_unk08 = lbl_826063A2 != 0;
    score.m_unk09 = emote.m_unk0A;
    score.m_unk0A = emote.m_unk09;
    score.m_unk0B = emote.m_unk08;
    score.m_unk0C = lbl_825C9A18;
    message->m_time = pongnet::GetFrameTime();
    SendToSpectators(*message, kSendReliable);
}

/** Part of OnEvent */
void SinglesNetworkClient::SendReplayEmote(const pongGameEvent& event) {
    const PooledMessage<ReplayEmoteMessage> message;
    message->m_unk08 = static_cast<int8_t>(Argument(event, 1));
    message->m_unk09 = Argument(event, 0) != 0;
    message->m_unk0A = Argument(event, 2) != 0;
    if (m_connection != kNoConnection) {
        message->m_time = pongnet::GetFrameTime();
        SendWithAcknowledgement(*message, reinterpret_cast<void*>(&OnEmoteAcknowledged));
    }
    if (m_spectators.m_count != 0) {
        SendReplayScore(*message);
    }
}

/** Ends the rally in three seconds if nothing more is heard of the ball. Part of OnEvent. */
void SinglesNetworkClient::EndRallyLater() {
    constexpr float kDelay = 3.0f;   // @ 0x825C2EA0

    if (IsHitMissing()) {
        PongNet::Get()->RemovePendingTerminateRally();
        TerminateRallyMessage* message = TerminateRallyMessage::Allocate();
        message->m_time = pongnet::GetFrameTime() + kDelay;
        pongnet::GetClock()->Add(message);
    }
}

/**
 * SinglesNetworkClient::OnEvent @ 0x82392318 | size: 0x1840
 *
 * The result is true if there is another player or if OnDataEvent uses the event.
 */
bool SinglesNetworkClient::OnEvent(const pongGameEvent& event) {
    bool isHandled = m_connection != kNoConnection;
    if (isHandled && !OnEventBase(event) && !OnPlayerEvent(event)) {
        OnMatchEvent(event);
    }

    switch (event.m_id) {
    case kBallHit:
        SendBallHit(event);
        break;
    case kReplayEmote:
        SendReplayEmote(event);
        break;
    case kEndRally:
        EndRallyLater();
        break;
    case kResetClient:
        Reset();
        break;
    case kResetMatchTime:
        ResetMatchTime();
        if (Argument(event) != 0) {
            LockMatchTime();
        } else {
            UnlockMatchTime();
        }
        break;
    case kUnlockMatchTime:
        UnlockMatchTime();
        break;
    case kLockMatchTime:
        LockMatchTime();
        break;
    case kUnk0001:
    case kUnk0002:
        break;
    default:
        if (!OnSpectatorEvent(event)) {
            isHandled = OnDataEvent(event);
        }
        break;
    }
    pongnet::GetBallHitManager()->OnEvent(event);
    return isHandled;
}

/** SinglesNetworkClient::OnSpectatorEvent @ 0x82396828 | size: 0x810 */
bool SinglesNetworkClient::OnSpectatorEvent(const pongGameEvent& event) {
    const bool hasSpectators = m_spectators.m_count != 0;
    switch (event.m_id) {
    case kRallyReset:
        pongnet::GetBallHitManager()->Reset();
        return true;

    case kServeFault:
        if (hasSpectators) {
            const PooledMessage<ServeFaultMessage> message;
            message->Set(static_cast<uint8_t>(Argument(event)));
            SendToSpectators(*message, kSendReliable);
        }
        return true;

    case kServeLet:
        if (hasSpectators) {
            const PooledMessage<ServeLetMessage> message;
            message->Set(static_cast<int8_t>(PlayerOf(event)));
            SendToSpectators(*message, kSendReliable);
        }
        return true;

    case kExitPostGame:
        if (hasSpectators) {
            const PooledMessage<ExitPostGameMessage> message;
            message->m_time = pongnet::GetFrameTime();
            SendToSpectators(*message, kSendReliable);
        }
        return true;

    case kPostPointExit:
        if (hasSpectators) {
            const PooledMessage<PostPointExitMessage> message;
            message->m_unk08 = Argument(event) != 0;
            message->m_time = pongnet::GetFrameTime();
            SendToSpectators(*message, 0);
        }
        return true;

    case kTwoMinuteWarning:
        if (hasSpectators) {
            const PooledMessage<TwoMinuteWarningMessage> message;
            message->m_time = pongnet::GetFrameTime();
            SendToSpectators(*message, 0);
        }
        return true;

    case kEnteringReplay:
        if (hasSpectators) {
            const PooledMessage<EnteringReplayMessage> message;
            message->m_time = pongnet::GetFrameTime();
            SendToSpectators(*message, 0);
        }
        return true;

    case kMatchStats:
        if (hasSpectators) {
            const PooledMessage<MatchStatsMessage> message;
            message->SetFromLocalStats();
            SendToSpectators(*message, kSendReliable);
        }
        return true;

    default:
        return false;
    }
}

// ── Requested data ──────────────────────────────────────────────────────────

/** Fills the block of the request that is being served and sends it. */
template <class Block>
void SinglesNetworkClient::AnswerDataRequest(const Block& block) {
    m_dataRequests.m_block.Clear();
    m_dataRequests.m_block.Append(block);
    pongnet::PostEvent(kDataIsReady, pongnet::kEvent40);
}

/** Part of OnDataEvent */
void SinglesNetworkClient::SendRequestedData() {
    pongnet::netDataRequest* request = m_dataRequests.m_pCurrent;
    if (request == nullptr) {
        return;
    }
    if (request->m_connection != kNoConnection) {
        const PooledMessage<DataSendMessage> message;
        const netDataBlock& block = m_dataRequests.m_block;
        message->m_data.m_byteCount = 0;
        message->m_data.AppendBytes(block.m_data, block.m_byteCount);
        pongnet::SendMessage(request->m_connection, *message, kSendReliable | kSendNow);
    }
    m_dataRequests.Free(request);
    m_dataRequests.m_pCurrent = nullptr;
    m_dataRequests.m_block.Clear();
}

/** SinglesNetworkClient::OnDataEvent @ 0x82393B58 | size: 0x2F0 */
bool SinglesNetworkClient::OnDataEvent(const pongGameEvent& event) {
    constexpr int kUnk12C = 0x12C;   // in the match, 0 or 1

    switch (event.m_id) {
    case kGetServeInfo: {
        struct ServeInfo {
            int32_t m_unk00;
            int32_t m_isOwner;
            float   m_ownerSince;
            float   m_unk0C;
            uint8_t m_unk10;
        } info{};
        const int32_t value = Field<int32_t>(pongnet::GetMatch(), kUnk12C);
        info.m_unk00 = lbl_826063A2 != 0 ? value : static_cast<int32_t>(value == 0);
        info.m_isOwner = m_ballOwner.m_isOwner;
        info.m_ownerSince = m_ballOwner.m_ownerSince;
        info.m_unk0C = lbl_825C9A1C;
        info.m_unk10 = lbl_826063A2;
        AnswerDataRequest(info);
        return true;
    }
    case kGetLogicState:
        AnswerDataRequest(m_pGameLogic->m_currentState);
        return true;

    case kGetReplayInfo: {
        struct ReplayInfo {
            float   m_requestTime;
            bool    m_hasRequest;
            uint8_t m_logicState;
        } info{};
        info.m_requestTime = lbl_825C9A20;
        info.m_hasRequest = lbl_825C9A20 != FLT_MAX;
        info.m_logicState = static_cast<uint8_t>(m_pGameLogic->m_currentState);
        AnswerDataRequest(info);
        return true;
    }
    case kDataIsReady:
        SendRequestedData();
        return true;

    default:
        return false;
    }
}
