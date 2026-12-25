/**
 * pong_net_singles_events.cpp — SinglesNetworkClient: game events become messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/creature/pong_creature.hpp"
#include "game/creature/pong_creature_inst.hpp"
#include "game/match/gm_logic.hpp"
#include "game/match/pong_context.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_ball_hits.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_data_transfer.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_messages_match.hpp"
#include "game/network/pong_net_messages_rally.hpp"
#include "game/network/pong_net_singles_client.hpp"
#include "rage/debug_log.h"
#include "game/match/event_targets.hpp"

extern "C" {
extern float   g_postPointDelay;       // @ 0x825C9A18  seconds that the state after a point takes
extern float   g_pointEndTimeLeft;     // @ 0x825C9A1C  of the match, when the point ended; -1 without a limit
extern float   g_replayRequestTime;    // @ 0x825C9A20  match time of the last replay request
extern uint8_t g_isLet;                // @ 0x826063A2  the serve is repeated, nobody gets a point
}

int  GetPlayerID(void* message, uint32_t reportError);    // @ 0x8225E408
void pongPlayer_WriteSyncedValues(const pongPlayer* player, netDataBlock* block);    // @ 0x82195010

using pongnet::kSendNow;
using pongnet::kSendReliable;
using pongnet::NetBallOwner;
using pongnet::NetworkIndex;
using pongnet::PongNet;
using pongnet::PooledMessage;

namespace {

/** Game events. The names say what the client does with them. */
enum GameEvent : uint16_t {
    msgBall_kBounceTableA = 0x0001,
    msgBall_kBounceTableB = 0x0002,
    kBallHitByPlayer0 = 0x0003,
    kBallHitByPlayer1 = 0x0004,
    kBallHit = 0x0021,
    kEndRally = 0x0025,
};

/** Player that the event is about. */
int PlayerOf(const pongGameEvent& event) {
    return GetPlayerID(const_cast<pongGameEvent*>(&event), 1);
}

/** Text with the kinds of the arguments of an event, for example "ii". */
struct gameEventGroup {
    uint32_t m_skippedBeforeGetFormat[3];
    const char* (*m_getFormat)(gameEventGroup* group, int eventId);   // +0x0C
};
constexpr int kEventGroupCount = 12;
gameEventGroup s_eventGroups[kEventGroupCount];   // @ 0x82619DC0, empty in the image

const char* GetEventFormat(uint16_t eventId) {
    const int group = eventId >> 11;
    return group < kEventGroupCount ? s_eventGroups[group].m_getFormat(&s_eventGroups[group], eventId)
                                    : "???";
}

const pongMessage* AsMessage(const pongGameEvent& event) {
    return reinterpret_cast<const pongMessage*>(&event);
}

/** The int argument of an event that has one. */
int32_t ReadArgument(const pongGameEvent& event) {
    int32_t value;
    Message_ReadArguments(AsMessage(event), "i", &value);
    return value;
}

} // namespace

// ── Sending ─────────────────────────────────────────────────────────────────

template <class Message>
void SinglesNetworkClient::SendToAll(Message& message, int flags) {
    SendToPeer(message, flags);
    SendToSpectators(message, flags);
}

template <class Message>
void SinglesNetworkClient::SendWithAcknowledgement(Message& message, void* onAcknowledged) {
    uint16_t sequence = 0;
    if (m_connection != kNoConnection) {
        SendMessage(m_connection, message, kSendReliable, &sequence);
    }
    m_acks.Add(netCallback{this, onAcknowledged, nullptr, netCallback::kPlain}, sequence);
}

/** Sends the hit of a serve for the last time. Part of OnEvent. */
void SinglesNetworkClient::SendFinalHit(int playerIndex) {
    if (g_ballHitData[playerIndex].m_hit.IsServe()) {
        return;
    }
    m_sentHit.Set(NetworkIndex(playerIndex));
    rage_DebugLog("Sending Finalized Ball Hit Data This Frame %d %d %d %s", m_sentHit.m_hit.GameCount(),
                  m_sentHit.m_hit.RallyCount(), m_sentHit.m_hit.UpdateCount(),
                  pongnet::PongNet::Get()->FormatCurrentTime(pongnet::kMatchClock));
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
    rage_DebugLog(isFirst ? "Sending Initial Ball Hit Data This Frame %d %d %d %s"
                          : "Sending Ball Hit Data This Frame %d %d %d %s",
                  m_sentHit.m_hit.GameCount(), m_sentHit.m_hit.RallyCount(), m_sentHit.m_hit.UpdateCount(),
                  pongnet::PongNet::Get()->FormatCurrentTime(pongnet::kMatchClock));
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
        pongPlayer_WriteSyncedValues(player, &message->m_state);
    }
    SendToAll(*message, (message->m_state.m_tag & kImportantParts) != 0 ? kSendReliable : 0);
}

