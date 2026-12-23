/**
 * net_packet.hpp — what the consoles send each other over UDP
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/network/net_io_bit_buffer.hpp"

namespace rage {

/** 16-bit number with the low byte first, in contrast to the numbers of the console. */
class netLittleEndian16 {
public:
    operator uint16_t() const { return static_cast<uint16_t>(m_bytes[0] | m_bytes[1] << 8); }
    netLittleEndian16& operator=(uint16_t value) {
        m_bytes[0] = static_cast<uint8_t>(value);
        m_bytes[1] = static_cast<uint8_t>(value >> 8);
        return *this;
    }

private:
    uint8_t m_bytes[2];
};

/** Several messages behind a header, size 0x400. The name is ours. */
struct netPacket {
    static constexpr int kMaxSize = 0x400;
    static constexpr int kHeaderSize = 8;
    static constexpr int kMaxDataSize = kMaxSize - kHeaderSize;
    static constexpr int kMaxMessages = 0xFF;
    static constexpr int kMinMessageSize = 6;   // the header of a message

    enum Flags : uint8_t {
        kUnconnected  = 0x01,   // is not for a connection
        kCompressible = 0x02,
        kCompressed   = 0x04,
    };

    netPacket() { Clear(); }
    netPacket(uint16_t protocolId, bool isCompressible) : netPacket() {
        m_protocolId = protocolId;
        m_flags = isCompressible ? kCompressible : 0;
    }

    /** Drops the messages. Inlined in the original, like the constructors. */
    void Clear() {
        m_acknowledged = 0;
        m_dataSize = 0;
        m_messageCount = 0;
        m_flags &= kCompressible;
    }
    int GetSize() const { return kHeaderSize + m_dataSize; }
    bool IsCompressed() const { return (m_flags & kCompressed) != 0; }

    /** Whether the packet has room for the message. @ 0x82418B58 */
    bool CanAdd(netBitBuffer& message) const;
    /** Copies the message to the end. False if there is no room. @ 0x82418BD0 */
    bool Add(netBitBuffer& message);

    /** Makes `message` a view of the first message. False without messages. Inlined in the original. */
    bool GetFirst(netBitBuffer& message) const;
    /** Moves a view of a message to the one behind it. False at the end. @ 0x82418C60 */
    bool GetNext(netBitBuffer& message) const;
    /** Whether the whole message lies in the data. @ 0x82418CE8 */
    bool Contains(netBitBuffer& message) const;

    /** Whether a packet that was received is free of errors. Prints what is wrong. @ 0x82418960 */
    bool Validate(uint16_t protocolId, int receivedSize) const;

    /** Does nothing unless the packet is kCompressible and gets smaller. @ 0x82418D50 */
    void Compress();
    /** False if the data does not fit in the packet. @ 0x82418E58 */
    bool Decompress();

    netLittleEndian16 m_acknowledged;   // +0x00  last reliable message that the sender has got
    netLittleEndian16 m_dataSize;       // +0x02
    netLittleEndian16 m_protocolId = {};   // +0x04
    uint8_t m_messageCount;             // +0x06
    uint8_t m_flags = 0;                // +0x07
    uint8_t m_data[kMaxDataSize];       // +0x08
};
static_assert(sizeof(netPacket) == netPacket::kMaxSize);

} // namespace rage
