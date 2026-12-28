/**
 * net_channel.cpp — the part of a connection that sends and receives
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/debug_log.h"
#include "rage/network/net_channel.hpp"

#include <algorithm>
#include <iterator>
#include <new>

#include "platform/platform.h"
#include "rage/network/net_hardware.hpp"
#include "rage/network/net_message.hpp"
#include "xam/xapi.h"

namespace rage {

namespace {

/** Whether a time of GetTickCount() has come; works when the counter overflows. */
bool HasCome(uint32_t time, uint32_t now) {
    return static_cast<int32_t>(now - time) >= 0;
}

/** Difference of two message numbers, which overflow as well. */
int GetDistance(uint16_t from, uint16_t to) {
    return static_cast<int16_t>(to - from);
}

} // namespace

// ── netQueuedMessage ────────────────────────────────────────────────────────

netQueuedMessage::netQueuedMessage(const datBitBuffer& message) {
    m_message.InitForMessage();
    m_message.Assign(&message);
}

netQueuedMessage& netQueuedMessage::operator=(const netQueuedMessage& other) {
    m_sendCount = other.m_sendCount;
    m_time = other.m_time;
    m_sequence = other.m_sequence;
    m_address = other.m_address;
    m_links = other.m_links;
    m_message.Assign(&other.m_message);
    return *this;
}

// ── netMessagePool ──────────────────────────────────────────────────────────

void netMessagePool::Create(int count) {
    if (m_pPool == nullptr) {
        m_pPool = new atPoolBase(sizeof(netQueuedMessage), static_cast<uint16_t>(count));
    }
}

void netMessagePool::Destroy() {
    delete m_pPool;
    m_pPool = nullptr;
}

netQueuedMessage* netMessagePool::Allocate(const datBitBuffer& message) {
    if (m_pPool->IsEmpty()) {
        return nullptr;
    }
    return new (m_pPool->Allocate()) netQueuedMessage(message);
}

void netMessagePool::Free(netQueuedMessage* message) {
    message->~netQueuedMessage();
    m_pPool->Free(message);
}

// ── netChannel: life ────────────────────────────────────────────────────────

void netChannel::Statistics::Clear() {
    m_count = 0;
    m_last = 0;
    m_sum = 0;
    m_total = 0;
    std::fill(std::begin(m_samples), std::end(m_samples), 0);
}

void netChannel::Statistics::Add(uint32_t sample) {
    if (++m_count >= kMaxSamples) {
        m_count = kMaxSamples;
    }
    m_last = (m_last + 1) % kMaxSamples;
    m_sum += sample - m_samples[m_last];
    m_samples[m_last] = sample;
    ++m_total;
}

netChannel::netChannel() {
    Reset();
}

void netChannel::FreeAll(MessageQueue& queue) {
    while (netQueuedMessage* message = queue.First()) {
        queue.Remove(message);
        m_pMessages->Free(message);
    }
}

void netChannel::Reset() {
    m_id = -1;
    m_address = {};
    m_nextKeepAlive = 0;
    m_nextPing = 0;
    m_maxSendCount = 0;
    m_statistics.Clear();
    m_state = kClosed;
    m_pingTime = 0;
    m_pListener = nullptr;
    m_protocolId = 0;
    m_hasQueuedReliable = false;
    m_mustSendPong = false;
    RestartKeepAlive();
    m_nextPing = GetTickCount() + m_policies.m_qosInterval;

    FreeAll(m_reliable);
    FreeAll(m_unreliable);
    FreeAll(m_unacknowledged);
    m_lastQueued = 0;
    m_lastReceived = 0;
    m_lastAcknowledged = 0;
    m_nextReceived = 1;
    m_lastQueuedUnreliable = 0;
    m_nextReceivedUnreliable = 1;
    m_reservedAfterNextReceived = 0;
    m_reservedBeforeMessages = 0;
}

void netChannel::RestartKeepAlive() {
    m_nextKeepAlive = GetTickCount() + m_policies.m_keepAliveInterval;
}

void netChannel::SetPolicies(const netChannelPolicies& policies) {
    m_policies = policies;
    const uint32_t now = GetTickCount();
    m_nextKeepAlive = now + policies.m_keepAliveInterval;
    m_nextPing = now + policies.m_qosInterval;
    m_statistics.Clear();
    m_mustSendPong = false;
}

