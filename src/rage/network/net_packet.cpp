/**
 * net_packet.cpp — what the consoles send each other over UDP
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/debug_log.h"
#include "rage/network/net_packet.hpp"

#include <cstring>

#include "platform/platform.h"
#include "rage/network/net_compression.hpp"

namespace rage {

namespace {

// The size of the original is not known; its stack frame has room for about this much.
constexpr int kCompressionBufferSize = 0x4C8;

/** Makes a buffer a view of `bitCount` bits that it cannot change. Inlined in the original. */
void SetView(datBitBuffer& buffer, const uint8_t* data, int bitCount) {
    buffer.Clear();
    buffer.m_pReadData = data;
    buffer.m_baseBit = 0;
    buffer.m_numBits = bitCount;
    buffer.m_capacityBits = bitCount;
}

/** Makes a buffer a view of a message, whose length is in its header. @ 0x824188F0 */
void SetMessage(datBitBuffer& buffer, const uint8_t* data) {
    constexpr int kHeaderBits = 8 * netPacket::kMinMessageSize;
    SetView(buffer, data, kHeaderBits);
    SetView(buffer, data, 8 * static_cast<int>(buffer.GetHeaderByteLength()));
    if (buffer.m_numBits >= kHeaderBits) {
        buffer.m_readBit = kHeaderBits;
    }
}

} // namespace

bool netPacket::CanAdd(datBitBuffer& message) const {
    const int length = static_cast<int>(message.GetHeaderByteLength());
    return length >= kMinMessageSize && length <= kMaxDataSize - m_dataSize && m_messageCount < kMaxMessages;
}

bool netPacket::Add(datBitBuffer& message) {
    if (!CanAdd(message)) {
        return false;
    }
    const uint32_t length = message.GetHeaderByteLength();
    std::memcpy(m_data + m_dataSize, message.m_pReadData, length);
    ++m_messageCount;
    m_dataSize = static_cast<uint16_t>(m_dataSize + length);
    return true;
}

bool netPacket::GetFirst(datBitBuffer& message) const {
    if (m_messageCount == 0) {
        return false;
    }
    SetMessage(message, m_data);
    return true;
}

bool netPacket::GetNext(datBitBuffer& message) const {
    if (!Contains(message)) {
        return false;
    }
    const uint8_t* const current = message.m_pReadData;
    const uint8_t* const next = current + message.GetHeaderByteLength();
    if (next <= current || next + kMinMessageSize > m_data + m_dataSize) {
        return false;
    }
    SetMessage(message, next);
    return true;
}

bool netPacket::Contains(datBitBuffer& message) const {
    const uint8_t* const start = message.m_pReadData;
    const uint32_t length = message.GetHeaderByteLength();
    return start >= m_data && start + length <= m_data + m_dataSize;
}

bool netPacket::Validate(uint16_t protocolId, int receivedSize) const {
    if (IsCompressed()) {
        rage_DebugLog("Packet is still compressed, Validate will fail, call UnPack before we validate.");
        return false;
    }
    if (static_cast<uint32_t>(receivedSize - kHeaderSize) > kMaxDataSize) {
        rage_DebugLog("Packet with invalid size:%d dropped", receivedSize);
        return false;
    }
    if (m_protocolId != protocolId) {
        return false;
    }
    // Compression has changed the size.
    if ((m_flags & kCompressible) == 0 && GetSize() != receivedSize) {
        rage_DebugLog("Invalid packet with reported size:%d (actually:%d) dropped", GetSize(), receivedSize);
        return false;
    }

    bool isValid = true;
    int totalSize = 0;
    int count = 0;
    datBitBuffer message;
    message.InitForMessage();
    for (bool isMessage = GetFirst(message); isMessage; isMessage = GetNext(message)) {
        const int length = static_cast<int>(message.GetHeaderByteLength());
        if (length < kMinMessageSize) {
            rage_DebugLog("Invalid message with bogus size %d dropped", length);
            isValid = false;
            break;
        }
        totalSize += length;
        ++count;
    }
    if (isValid && count != m_messageCount) {
        rage_DebugLog("Total message count (%d) doesn't agree with packet message count (%d) - dropped", count,
                      m_messageCount);
        isValid = false;
    } else if (isValid && totalSize != m_dataSize) {
        rage_DebugLog("Total message size (%d) doesn't agree with packet size (%d) - dropped", totalSize,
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
        rage_DebugLog("Tried to compress packet 2x");
        return;
    }
    const uint32_t size = m_dataSize;
    if (size == 0) {
        return;
    }
    uint8_t compressed[kCompressionBufferSize];
    const uint32_t compressedSize = netCompress(compressed, m_data, size);
    if (compressedSize >= size) {
        rage_DebugLog("Compression failed for packet of size %u", size);
        return;
    }
    rage_DebugLog("Compressed packet %u down to %u", size, compressedSize);
    m_flags |= kCompressed;
    std::memcpy(m_data, compressed, compressedSize);
    m_dataSize = static_cast<uint16_t>(compressedSize);
}

bool netPacket::Decompress() {
    if (!IsCompressed()) {
        return true;
    }
    uint8_t data[kCompressionBufferSize];
#if !TT_PLATFORM_XBOX360
    if (!netCanDecompress(m_data, m_dataSize, sizeof(data))) {
        rage_DebugLog("Packet with bad compressed data dropped");
        return false;
    }
#endif
    // The original does not check whether the data fits in the buffer.
    const uint32_t size = netDecompress(data, m_data);
    m_flags &= static_cast<uint8_t>(~kCompressed);
    if (size >= static_cast<uint32_t>(kMaxDataSize)) {
        rage_DebugLog("Packet decompressed to (%u) larger than our internal buffers size (%u)", size, kMaxDataSize);
        m_dataSize = 0;
        return false;
    }
    rage_DebugLog("Successfully decompress packet from %u to %u", static_cast<uint32_t>(m_dataSize), size);
    std::memcpy(m_data, data, size);
    m_dataSize = static_cast<uint16_t>(size);
    return true;
}

} // namespace rage
