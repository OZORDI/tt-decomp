/**
 * pong_net_ack.cpp — acknowledged messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_ack.hpp"

#include "game/network/pong_net_game_access.hpp"

extern "C" void rage_DebugLog(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

// ─────────────────────────────────────────────────────────────────────────────
// AckHandling::PacketPool
// ─────────────────────────────────────────────────────────────────────────────

/** @ 0x823D38D0 | size: 0xC8 */
AckHandling::PacketPool::PacketPool() {
    for (int i = 0; i < kMaxPackets; ++i) {
        m_packets[i].m_prevFree = i > 0 ? static_cast<uint16_t>(i - 1) : kNone;
        m_packets[i].m_nextFree = i < kMaxPackets - 1 ? static_cast<uint16_t>(i + 1) : kNone;
    }
}

AckHandling::Packet* AckHandling::PacketPool::Allocate() {
    if (m_firstFree == kNone) {
        return nullptr;
    }
    Packet& packet = m_packets[m_firstFree];
    m_firstFree = packet.m_nextFree;
    if (m_firstFree != kNone) {
        m_packets[m_firstFree].m_prevFree = kNone;
    }
    packet.m_nextFree = kNone;
    --m_freeCount;
    return &packet;
}

void AckHandling::PacketPool::Free(Packet* packet) {
    const auto index = static_cast<uint16_t>(packet - m_packets);
    packet->m_nextFree = m_firstFree;
    if (m_firstFree != kNone) {
        m_packets[m_firstFree].m_prevFree = index;
    }
    m_firstFree = index;
    ++m_freeCount;
}

// ─────────────────────────────────────────────────────────────────────────────
// AckHandling
// ─────────────────────────────────────────────────────────────────────────────

AckHandling::AckHandling() = default;

AckHandling::~AckHandling() {
    ReleaseAll();
}

/** AckHandling::ReleasePacket @ 0x823D3828 | size: 0xA8 */
void AckHandling::ReleasePacket(Packet* packet) {
    packet->m_onAcknowledged = netCallback{};
    packet->m_sendTime = -FLT_MAX;
    packet->m_sequence = 0;
    packet->m_hasSequence = false;
    m_pool.Free(packet);
}

/** Releases a pending packet and moves the last one to its place. */
void AckHandling::RemoveAt(int index) {
    ReleasePacket(m_pPending[index]);
    --m_pendingCount;
    m_pPending[index] = m_pPending[m_pendingCount];
}

void AckHandling::ReleaseAll() {
    while (m_pendingCount > 0) {
        --m_pendingCount;
        ReleasePacket(m_pPending[m_pendingCount]);
    }
}

/**
 * AckHandling::Add @ 0x823D3640 | size: 0x100
 *
 * With 20 messages pending the original writes to a null packet. Here the
 * message is not remembered in that case.
 */
void AckHandling::Add(const netCallback& onAcknowledged, const uint16_t& sequence) {
    Packet* packet = m_pool.Allocate();
    if (packet == nullptr) {
        return;
    }
    packet->m_onAcknowledged = onAcknowledged;
    packet->m_sequence = sequence;
    packet->m_hasSequence = true;
    packet->m_sendTime = pongnet::GetMainClock()->GetTime();
    m_pPending[m_pendingCount++] = packet;
}

/**
 * AckHandling::ProcessSequence @ 0x823D3740 | size: 0xE8
 *
 * Sequence numbers wrap around, so they are compared by their 16-bit difference.
 */
void AckHandling::ProcessSequence(uint16_t sequence) {
    int count = m_pendingCount;   // a callback may add messages; they are not looked at
    for (int i = 0; i < count;) {
        const Packet* packet = m_pPending[i];
        if (!packet->m_hasSequence || static_cast<int16_t>(packet->m_sequence - sequence) > 0) {
            ++i;
            continue;
        }
        rage_DebugLog("AckHandling::ProcessSequence processing %d", packet->m_sequence);
        packet->m_onAcknowledged.Invoke(nullptr);
        RemoveAt(i);
        --count;
    }
}

/** AckHandling::Update @ 0x823D3530 | size: 0x10C */
void AckHandling::Update() {
    constexpr float kTimeoutSeconds = 5.0f;
    const float now = pongnet::GetMainClock()->GetTime();
    for (int i = 0; i < m_pendingCount;) {
        const Packet* packet = m_pPending[i];
        if (!(now - packet->m_sendTime > kTimeoutSeconds)) {
            ++i;
            continue;
        }
        rage_DebugLog("Warning: failed to receive Ack for packet %d",
                      packet->m_hasSequence ? packet->m_sequence : -1);
        RemoveAt(i);
    }
}