void netChannel::SetListener(netChannelListener* listener) {
    if (listener == m_pListener) {
        return;
    }
    m_pListener = listener;
    if (listener != nullptr) {
        const uint32_t time = GetTickCount();
        m_pListener->OnListenerSet(m_id, time);
    }
}

void netChannel::SetAddresses(MessageQueue& queue, const netAddress& address) {
    for (netQueuedMessage* message = queue.First(); message != nullptr; message = MessageQueue::Next(message)) {
        message->m_address = address;
    }
}

bool netChannel::ChangeAddress(const netAddress& address, uint32_t queues) {
    if (address.m_ip != m_address.m_ip) {
        m_address = address;
    }
    if ((queues & kNewMessages) != 0) {
        SetAddresses(m_reliable, address);
        SetAddresses(m_unreliable, address);
    }
    if ((queues & kUnacknowledgedMessages) != 0) {
        SetAddresses(m_unacknowledged, address);
    }
    return true;
}

bool netChannel::IsClosing() const {
    return m_state == kClosing;
}

bool netChannel::CanSend() const {
    return m_state == kOpen || m_state == kOpening;
}

bool netChannel::HasMessages() const {
    return m_reliable.First() != nullptr || m_unacknowledged.First() != nullptr || m_unreliable.First() != nullptr;
}

// ── netChannel: sending ─────────────────────────────────────────────────────

bool netChannel::Queue(datBitBuffer& message, uint32_t flags, uint16_t* sequence) {
    if (!CanSend()) {
        return false;
    }
    netQueuedMessage* element = m_pMessages->Allocate(message);
    if (element == nullptr) {
        // Give up an unreliable message for it.
        rage_DebugLog("Message pool is exhausted - attempting recovery...");
        element = m_unreliable.First();
        if (element == nullptr) {
            rage_DebugLog("Message pool is exhausted - cannot queue message. Try increasing scratch heap size.");
            return false;
        }
        rage_DebugLog("Recovering message from unreliable queue");
        m_unreliable.Remove(element);
        *element = netQueuedMessage(message);
    }

    uint16_t number;
    const uint16_t type = message.GetMessageType();
    if ((flags & kReliable) != 0) {
        // The message that asks for the connection has the number 0.
        number = !m_hasQueuedReliable && IsOpening() ? 0 : ++m_lastQueued;
        m_hasQueuedReliable = true;
        m_reliable.PushBack(element);
        rage_DebugLog("S%d: Queued \"%s\" (R), id:%d, seq:%d", m_id, GetNetMessageName(type), type, number);
    } else {
        number = ++m_lastQueuedUnreliable;
        m_unreliable.PushBack(element);
        rage_DebugLog("S%d: Queued \"%s\" (U), id:%d, seq:%d", m_id, GetNetMessageName(type), type, number);
    }
    element->m_sequence = number;
    element->m_address = m_address;
    element->m_time = GetTickCount();
    if (sequence != nullptr) {
        *sequence = number;
    }
    return true;
}

void netChannel::QueueServiceMessages(uint32_t now) {
    if (m_policies.m_keepAliveInterval != 0 && m_reliable.First() == nullptr && IsOpen() &&
        HasCome(m_nextKeepAlive, now)) {
        {
            netMessage message(g_netKeepAliveMessageType);
            Queue(message, kReliable, nullptr);
        }
        RestartKeepAlive();
    }
    if (m_policies.m_qosInterval != 0 && IsOpen() && HasCome(m_nextPing, now)) {
        {
            netMessage message(g_netPingMessageType);
            message.AppendUnsigned(now, 32);
            Queue(message, 0, nullptr);
        }
        m_nextPing = GetTickCount() + m_policies.m_qosInterval;
    }
    if (m_mustSendPong) {
        netMessage message(g_netPongMessageType);
        message.AppendUnsigned(m_pingTime, 32);
        message.AppendUnsigned(now, 32);
        Queue(message, 0, nullptr);
        m_mustSendPong = false;
    }
}

