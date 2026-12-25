/**
 * pong_network_classes.cpp — NetworkClient and LogicNetworkClient
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The match time is corrected like this: the client sends the time of its own
 * main clock, the host answers with that time and the match time. From the two
 * the client knows how long the round trip took. An answer that took longer
 * than usual is ignored, otherwise half of the ping is added to the match time.
 */
#include "game/match/gm_logic.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net_client.hpp"

#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_messages_match.hpp"
#include "game/network/pong_net_messages_timing.hpp"
#include "game/match/pong_context.hpp"
#include "rage/time_manager.hpp"

using rage::netBitBuffer;


namespace {

constexpr int kTimeMessageFlags = kSendImmediately;
constexpr int kStateSyncFlags = kSendReliable | kSendImmediately;

/** Seconds in one direction from two round trip times in milliseconds. */
float OneWaySeconds(uint32_t ownPing, uint32_t otherPing) {
    return static_cast<float>(ownPing + otherPing) * 0.0005f;
}

/** Own frame rate divided by that of the game, limited to 0..1. */
float GetFrameRatio() {
    const float ratio = GetMainClock()->m_pUnsleptFrameTime->m_frameRate / g_timeManager.m_frameRate;
    if (!(ratio >= 0.0f)) {
        return 0.0f;
    }
    return ratio >= 1.0f ? 1.0f : ratio;
}

/** Time of the main clock, to be sent back by the receiver. */
netClockTime GetRequestTime() {
    const float now = GetMainClock()->GetTime();
    const auto seconds = static_cast<int32_t>(now);
    return {seconds, now - static_cast<float>(seconds)};
}

} // namespace

// ─────────────────────────────────────────────────────────────────────────────
// NetworkClient
// ─────────────────────────────────────────────────────────────────────────────

/** NetworkClient::DispatchMessage @ 0x823A9B10 | size: 0x10 */
uint32_t NetworkClient::DispatchMessage(void* client, const rage::rlPeerDescriptor* from, int connection,
                                        netBitBuffer* buffer) {
    return static_cast<NetworkClient*>(client)->OnMessage(from, connection, *buffer);
}

/** NetworkClient::~NetworkClient @ 0x8239A6A0 | size: 0x74 */
NetworkClient::~NetworkClient() {
    NetworkClient::Reset();
}

/**
 * NetworkClient::GetPing @ 0x8239A868 | size: 0x50
 *
 * Average travel time to the other console in milliseconds; 0xFFFF if it is
 * not measured.
 */
uint16_t NetworkClient::GetPing(int connection) const {
    return static_cast<uint16_t>(GetConnections()->GetPing(connection));
}

// ─────────────────────────────────────────────────────────────────────────────
// LogicNetworkClient — life
// ─────────────────────────────────────────────────────────────────────────────

/** LogicNetworkClient::LogicNetworkClient @ 0x8239A8D8 | size: 0x110 */
LogicNetworkClient::LogicNetworkClient() = default;

/** LogicNetworkClient::~LogicNetworkClient @ 0x8239AA38 | size: 0x74 */
LogicNetworkClient::~LogicNetworkClient() {
    if (m_pGameLogic != nullptr) {
        m_pGameLogic->Release();
        m_pGameLogic = nullptr;
    }
}

/** LogicNetworkClient::SetStateBase @ 0x8239AAB0 | size: 0x64. A state that is set stays until Reset. */
bool LogicNetworkClient::SetStateBase(int state) {
    if (!NetworkClient::SetState(state)) {
        return false;
    }
    if (state == kHost) {
        m_hasMatchTime = true;
    }
    m_onActive.Invoke(this);
    return true;
}

/** LogicNetworkClient::ResetBase @ 0x8239AB18 | size: 0xBC */
void LogicNetworkClient::ResetBase() {
    m_ballOwner.Reset();
    if (m_pGameLogic != nullptr) {
        m_pGameLogic->Release();
        m_pGameLogic = nullptr;
    }
    NetworkClient::Reset();
    m_onReset.Invoke(this);
    m_acks.ReleaseAll();
}

// ─────────────────────────────────────────────────────────────────────────────
// LogicNetworkClient — events and messages
// ─────────────────────────────────────────────────────────────────────────────

/** LogicNetworkClient::OnEventBase @ 0x8239A718 | size: 0x14C */
bool LogicNetworkClient::OnEventBase(const pongGameEvent& event) {
    // Posted by NetStateSync, with the same three arguments.
    if (event.m_id != msgNet::kRequestSyncState && event.m_id != msgNet::kSyncState) {
        return false;
    }

    int32_t connection = kNoConnection;
    int32_t syncState = 0;
    float waitTime = 0.0f;
    Message_ReadArguments(reinterpret_cast<const pongMessage*>(&event), "iif", &connection,
                          &syncState, &waitTime);
    if (event.m_id == msgNet::kRequestSyncState) {
        if (connection == kNoConnection) {
            return true;
        }
        StateSyncRequestMessage* message = StateSyncRequestMessage::Allocate();
        message->m_pingMs = GetPing(connection);
        message->m_waitTime = waitTime;
        message->m_syncState = static_cast<int16_t>(syncState);
        SendMessage(connection, *message, kStateSyncFlags);
        message->ReturnToPool();
    } else {
        StateSyncMessage* message = StateSyncMessage::Allocate();
        message->m_waitTime = waitTime;
        message->m_syncState = static_cast<int16_t>(syncState);
        if (connection != kNoConnection) {
            SendMessage(connection, *message, kStateSyncFlags);
        }
        message->ReturnToPool();
    }
    return true;
}

