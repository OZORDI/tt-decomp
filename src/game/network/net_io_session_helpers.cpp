/**
 * net_io_session_helpers.cpp — small helpers of the session and message code
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The original names are not known. The objects are only known through the few
 * fields used here, so they are read through offsets.
 */

#include <cstdint>
#include <cstring>

#include "game/network/net_io_bit_buffer.hpp"

namespace {

using rage::netBitBuffer;

template <typename T>
T& FieldAt(void* object, uint32_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
}

// Reads one value at a fixed position without moving the read cursor.
int32_t PeekSigned(netBitBuffer& buffer, int32_t position, int32_t bitCount) {
    const int32_t savedCursor = buffer.m_readBit;
    buffer.m_readBit = position;
    int32_t value = 0;  // the original leaves it uninitialised if the read fails
    buffer.ReadS32(&value, bitCount);
    buffer.m_readBit = savedCursor;
    return value;
}

// List head that hands out network packets.
struct PacketPool {
    uint8_t  m_unk00[6];
    uint16_t m_freeCount;   // +0x06
    uint8_t  m_unk08[4];
    uint32_t m_pFirstFree;  // +0x0C
};

struct Packet {
    uint32_t     m_pNextFree;   // +0x00
    uint8_t      m_unk04[0x18];
    netBitBuffer m_buffer;      // +0x1C
};

}  // namespace

/**
 * HashStringUppercase @ 0x8223A868 | size: 0x68
 * ELF hash of the text with ASCII letters in upper case.
 */
uint32_t HashStringUppercase(const char* text) {
    uint32_t hash = 0;
    for (; *text != '\0'; ++text) {
        const auto letter = static_cast<signed char>(*text);
        const int32_t upper = letter >= 'a' && letter <= 'z' ? letter - 0x20 : letter;
        hash = (hash << 4) + static_cast<uint32_t>(upper);
        const uint32_t highBits = hash & 0xF0000000;
        if (highBits != 0) {
            hash ^= highBits ^ (highBits >> 24);
        }
    }
    return hash;
}

/**
 * PacketPool_Release @ 0x82416F20 | size: 0x60
 * Drops the packet's data and puts it back at the front of the free list.
 * `poolPointer` holds the guest address of the pool. The original compares the
 * packet with null as well, but only after it has used it.
 */
void PacketPool_Release(const uint32_t* poolPointer, void* packetMemory) {
    auto* packet = static_cast<Packet*>(packetMemory);
    packet->m_buffer.Clear();
    auto* pool = reinterpret_cast<PacketPool*>(static_cast<uintptr_t>(*poolPointer));
    packet->m_pNextFree = pool->m_pFirstFree;
    pool->m_pFirstFree = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(packet));
    ++pool->m_freeCount;
}

/**
 * IsStateOneOrTwo @ 0x824172D8 | size: 0x50
 * Tests the state at +0xC0 of a session object. What the two values stand for
 * was not established.
 */
bool IsStateOneOrTwo(const void* session) {
    const auto state = *reinterpret_cast<const int32_t*>(static_cast<const uint8_t*>(session) + 0xC0);
    return state == 1 || state == 2;
}

/**
 * IsMessageInsidePacket @ 0x82418CE8 | size: 0x64
 * Whether the whole message lies in the payload of a received packet. The
 * payload follows an 8-byte header with its little-endian length at +0x02.
 */
bool IsMessageInsidePacket(const uint8_t* packet, netBitBuffer* message) {
    const uint32_t payload = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(packet)) + 8;
    const uint32_t payloadLength = packet[2] | packet[3] << 8;
    const uint32_t start = message->m_pReadData;
    const uint32_t length = message->GetHeaderByteLength();
    return start >= payload && start + length <= payload + payloadLength;
}

/**
 * ContainsName @ 0x8236A0F8 | size: 0x80
 * Looks for the text among the 24-byte entries at +0x50, whose number is at
 * +0xB0.
 */
bool ContainsName(void* object, const char* text) {
    constexpr uint32_t kEntrySize = 0x18;
    const auto count = FieldAt<int32_t>(object, 0xB0);
    for (int32_t i = 0; i < count; ++i) {
        if (std::strcmp(text, &FieldAt<char>(object, 0x50 + i * kEntrySize)) == 0) {
            return true;
        }
    }
    return false;
}

/**
 * PeekGamerField @ 0x823B4508 | size: 0x54
 * Reads a signed value from the bit buffer at +0xA5C of a gamer. The upper half
 * of `field` is the position, the lower half the number of bits.
 */
int32_t PeekGamerField(void* gamer, uint32_t field) {
    return PeekSigned(FieldAt<netBitBuffer>(gamer, 0xA5C), static_cast<int32_t>(field >> 16),
                      static_cast<int32_t>(field & 0xFFFF));
}

/**
 * PeekGamerField28 @ 0x823B4868 | size: 0x54
 * Reads the three bits at bit 28 of the same buffer.
 */
int32_t PeekGamerField28(void* gamer) {
    return PeekSigned(FieldAt<netBitBuffer>(gamer, 0xA5C), 28, 3);
}

/**
 * PeekGamerField48 @ 0x823B4F20 | size: 0x54
 * Reads the six bits at bit 48 of the same buffer.
 */
int32_t PeekGamerField48(void* gamer) {
    return PeekSigned(FieldAt<netBitBuffer>(gamer, 0xA5C), 48, 6);
}

/**
 * PeekMessageField16 @ 0x8236A3A0 | size: 0x50
 * The 16 bits at bit 16 of a message.
 */
uint32_t PeekMessageField16(netBitBuffer* message) {
    const int32_t savedCursor = message->m_readBit;
    message->m_readBit = 16;
    uint32_t value = 0;  // the original leaves it uninitialised if the read fails
    message->ReadU32(&value, 16);
    message->m_readBit = savedCursor;
    return value;
}
