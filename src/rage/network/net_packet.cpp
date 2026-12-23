/**
 * net_packet.cpp — what the consoles send each other over UDP
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/net_packet.hpp"

#include <cstring>

#include "rage/network/net_compression.hpp"

extern "C" void nop_8240E6D0(const char* format, ...);   // debug output, empty in the shipped game

namespace rage {

namespace {

// The size of the original is not known; its stack frame has room for about this much.
constexpr int kCompressionBufferSize = 0x4C8;

const uint8_t* GetData(const netBitBuffer& message) {
    return reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(message.m_pReadData));
}

/** Makes a buffer a view of `bitCount` bits that it cannot change. Inlined in the original. */
void SetView(netBitBuffer& buffer, const uint8_t* data, int bitCount) {
    buffer.Clear();
    buffer.m_pReadData = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(data));
    buffer.m_baseBit = 0;
    buffer.m_numBits = bitCount;
    buffer.m_capacityBits = bitCount;
}

/** Makes a buffer a view of a message, whose length is in its header. @ 0x824188F0 */
void SetMessage(netBitBuffer& buffer, const uint8_t* data) {
    constexpr int kHeaderBits = 8 * netPacket::kMinMessageSize;
    SetView(buffer, data, kHeaderBits);
    SetView(buffer, data, 8 * static_cast<int>(buffer.GetHeaderByteLength()));
    if (buffer.m_numBits >= kHeaderBits) {
        buffer.m_readBit = kHeaderBits;
    }
}

} // namespace

bool netPacket::CanAdd(netBitBuffer& message) const {
    const int length = static_cast<int>(message.GetHeaderByteLength());
    return length >= kMinMessageSize && length <= kMaxDataSize - m_dataSize && m_messageCount < kMaxMessages;
}

bool netPacket::Add(netBitBuffer& message) {
    if (!CanAdd(message)) {
        return false;
    }
    const uint32_t length = message.GetHeaderByteLength();
    std::memcpy(m_data + m_dataSize, GetData(message), length);
    ++m_messageCount;
    m_dataSize = static_cast<uint16_t>(m_dataSize + length);
    return true;
}

bool netPacket::GetFirst(netBitBuffer& message) const {
    if (m_messageCount == 0) {
        return false;
    }
    SetMessage(message, m_data);
    return true;
}

bool netPacket::GetNext(netBitBuffer& message) const {
    if (!Contains(message)) {
        return false;
    }
    const uint8_t* const current = GetData(message);
    const uint8_t* const next = current + message.GetHeaderByteLength();
    if (next <= current || next + kMinMessageSize > m_data + m_dataSize) {
        return false;
    }
    SetMessage(message, next);
    return true;
}

bool netPacket::Contains(netBitBuffer& message) const {
    const uint8_t* const start = GetData(message);
    const uint32_t length = message.GetHeaderByteLength();
    return start >= m_data && start + length <= m_data + m_dataSize;
}

bool netPacket::Validate(uint16_t protocolId, int receivedSize) const {
    if (IsCompressed()) {
        nop_8240E6D0("Packet is still compressed, Validate will fail, call UnPack before we validate.");
        return false;
    }
    if (static_cast<uint32_t>(receivedSize - kHeaderSize) > kMaxDataSize) {
        nop_8240E6D0("Packet with invalid size:%d dropped", receivedSize);
        return false;
    }
    if (m_protocolId != protocolId) {
        return false;
    }
    // Compression has changed the size.
    if ((m_flags & kCompressible) == 0 && GetSize() != receivedSize) {
        nop_8240E6D0("Invalid packet with reported size:%d (actually:%d) dropped", GetSize(), receivedSize);
        return false;
    }

    bool isValid = true;
    int totalSize = 0;
    int count = 0;
    netBitBuffer message;
    message.InitForMessage();
    for (bool isMessage = GetFirst(message); isMessage; isMessage = GetNext(message)) {
        const int length = static_cast<int>(message.GetHeaderByteLength());
        if (length < kMinMessageSize) {
            nop_8240E6D0("Invalid message with bogus size %d dropped", length);
            isValid = false;
            break;
        }
        totalSize += length;
        ++count;
    }
    if (isValid && count != m_messageCount) {
        nop_8240E6D0("Total message count (%d) doesn't agree with packet message count (%d) - dropped", count,
                     m_messageCount);
        isValid = false;
    } else if (isValid && totalSize != m_dataSize) {
        nop_8240E6D0("Total message size (%d) doesn't agree with packet size (%d) - dropped", totalSize,
                     static_cast<int>(m_dataSize));
        isValid = false;
    }
    message.Clear();
    return isValid;
}

void netPacket::Compress() {
    if ((m_flags & kCompressible) == 0) {
        return;
    }
    if (IsCompressed()) {
        nop_8240E6D0("Tried to compress packet 2x");
        return;
    }
    const uint32_t size = m_dataSize;
    if (size == 0) {
        return;
    }
    uint8_t compressed[kCompressionBufferSize];
    const uint32_t compressedSize = netCompress(compressed, m_data, size);
    if (compressedSize >= size) {
        nop_8240E6D0("Compression failed for packet of size %u", size);
        return;
    }
    nop_8240E6D0("Compressed packet %u down to %u", size, compressedSize);
    m_flags |= kCompressed;
    std::memcpy(m_data, compressed, compressedSize);
    m_dataSize = static_cast<uint16_t>(compressedSize);
}

bool netPacket::Decompress() {
    if (!IsCompressed()) {
        return true;
    }
    uint8_t data[kCompressionBufferSize];
    // The original does not check whether the data fits in the buffer either.
    const uint32_t size = netDecompress(data, m_data);
    m_flags &= static_cast<uint8_t>(~kCompressed);
    if (size >= static_cast<uint32_t>(kMaxDataSize)) {
        nop_8240E6D0("Packet decompressed to (%u) larger than our internal buffers size (%u)", size, kMaxDataSize);
        m_dataSize = 0;
        return false;
    }
    nop_8240E6D0("Successfully decompress packet from %u to %u", static_cast<uint32_t>(m_dataSize), size);
    std::memcpy(m_data, data, size);
    m_dataSize = static_cast<uint16_t>(size);
    return true;
}

} // namespace rage