/** Part of OnEvent */
void SinglesNetworkClient::SendPlayerStop(int playerIndex) {
    constexpr int kPostPoint = 5;

    const PooledMessage<PlayerStopMessage> message;
    message->m_playerIndex = NetworkIndex(playerIndex);
    const pongCreature* creature = pongnet::GetCreature(pongnet::FindPlayer(message->m_playerIndex));
    const float* position = creature->m_instance->Position();
    message->m_position = {position[0], position[1], position[2]};
    message->m_placesMarker = pongnet::GetMatchLogicState() == kPostPoint;
    SendToAll(*message, 0);
}

/** Part of OnEvent */
void SinglesNetworkClient::SendReadyToServe(int slot) {
    m_ballOwner.Reset();
    const PooledMessage<SignalReadyToServeMessage> message;
    message->Set(NetworkIndex(slot));
    SendToAll(*message, kSendReliable);
    const bool isRemote = pongnet::PlayerRemoteFlag(pongnet::GetPlayer(slot)) != 0;
    m_ballOwner.OnEvent(isRemote ? NetBallOwner::kOwnServe : NetBallOwner::kServeOfOther);
}

/** Part of OnEvent */
void SinglesNetworkClient::SendRemoteServeReady(int playerIndex) {
    const PooledMessage<RemoteServeReadyMessage> message;
    const uint16_t ping = GetPing(m_connection);
    message->Set(NetworkIndex(playerIndex), pongnet::GetFrameTime());
    message->m_pingMs = ping;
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
    g_ballHitData[playerIndex].MergeHit(pongnet::GetNetworkTuning()->m_mergeTime, *hit, false);
}

/** Sends any game event to the other machines, and handles it here, too. Part of OnEvent. */
void SinglesNetworkClient::RelayGameEvent(const pongGameEvent& event) {
    int32_t relayedId;
    int32_t arguments[2];
    Message_ReadArguments(AsMessage(event), "iii", &relayedId, &arguments[0], &arguments[1]);
    const PooledMessage<InternalMessageRelay> message;
    const auto eventId = static_cast<uint16_t>(relayedId);
    message->Set(eventId, GetEventFormat(eventId), sizeof(arguments), arguments);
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
    case msgPlyr::kBallHitDataDone:
        SendFinalHit(PlayerOf(event));
        return true;

    case msgPlyr::kEnterServeReady: {
        const PooledMessage<ServeReadyMessage> message;
        message->Set(NetworkIndex(PlayerOf(event)));
        SendToAll(*message, kSendReliable);
        return true;
    }
    case msgNet::kServeAbort: {
        const PooledMessage<ServeAbortMessage> message;
        message->Set(NetworkIndex(PlayerOf(event)));
        SendToPeer(*message, kSendReliable | kSendNow);
        SendToSpectators(*message, kSendReliable);
        return true;
    }
    case msgNet::kSwingCharged:
        SendHitUpdate(PlayerOf(event));
        return true;

    case msgNet::kSendPlayerData:
        SendPlayerState(PlayerOf(event));
        return true;

    case msgNet::kLocalPlayerMoved: {
        const PooledMessage<PlayerMovementMessage> message;
        message->Set(NetworkIndex(PlayerOf(event)));
        SendToAll(*message, 0);
        return true;
    }
    case msgNet::kLocalPlayerStopped:
        SendPlayerStop(PlayerOf(event));
        return true;

    case msgNet::kServeStarted: {
        const PooledMessage<ServeStartedMessage> message;
        message->Set(NetworkIndex(PlayerOf(event)));
        SendWithAcknowledgement(*message, reinterpret_cast<void*>(&OnServeAcknowledged));
        SendToSpectators(*message, kSendReliable);
        return true;
    }
    case msgNet::kSwingStarted: {
        m_ballOwner.OnEvent(NetBallOwner::kSwingStarted);
        rage_DebugLog("SwingStartedMessage being sent %s",
                      pongnet::PongNet::Get()->FormatCurrentTime(pongnet::kMatchClock));
        const PooledMessage<SwingStartedMessage> message;
        message->Set(NetworkIndex(PlayerOf(event)));
        SendToAll(*message, 0);
        return true;
    }
    case msgNet::kJunkSwingStarted: {
        const PooledMessage<JunkSwingStartedMessage> message;
        message->m_playerIndex = NetworkIndex(PlayerOf(event));
        message->m_startsAtOnce = 0;
        message->m_time = pongnet::GetFrameTime();
        SendToAll(*message, 0);
        return true;
    }
    case msgGame::kReadyServeA:
        SendReadyToServe(0);
        return true;

    case msgGame::kReadyServeB:
        SendReadyToServe(1);
        return true;

    case msgNet::kServeStartedResponse:
        SendRemoteServeReady(PlayerOf(event));
        return true;

    case msgNet::kSentSwingFinalized:
        m_ballOwner.OnEvent(NetBallOwner::kSwingFinalizedSent);
        return true;

    case msgNet::kReceivedSwingFinalized:
        m_ballOwner.OnEvent(NetBallOwner::kSwingFinalizedReceived);
        return true;

    case msgNet::kRemoteSwingCharging:
        m_ballOwner.OnEvent(NetBallOwner::kRemoteSwingCharging);
        return true;

    case msgNet::kRemoteStartSwing:
        m_ballOwner.OnEvent(NetBallOwner::kRemoteSwingStarted);
        return true;

    case msgNet::kMergeIncoming:
        UseReceivedHit(PlayerOf(event));
        return true;

    default:
        return false;
    }
}