/** LogicNetworkClient::OnMessageBase @ 0x8239ABD8 | size: 0x168 */
int LogicNetworkClient::OnMessageBase(const rage::rlPeerDescriptor* /*from*/, int connection, netBitBuffer& buffer) {
    const int32_t type = buffer.GetMessageType();
    if (type == MatchTimeSyncRequestMessage::s_type.m_id) {
        OnMatchTimeSyncRequest(buffer, connection);
    } else if (type == MatchTimeSyncRequestMessageEx::s_type.m_id) {
        OnMatchTimeSyncRequestEx(buffer, connection);
    } else if (type == MatchTimeSyncMessage::s_type.m_id) {
        OnMatchTimeSync(buffer, connection);
    } else if (type == ForceMatchTimeSyncMessage::s_type.m_id) {
        OnForceMatchTimeSync(buffer, connection);
    } else if (type == g_netNotifyAckMessageType.m_id) {
        uint32_t sequence = 0;
        uint32_t isAcknowledged = 0;   // the sender always writes 1
        buffer.ReadU32(&sequence, 32);
        buffer.ReadU32(&isAcknowledged, 1);
        m_acks.ProcessSequence(static_cast<uint16_t>(sequence));
    } else {
        return kNotHandled;
    }
    return kHandled;
}

// ─────────────────────────────────────────────────────────────────────────────
// LogicNetworkClient — match time
// ─────────────────────────────────────────────────────────────────────────────

/** LogicNetworkClient::RequestMatchTimeSync @ 0x8239ADC0 | size: 0x1C0 */
void LogicNetworkClient::RequestMatchTimeSync(int connection) {
    if (m_state == kClient) {
        MatchTimeSyncRequestMessageEx* message = MatchTimeSyncRequestMessageEx::Allocate();
        message->m_pingMs = GetPing(connection);
        message->m_frameRate = GetFrameRatio();
        message->m_requestTime = GetRequestTime();
        if (connection != kNoConnection) {
            SendMessage(connection, *message, kTimeMessageFlags);
        }
        GetClock()->m_timeSinceSync = 0.0f;
        message->ReturnToPool();
    } else if (m_state == kSpectator) {
        MatchTimeSyncRequestMessage* message = MatchTimeSyncRequestMessage::Allocate();
        message->m_requestTime = GetRequestTime();
        if (connection != kNoConnection) {
            SendMessage(connection, *message, kTimeMessageFlags);
        }
        GetClock()->m_timeSinceSync = 0.0f;
        message->ReturnToPool();
    }
}

/** Answers a request with the match time. Shared by the two functions below. */
static void SendMatchTime(NetworkClient& client, int connection, const netClockTime& requestTime) {
    MatchTimeSyncMessage* answer = MatchTimeSyncMessage::Allocate();
    const uint16_t ping = client.GetPing(connection);
    const netClockTime senderTime = GetClock()->GetClockTime();
    answer->m_requestTime = requestTime;
    answer->m_frameRate = GetFrameRatio();
    answer->m_senderTime = senderTime;
    answer->m_pingMs = ping;
    client.SendMessage(connection, *answer, kTimeMessageFlags);
    answer->ReturnToPool();
}

/** Stores what a message says about the machine of the other player. Inlined in the original. */
static void SetPeerTiming(NetworkClient& client, int connection, float frameRate, uint16_t otherPing) {
    const float latency = OneWaySeconds(client.GetPing(connection), otherPing);
    NetPeerTiming& peer = GetMainClock()->m_peer;
    peer.m_otherFrameRate = frameRate;
    peer.m_latency = latency;
}

/** LogicNetworkClient::OnMatchTimeSyncRequest @ 0x8239B0D0 | size: 0x120 */
void LogicNetworkClient::OnMatchTimeSyncRequest(netBitBuffer& buffer, int connection) {
    if (connection == kNoConnection) {
        return;
    }
    MatchTimeSyncRequestMessage* request = MatchTimeSyncRequestMessage::Allocate();
    request->Read(buffer);
    SendMatchTime(*this, connection, request->m_requestTime);
    request->ReturnToPool();
}

