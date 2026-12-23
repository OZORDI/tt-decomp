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
 * PeekGamerField @ 0x823B4508 | size: 0x54
 * Reads a signed value from the bit buffer at +0xA5C of a gamer. The upper half
 * of `field` is the position, the lower half the number of bits.
 */
int32_t PeekGamerField(void* gamer, uint32_t field) {
    return PeekSigned(FieldAt<netBitBuffer>(gamer, 0xA5C), static_cast<int32_t>(field >> 16),
                      static_cast<int32_t>(field & 0xFFFF));
}