/** Events of the match. True if it is one of them. Part of OnEvent. */
bool SinglesNetworkClient::OnMatchEvent(const pongGameEvent& event) {
    switch (event.m_id) {
    case msgNet::kRequestData: {
        const int32_t dataId = ReadArgument(event);
        const PooledMessage<DataRequestMessage> message;
        message->m_time = pongnet::GetFrameTime();
        message->m_dataId = static_cast<int16_t>(dataId);
        SendToPeer(*message, kSendReliable | kSendNow);
        return true;
    }
    case msgGame::kRequestReplayBypass: {
        // The original does not set the time of the message.
        const PooledMessage<SkipReplayMessage> message;
        SendToAll(*message, kSendReliable);
        return true;
    }
    case msgGame::kEnterPrePreServe:
        PongNet::Get()->RemovePendingTerminateRally();
        ResetHits();
        return true;

    case kBallHitByPlayer0:
    case kBallHitByPlayer1:
        PongNet::Get()->RemovePendingTerminateRally();
        return true;

    case msgNet::kPointDeclared: {
        PongNet::Get()->RemovePendingTerminateRally();
        const int32_t pointMessage = ReadArgument(event);
        const PooledMessage<PointDeclaredMessage> message;
        message->m_pointMessage = static_cast<uint16_t>(pointMessage);
        SendToPeer(*message, kSendReliable);
        return true;
    }
    case msgNet::kPostSignalReadyToServeMessage: {
        const int32_t player = ReadArgument(event);
        pongnet::RemovePendingReadyToServe(pongnet::GetClock(), false);
        SignalReadyToServeMessage* message = SignalReadyToServeMessage::Allocate();
        message->Set(static_cast<uint8_t>(player));
        message->m_time = FLT_MAX;   // waits for msgGame::kExitReplayState
        pongnet::GetClock()->Add(message);
        return true;
    }
    case msgGame::kExitReplayState:
        pongnet::RemovePendingReadyToServe(pongnet::GetClock(), true);
        return true;

    case msgNet::kNetRebroadcast_ii:
        RelayGameEvent(event);
        return true;

    case msgNet::kUserReplayEnabled: {
        g_replayRequestTime = pongnet::GetFrameTime();
        // The original does not set the time of the message.
        const PooledMessage<UserRequestReplayMessage> message;
        SendToAll(*message, kSendReliable);
        return true;
    }
    case msgNet::kOpponentForfeit:
        ForgetPeer();
        return true;

    default:
        return false;
    }
}

// ── Events with and without another player ──────────────────────────────────

