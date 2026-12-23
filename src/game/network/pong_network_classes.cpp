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
#include "game/network/pong_net_client.hpp"

#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_messages_match.hpp"
#include "game/network/pong_net_messages_timing.hpp"
#include "game/match/pong_context.hpp"
#include "rage/time_manager.hpp"

using pongnet::Field;
using pongnet::GetConnections;
using pongnet::SendMessage;
using rage::netBitBuffer;

void snNotifyHandler_Unregister(void* notifyList, void* handler);   // @ 0x823B3D80

namespace {

constexpr int kTimeMessageFlags = pongnet::kSendNow;
constexpr int kStateSyncFlags = pongnet::kSendReliable | pongnet::kSendNow;

/** Seconds in one direction from two round trip times in milliseconds. */
float OneWaySeconds(uint32_t ownPing, uint32_t otherPing) {
    return static_cast<float>(ownPing + otherPing) * 0.0005f;
}

/** Own frame rate divided by that of the game, limited to 0..1. */
float GetFrameRatio() {
    const float ratio = pongnet::GetMainClock()->m_pUnkFrameTime->m_frameRate / g_timeManager.m_frameRate;
    if (!(ratio >= 0.0f)) {
        return 0.0f;
    }
    return ratio >= 1.0f ? 1.0f : ratio;
}

/** Time of the main clock, to be sent back by the receiver. */
netClockTime GetRequestTime() {
    const float now = pongnet::GetMainClock()->GetTime();
    const auto seconds = static_cast<int32_t>(now);
    return {seconds, now - static_cast<float>(seconds)};
}

} // namespace

// ─────────────────────────────────────────────────────────────────────────────
// snMessageHandler, NetworkClient
// ─────────────────────────────────────────────────────────────────────────────

static constexpr int kEventHandlers = 0x6C;   // in a session

/** snMessageHandler::~snMessageHandler @ 0x822EDA60 | size: 0x78 */
snMessageHandler::~snMessageHandler() {
    constexpr int kHandlerList = 0x2A0;
    if (m_pManager != nullptr) {
        snNotifyHandler_Unregister(&Field<uint8_t>(m_pManager, kHandlerList), this);
        m_pManager = nullptr;
    }
}

/** snSessionEventHandler::~snSessionEventHandler @ 0x822F9888 | size: 0x74 */
snSessionEventHandler::~snSessionEventHandler() {
    if (m_pList != nullptr) {
        snNotifyHandler_Unregister(m_pList, this);
        m_pList = nullptr;
    }
}

/** snSessionEventHandler::Register @ 0x822EDAD8 | size: 0x80. After the other handlers. */
void snSessionEventHandler::Register(void* session, snSessionEventHandler* handler) {
    constexpr int kFirst = 0x04, kLast = 0x08, kCount = 0x0C;
    void* list = &Field<uint8_t>(session, kEventHandlers);
    auto& first = Field<uint32_t>(list, kFirst);
    auto& last = Field<uint32_t>(list, kLast);

    if (first != 0) {
        auto* previous = static_cast<snSessionEventHandler*>(pongnet::FromGuest(last));
        handler->m_pNext = previous->m_pNext;
        if (handler->m_pNext != nullptr) {
            handler->m_pNext->m_pPrevious = handler;
        } else {
            last = pongnet::ToGuest(handler);
        }
        previous->m_pNext = handler;
        handler->m_pPrevious = previous;
    } else {
        first = pongnet::ToGuest(handler);
        last = pongnet::ToGuest(handler);
        handler->m_pPrevious = nullptr;
        handler->m_pNext = nullptr;
    }
    ++Field<int32_t>(list, kCount);
    handler->m_pList = list;
}

void snSessionEventHandler::Unregister(void* session) {
    snNotifyHandler_Unregister(&Field<uint8_t>(session, kEventHandlers), this);
    m_pList = nullptr;
}