bool netChannel::AddOrSend(netPacket& packet, netSocket& socket, netAddress& address, netQueuedMessage& message,
                           bool isReliable) {
    if (!packet.CanAdd(message.m_message) || (!(message.m_address == address) && packet.m_messageCount != 0)) {
        packet.Compress();
        if (!SendPacket(packet, socket, address)) {
            return false;
        }
        packet.Clear();
    }
    AddToPacket(packet, message, isReliable);
    address = message.m_address;
    return true;
}

bool netChannel::Send(netSocket& socket, uint32_t kinds) {
    m_maxSendCount = 0;
    if (!CanSend() && !IsClosing()) {
        return false;
    }
    const uint32_t now = GetTickCount();
    if (CanSend()) {
        QueueServiceMessages(now);
    }

    netPacket packet(m_protocolId, m_policies.m_isCompressed);
    netAddress address = m_address;

    if ((kinds & kReliable) != 0) {
        const uint32_t nextTime = now + m_policies.m_retransTimeout;
        int count = 0;
        while (netQueuedMessage* message = m_reliable.First()) {
            if (!AddOrSend(packet, socket, address, *message, true)) {
                return false;
            }
            m_reliable.Remove(message);
            m_unacknowledged.PushBack(message);
            message->m_time = nextTime;
            ++message->m_sendCount;
            ++count;
        }
        // Repeat what the other console has not acknowledged in time.
        for (netQueuedMessage* message = m_unacknowledged.First(); message != nullptr;
             message = MessageQueue::Next(message)) {
            if (!HasCome(message->m_time, now)) {
                continue;
            }
            if (!AddOrSend(packet, socket, address, *message, true)) {
                return false;
            }
            message->m_time = nextTime;
            const int sendCount = message->m_sendCount++;
            if (static_cast<uint32_t>(sendCount) > static_cast<uint32_t>(m_maxSendCount)) {
                m_maxSendCount = sendCount;
            }
            ++count;
        }
        if (count != 0) {
            RestartKeepAlive();
        }
    }

    if ((kinds & kUnreliable) != 0) {
        while (netQueuedMessage* message = m_unreliable.First()) {
            if (!AddOrSend(packet, socket, address, *message, false)) {
                return false;
            }
            m_unreliable.Remove(message);
            m_pMessages->Free(message);
        }
    }

    // A packet without messages can still tell the other console what has arrived.
    if (packet.m_messageCount == 0 && !OwesAcknowledgement()) {
        return true;
    }
    packet.Compress();
    return SendPacket(packet, socket, address);
}

bool netChannel::SendPacket(netPacket& packet, netSocket& socket, const netAddress& address) {
    const auto acknowledged = static_cast<uint16_t>(m_nextReceived - 1);
    packet.m_acknowledged = acknowledged;
    if (!socket.SendTo(address, &packet, packet.GetSize())) {
        rage_DebugLog("Network error:\"%s\" sending to:%d.%d.%d.%d:%d", netSocket::GetErrorText(socket.GetError()),
                      address.m_ip >> 24, address.m_ip >> 16 & 0xFF, address.m_ip >> 8 & 0xFF, address.m_ip & 0xFF,
                      address.m_port);
        return false;
    }
    m_lastReceived = acknowledged;
    if (m_pListener != nullptr) {
        m_pListener->OnPacketSent(m_id, packet);
    }
    return true;
}

void netChannel::AddToPacket(netPacket& packet, netQueuedMessage& element, bool isReliable) {
    datBitBuffer& message = element.m_message;
    message.SetHeaderSequence(element.m_sequence);
    message.SetHeaderReliable(isReliable);
    message.SetHeaderBroadcast(false);

    const netAddress& address = element.m_address;
    const uint16_t sequence = message.GetHeaderSequence();
    const uint32_t size = message.GetHeaderByteLength();
    const uint16_t type = message.GetMessageType();
    const char* const kind = message.IsHeaderReliable() ? "R" : "U";
    rage_DebugLog("S%d: %sSending \"%s\" (%s), id:%d, size:%d, seq:%d, retries:%d, to:%d.%d.%d.%d:%d", m_id,
                  element.m_sendCount > 0 ? "Re-" : "", GetNetMessageName(type), kind, type, size, sequence,
                  element.m_sendCount, address.m_ip >> 24, address.m_ip >> 16 & 0xFF, address.m_ip >> 8 & 0xFF,
                  address.m_ip & 0xFF, address.m_port);
    packet.Add(message);
}