/** Part of OnEvent */
void SinglesNetworkClient::SendBallHit(const pongGameEvent& event) {
    const int32_t isOwnHit = ReadArgument(event);
    if (m_connection != kNoConnection && isOwnHit != 0) {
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

void SinglesNetworkClient::SendReplayScore(int8_t emotePlayer, bool isEmoteChosen, bool isReplayChosen) {
    const MatchScore* match = pongnet::GetMatch();
    const PooledMessage<ScoreMessage> message;
    netScoreEvent& score = message->m_event;
    score.m_reservedAtStart = -1;
    score.m_pointWinner = static_cast<uint8_t>(match->m_pointWinner);
    score.m_points[0] = static_cast<uint8_t>(match->m_points[0]);
    score.m_points[1] = static_cast<uint8_t>(match->m_points[1]);
    score.m_isTimeExpired = match->m_isTimeExpired != 0;
    score.m_isLet = g_isLet != 0;
    score.m_isReplayChosen = isReplayChosen;
    score.m_isEmoteChosen = isEmoteChosen;
    score.m_emotePlayer = emotePlayer;
    score.m_postPointDelay = g_postPointDelay;
    message->m_time = pongnet::GetFrameTime();
    SendToSpectators(*message, kSendReliable);
}

/** Part of OnEvent */
void SinglesNetworkClient::SendReplayEmote(const pongGameEvent& event) {
    int32_t isEmoteChosen;
    int32_t player;
    int32_t isReplayChosen;
    Message_ReadArguments(AsMessage(event), "iii", &isEmoteChosen, &player, &isReplayChosen);
    if (m_connection != kNoConnection) {
        const PooledMessage<ReplayEmoteMessage> message;
        message->m_player = static_cast<int8_t>(player);
        message->m_isEmoteChosen = isEmoteChosen != 0;
        message->m_isReplayChosen = isReplayChosen != 0;
        message->m_time = pongnet::GetFrameTime();
        SendWithAcknowledgement(*message, reinterpret_cast<void*>(&OnEmoteAcknowledged));
    }
    if (m_spectators.m_count != 0) {
        SendReplayScore(static_cast<int8_t>(player), isEmoteChosen != 0, isReplayChosen != 0);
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
    case msgNet::kNotifyEmoteReplayBehavior:
        SendReplayEmote(event);
        break;
    case kEndRally:
        EndRallyLater();
        break;
    case msgGame::kEnterPostMatch:
        Reset();
        break;
    case msgNet::kResetMatchTimer: {
        const int32_t mustLock = ReadArgument(event);
        ResetMatchTime();
        if (mustLock != 0) {
            LockMatchTime();
        } else {
            UnlockMatchTime();
        }
        break;
    }
    case msgNet::kUnlockMatchTimer:
        UnlockMatchTime();
        break;
    case msgNet::kLockMatchTimer:
        LockMatchTime();
        break;
    case msgBall_kBounceTableA:
    case msgBall_kBounceTableB:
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
    case msgGame::kEnterPrePreServe:
        pongnet::GetBallHitManager()->Reset();
        return true;

    case msgGame::kServeFault:
        if (hasSpectators) {
            const int32_t player = ReadArgument(event);
            const PooledMessage<ServeFaultMessage> message;
            message->Set(static_cast<uint8_t>(player));
            SendToSpectators(*message, kSendReliable);
        }
        return true;

    case msgGame::kServeLet:
        if (hasSpectators) {
            const PooledMessage<ServeLetMessage> message;
            message->Set(static_cast<int8_t>(PlayerOf(event)));
            SendToSpectators(*message, kSendReliable);
        }
        return true;

    case msgUI::kPostGameUIEnd:
        if (hasSpectators) {
            const PooledMessage<ExitPostGameMessage> message;
            message->m_time = pongnet::GetFrameTime();
            SendToSpectators(*message, kSendReliable);
        }
        return true;

    case msgGame::kExitPostPoint:
        if (hasSpectators) {
            const int32_t isSwipeWanted = ReadArgument(event);
            const PooledMessage<PostPointExitMessage> message;
            message->m_isSwipeWanted = isSwipeWanted != 0;
            message->m_time = pongnet::GetFrameTime();
            SendToSpectators(*message, 0);
        }
        return true;

    case msgGame::kTwoMinuteWarning:
        if (hasSpectators) {
            const PooledMessage<TwoMinuteWarningMessage> message;
            message->m_time = pongnet::GetFrameTime();
            SendToSpectators(*message, 0);
        }
        return true;

    case msgGame::kEnterReplayState:
        if (hasSpectators) {
            const PooledMessage<EnteringReplayMessage> message;
            message->m_time = pongnet::GetFrameTime();
            SendToSpectators(*message, 0);
        }
        return true;

    case msgUI::kStatsMatchUpdated:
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
    pongnet::PostEvent(msgNet::kSendQueryResponse, kEventSendNow);
}

/** SinglesNetworkClient::OnDataEvent @ 0x82393B58 | size: 0x2F0 */
bool SinglesNetworkClient::OnDataEvent(const pongGameEvent& event) {
    switch (event.m_id) {
    case msgNet::kScoreDataQuery: {
        // The players are the other way round on the other machine.
        ScoreData info;
        const int32_t value = pongnet::GetMatch()->m_pointWinner;
        info.m_pointWinner = g_isLet != 0 ? value : static_cast<int32_t>(value == 0);
        info.m_isOwner = m_ballOwner.m_isOwner;
        info.m_ownerSince = m_ballOwner.m_ownerSince;
        info.m_timeLeft = g_pointEndTimeLeft;
        info.m_isLet = g_isLet;
        AnswerDataRequest(info);
        return true;
    }
    case msgNet::kSinglesStateDataQuery:
        AnswerDataRequest(m_pGameLogic->m_currentState);
        return true;

    case msgNet::kReplayStateQuery: {
        ReplayData info;
        info.m_requestTime = g_replayRequestTime;
        info.m_hasRequest = g_replayRequestTime != FLT_MAX;
        info.m_logicState = static_cast<int8_t>(m_pGameLogic->m_currentState);
        AnswerDataRequest(info);
        return true;
    }
    case msgNet::kSendQueryResponse:
        pongnet::SendRequestedData(*this, m_dataRequests);
        return true;

    default:
        return false;
    }
}