/** NetworkClient::DispatchMessage @ 0x823A9B10 | size: 0x10 */
int NetworkClient::DispatchMessage(NetworkClient* client, void* unk, int connection, netBitBuffer* buffer) {
    return client->OnMessage(unk, connection, *buffer);
}

/** NetworkClient::~NetworkClient @ 0x8239A6A0 | size: 0x74 */
NetworkClient::~NetworkClient() {
    if (m_isActive) {
        m_state = kNone;
        m_isActive = false;
    }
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
    if (!m_isActive) {
        m_state = state;
        m_isActive = true;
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
    if (m_isActive) {
        m_state = kNone;
        m_isActive = false;
    }
    m_onReset.Invoke(this);
    m_acks.ReleaseAll();
}

/**
 * LogicNetworkClient::GetPing @ 0x8239A868 | size: 0x50, with 0x82413E00
 *
 * Average of the round trip times of a connection. Without an open connection
 * or any measurement the result is 0xFFFF, or 0 if only the number is missing.
 */
uint16_t LogicNetworkClient::GetPing(int connection) {
    constexpr int kConnectionSize = 0xF8;
    constexpr uint16_t kUnknown = 0xFFFF;

    void* connections = GetConnections();
    if (connections == nullptr || connection < 0 ||
        connection >= Field<uint16_t>(connections, 0x1F0)) {
        return kUnknown;
    }
    uint8_t* entries = static_cast<uint8_t*>(pongnet::Pointer(connections, 0x1EC));
    if (entries == nullptr) {
        return kUnknown;
    }
    uint8_t* entry = entries + connection * kConnectionSize;
    const bool isOpen = Field<int32_t>(entry, 0xE8) != 0;
    if (!isOpen || Field<uint32_t>(entry, 0x70) == 0) {
        return kUnknown;
    }
    const auto sampleCount = Field<int32_t>(entry, 0x90);
    if (sampleCount <= 0) {
        return 0;
    }
    return static_cast<uint16_t>(Field<uint32_t>(entry, 0x98) / static_cast<uint32_t>(sampleCount));
}

// ─────────────────────────────────────────────────────────────────────────────
// LogicNetworkClient — events and messages
// ─────────────────────────────────────────────────────────────────────────────

/** LogicNetworkClient::OnEventBase @ 0x8239A718 | size: 0x14C */
bool LogicNetworkClient::OnEventBase(const pongGameEvent& event) {
    // Posted by NetStateSync, with the same three arguments.
    constexpr int kSendSyncRequest = 0x3804;
    constexpr int kSendSyncResponse = 0x3807;
    if (event.m_id != kSendSyncRequest && event.m_id != kSendSyncResponse) {
        return false;
    }

    int32_t connection = kNoConnection;
    int32_t syncState = 0;
    float waitTime = 0.0f;
    Message_ReadArguments(reinterpret_cast<const pongMessage*>(&event), "iif", &connection,
                          &syncState, &waitTime);
    if (connection == kNoConnection) {
        return true;
    }

    if (event.m_id == kSendSyncRequest) {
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
        SendMessage(connection, *message, kStateSyncFlags);
        message->ReturnToPool();
    }
    return true;
}

/** LogicNetworkClient::OnMessageBase @ 0x8239ABD8 | size: 0x168 */
int LogicNetworkClient::OnMessageBase(void* /*unk*/, int connection, netBitBuffer& buffer) {
    const int32_t type = buffer.GetHeaderValue14();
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
        uint32_t unkFlag = 0;
        buffer.ReadU32(&sequence, 32);
        buffer.ReadU32(&unkFlag, 1);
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
        message->m_unk10 = GetFrameRatio();
        message->m_requestTime = GetRequestTime();
        if (connection != kNoConnection) {
            SendMessage(connection, *message, kTimeMessageFlags);
        }
        pongnet::GetClock()->m_unk50 = 0.0f;
        message->ReturnToPool();
    } else if (m_state == kState3) {
        MatchTimeSyncRequestMessage* message = MatchTimeSyncRequestMessage::Allocate();
        message->m_requestTime = GetRequestTime();
        if (connection != kNoConnection) {
            SendMessage(connection, *message, kTimeMessageFlags);
        }
        pongnet::GetClock()->m_unk50 = 0.0f;
        message->ReturnToPool();
    }
}