// ── netChannel: receiving ───────────────────────────────────────────────────

bool netChannel::ReceiveReliable(datBitBuffer& message) {
    const uint16_t sequence = message.GetHeaderSequence();
    const uint16_t type = message.GetMessageType();
    rage_DebugLog("S%d: Processing \"%s\" (R), id:%d, size:%d, seq:%d", m_id, GetNetMessageName(type), type,
                  message.GetHeaderByteLength(), sequence);
    if (IsOpening()) {
        // This answers the message that has asked for the connection.
        netQueuedMessage* const request = m_unacknowledged.First();
#if !TT_PLATFORM_XBOX360
        if (request == nullptr) {
            return false;   // the packet has acknowledged it already, which no console does
        }
#endif
        m_state = kOpen;
        m_unacknowledged.Remove(request);
        m_pMessages->Free(request);
    } else if (m_nextReceived != sequence) {
        rage_DebugLog("S%d: Unexpected \"%s\" (R) - expected seq:%d, got seq:%d", m_id, GetNetMessageName(type),
                      m_nextReceived, sequence);
        return false;
    }
    RestartKeepAlive();
    m_nextReceived = static_cast<uint16_t>(sequence + 1);
    return true;
}

bool netChannel::ReceiveUnreliable(datBitBuffer& message) {
    constexpr int kManyLost = 10;

    const uint16_t sequence = message.GetHeaderSequence();
    const uint16_t type = message.GetMessageType();
    rage_DebugLog("S%d: Processing \"%s\" (U), id:%d, size:%d, seq:%d", m_id, GetNetMessageName(type), type,
                  message.GetHeaderByteLength(), sequence);
    if (sequence != 0 || m_nextReceivedUnreliable != 1 || !IsOpening()) {
        if (IsOpening()) {
            rage_DebugLog("Received unreliable message before receiving first reliable message");
            return false;
        }
        const int distance = GetDistance(m_nextReceivedUnreliable, sequence);
        if (distance < 0 || distance > kManyLost) {
            rage_DebugLog("S%d: Unexpected \"%s\" (U) - expected seq:%d, got seq:%d", m_id, GetNetMessageName(type),
                          m_nextReceivedUnreliable, sequence);
        }
        if (distance < 0) {
            return false;
        }
    }
    RestartKeepAlive();
    m_nextReceivedUnreliable = static_cast<uint16_t>(sequence + 1);
    if (IsMessage(message, g_netPingMessageType)) {
        uint32_t time = 0;
        message.ReadU32(&time, 32);
        m_pingTime = time;
        m_mustSendPong = true;
    } else if (IsMessage(message, g_netPongMessageType)) {
        OnPong(message);
    }
    return true;
}

bool netChannel::ReceiveAcknowledgement(const netPacket& packet) {
    const uint16_t acknowledged = packet.m_acknowledged;
    if (acknowledged == m_lastAcknowledged) {
        return true;
    }
    rage_DebugLog("S%d: Received ACK for seq:%d", m_id, acknowledged);
    if (GetDistance(m_lastAcknowledged, acknowledged) < 0) {
        rage_DebugLog("S%d: Received duplicate ACK seq:%d?", m_id, acknowledged);
        return true;
    }
    bool isKnown = false;
    netQueuedMessage* message = m_unacknowledged.First();
    while (message != nullptr) {
        const uint16_t sequence = message->m_message.GetHeaderSequence();
        if (GetDistance(acknowledged, sequence) > 0) {
            message = MessageQueue::Next(message);
            continue;
        }
        isKnown = isKnown || sequence == acknowledged;
        m_lastAcknowledged = sequence;
        netQueuedMessage* const next = m_unacknowledged.Remove(message);
        m_pMessages->Free(message);
        message = next;
    }
    if (!isKnown) {
        rage_DebugLog("S%d: Received ACK of unknown seq:%d", m_id, acknowledged);
    }
    return true;
}

void netChannel::OnPong(datBitBuffer& message) {
    uint32_t pingTime = 0;
    uint32_t pongTime = 0;   // on the clock of the other console; not used
    message.ReadU32(&pingTime, 32);
    message.ReadU32(&pongTime, 32);
    m_statistics.Add((GetTickCount() - pingTime) / 2);
}

} // namespace rage
