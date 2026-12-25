/**
 * pong_net_ack.hpp — acknowledged messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cfloat>
#include <cstdint>

#include "game/network/pong_net_message_data.hpp"

/**
 * AckHandling — vtable @ 0x82071654
 *
 * Remembers the messages that must be acknowledged by the other machine. When
 * the acknowledgement of a sequence number arrives, the callbacks of that
 * message and of all older ones are called.
 */
class AckHandling {
public:
    static constexpr int kMaxPackets = 20;

    AckHandling();
    virtual ~AckHandling();   // [0] @ 0x823D3480, body @ 0x823D34D0

    /** Starts to wait for the acknowledgement of a message. @ 0x823D3640 */
    void Add(const netCallback& onAcknowledged, const uint16_t& sequence);
    /** Handles a received acknowledgement. @ 0x823D3740 */
    void ProcessSequence(const uint16_t& sequence);
    /** Gives up on messages that are older than 5 seconds. @ 0x823D3530 */
    void Update();
    /** Forgets all messages. Inlined in the original. */
    void ReleaseAll();

private:
    struct Packet {
        netCallback m_onAcknowledged;         // +0x00
        uint16_t    m_sequence = 0;           // +0x10
        bool        m_hasSequence = false;    // +0x12
        float       m_sendTime = -FLT_MAX;    // +0x14
        uint16_t    m_prevFree = 0;           // +0x18
        uint16_t    m_nextFree = 0;           // +0x1A
    };

    /** Array of packets with a list of the free ones. Constructor @ 0x823D38D0. */
    struct PacketPool {
        static constexpr uint16_t kNone = 0xFFFF;

        PacketPool();
        Packet* Allocate();                   // inlined in Add
        void    Free(Packet* packet);         // inlined in ReleasePacket

        Packet   m_packets[kMaxPackets];      // +0x000
        uint16_t m_freeCount = kMaxPackets;   // +0x230
        uint16_t m_capacity = kMaxPackets;    // +0x232
        uint16_t m_firstFree = 0;             // +0x234
    };

    void ReleasePacket(Packet* packet);       // @ 0x823D3828
    void RemoveAt(int index);                 // inlined in the original

    alignas(16) Packet* m_pPending[kMaxPackets];       // +0x10  not sorted
    int32_t    m_pendingCount = 0;            // +0x60
    alignas(16) PacketPool m_pool;                        // +0x70
};