/** Answers a request with the match time. Shared by the two functions below. */
static void SendMatchTime(int connection, const netClockTime& requestTime, uint16_t ping) {
    MatchTimeSyncMessage* answer = MatchTimeSyncMessage::Allocate();
    answer->m_requestTime = requestTime;
    answer->m_unk18 = GetFrameRatio();
    answer->m_senderTime = pongnet::GetClock()->GetClockTime();
    answer->m_pingMs = ping;
    SendMessage(connection, *answer, kTimeMessageFlags);
    answer->ReturnToPool();
}

/** LogicNetworkClient::OnMatchTimeSyncRequest @ 0x8239B0D0 | size: 0x120 */
void LogicNetworkClient::OnMatchTimeSyncRequest(netBitBuffer& buffer, int connection) {
    if (connection == kNoConnection) {
        return;
    }
    MatchTimeSyncRequestMessage* request = MatchTimeSyncRequestMessage::Allocate();
    request->Read(buffer);
    SendMatchTime(connection, request->m_requestTime, GetPing(connection));
    request->ReturnToPool();
}

/** LogicNetworkClient::OnMatchTimeSyncRequestEx @ 0x8239B1F0 | size: 0x168 */
void LogicNetworkClient::OnMatchTimeSyncRequestEx(netBitBuffer& buffer, int connection) {
    if (connection == kNoConnection) {
        return;
    }
    MatchTimeSyncRequestMessageEx* request = MatchTimeSyncRequestMessageEx::Allocate();
    request->Read(buffer);
    pongnet::NetTimer* mainClock = pongnet::GetMainClock();
    mainClock->m_peer.m_otherFrameRate = request->m_unk10;
    mainClock->m_peer.m_latency = OneWaySeconds(GetPing(connection), request->m_pingMs);
    SendMatchTime(connection, request->m_requestTime, GetPing(connection));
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

    pongnet::NetTimer* mainClock = pongnet::GetMainClock();
    const netClockTime now = mainClock->GetClockTime();
    mainClock->m_peer.m_otherFrameRate = message->m_unk18;
    mainClock->m_peer.m_latency = OneWaySeconds(GetPing(connection), message->m_pingMs);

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
    const pongnet::NetMatchTimer* clock = pongnet::GetClock();
    message->m_senderTime = {clock->m_seconds, clock->m_fraction};
    message->m_pingMs = GetPing(connection);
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
    if (m_state == kClient || m_state == kState3) {
        pongnet::SyncMatchTimer(time, force);
    }
}

/** LogicNetworkClient::ResetMatchTime @ 0x8239B080 | size: 0x4C */
void LogicNetworkClient::ResetMatchTime() {
    pongnet::GetClock()->Reset();
    m_roundTripTimes.Reset();
}

/** LogicNetworkClient::LockMatchTime @ 0x8239AF80 | size: 0x18 */
void LogicNetworkClient::LockMatchTime() {
    pongnet::GetClock()->m_isLocked = true;
}

/** LogicNetworkClient::UnlockMatchTime @ 0x8239AF98 | size: 0x18 */
void LogicNetworkClient::UnlockMatchTime() {
    pongnet::GetClock()->m_isLocked = false;
}

/** LogicNetworkClient::GetFrameMatchTime @ 0x8239AFB0 | size: 0x30 */
float LogicNetworkClient::GetFrameMatchTime() const {
    return pongnet::GetFrameTime();
}

/** LogicNetworkClient::GetMatchTime @ 0x8239AFE0 | size: 0x1C */
float LogicNetworkClient::GetMatchTime() const {
    return pongnet::GetClock()->GetTime();
}