/** LogicNetworkClient::OnMatchTimeSyncRequestEx @ 0x8239B1F0 | size: 0x168 */
void LogicNetworkClient::OnMatchTimeSyncRequestEx(netBitBuffer& buffer, int connection) {
    if (connection == kNoConnection) {
        return;
    }
    MatchTimeSyncRequestMessageEx* request = MatchTimeSyncRequestMessageEx::Allocate();
    request->Read(buffer);
    SetPeerTiming(*this, connection, request->m_frameRate, request->m_pingMs);
    SendMatchTime(*this, connection, request->m_requestTime);
    request->ReturnToPool();
}

/** LogicNetworkClient::OnMatchTimeSync @ 0x8239B4F8 | size: 0x1F4 */
void LogicNetworkClient::OnMatchTimeSync(netBitBuffer& buffer, int connection) {
    if (m_state != kClient || connection == kNoConnection) {
        return;
    }
    MatchTimeSyncMessage* message = MatchTimeSyncMessage::Allocate();
    message->Read(buffer);
    message->Print();

    NetTimer* mainClock = GetMainClock();
    const netClockTime now = mainClock->GetClockTime();
    SetPeerTiming(*this, connection, message->m_frameRate, message->m_pingMs);

    netClockTime difference{now.m_seconds - message->m_requestTime.m_seconds, 0.0f};
    difference.Add(now.m_fraction - message->m_requestTime.m_fraction);
    const float roundTripTime = difference.ToSeconds();
    m_roundTripTimes.AddSample(roundTripTime);

    // Sum of both pings, that is about two round trips.
    const float pingSeconds =
        static_cast<float>(static_cast<uint32_t>(GetPing(connection)) + message->m_pingMs) * 0.001f;
    const bool isTooLate =
        m_hasMatchTime &&
        roundTripTime > (m_roundTripTimes.GetWeightedAverage() + pingSeconds) * 0.5f +
                            mainClock->m_pFrameTime->m_frameTime;
    if (!isTooLate) {
        SetDelayedMatchTime(!m_hasMatchTime, message->m_senderTime, pingSeconds * 0.5f);
        m_hasMatchTime = true;
    }
    message->ReturnToPool();
}

/** LogicNetworkClient::OnForceMatchTimeSync @ 0x8239B420 | size: 0xD8 */
void LogicNetworkClient::OnForceMatchTimeSync(netBitBuffer& buffer, int connection) {
    if (m_state != kClient || connection == kNoConnection) {
        return;
    }
    ForceMatchTimeSyncMessage* message = ForceMatchTimeSyncMessage::Allocate();
    message->Read(buffer);
    message->Print();
    SetDelayedMatchTime(true, message->m_senderTime,
                        OneWaySeconds(GetPing(connection), message->m_pingMs));
    m_hasMatchTime = true;
    message->ReturnToPool();
}

/** LogicNetworkClient::SendForceMatchTimeSync @ 0x8239AD40 | size: 0x7C */
void LogicNetworkClient::SendForceMatchTimeSync(int connection) {
    if (connection == kNoConnection) {
        return;
    }
    ForceMatchTimeSyncMessage* message = ForceMatchTimeSyncMessage::Allocate();
    const uint16_t ping = GetPing(connection);
    const NetMatchTimer* clock = GetClock();
    message->m_senderTime = {clock->m_seconds, clock->m_fraction};
    message->m_pingMs = ping;
    SendMessage(connection, *message, kTimeMessageFlags);
    message->ReturnToPool();
}

/** LogicNetworkClient::SetDelayedMatchTime @ 0x8239B030 | size: 0x50 */
void LogicNetworkClient::SetDelayedMatchTime(bool force, const netClockTime& time, float delay) {
    netClockTime timeNow = time;
    timeNow.Add(delay);
    SetMatchTime(force, timeNow);
}

/** LogicNetworkClient::SetMatchTime @ 0x8239B000 | size: 0x30 */
void LogicNetworkClient::SetMatchTime(bool force, const netClockTime& time) {
    if (m_state == kClient || m_state == kSpectator) {
        PongNet::Get()->SyncMatchTimer(kMatchClock, force, time);
    }
}

/** LogicNetworkClient::ResetMatchTime @ 0x8239B080 | size: 0x4C */
void LogicNetworkClient::ResetMatchTime() {
    GetClock()->Reset();
    m_roundTripTimes.Reset();
}

/** LogicNetworkClient::LockMatchTime @ 0x8239AF80 | size: 0x18 */
void LogicNetworkClient::LockMatchTime() {
    GetClock()->m_isLocked = true;
}

/** LogicNetworkClient::UnlockMatchTime @ 0x8239AF98 | size: 0x18 */
void LogicNetworkClient::UnlockMatchTime() {
    GetClock()->m_isLocked = false;
}

/** LogicNetworkClient::GetFrameMatchTime @ 0x8239AFB0 | size: 0x30 */
float LogicNetworkClient::GetFrameMatchTime() const {
    return GetFrameTime();
}

/** LogicNetworkClient::GetMatchTime @ 0x8239AFE0 | size: 0x1C */
float LogicNetworkClient::GetMatchTime() const {
    return GetClock()->GetTime();
}
