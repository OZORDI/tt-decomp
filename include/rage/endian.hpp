/**
 * endian.hpp — byte order of numbers in files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>
#include <cstring>

/** A little-endian number from a file, or the other way round. */
inline uint16_t SwapLittleEndian(uint16_t value) {
    uint8_t bytes[2];
    memcpy(bytes, &value, sizeof(bytes));
    return static_cast<uint16_t>(bytes[0] | bytes[1] << 8);
}

inline uint32_t SwapLittleEndian(uint32_t value) {
    uint8_t bytes[4];
    memcpy(bytes, &value, sizeof(bytes));
    return bytes[0] | static_cast<uint32_t>(bytes[1]) << 8 | static_cast<uint32_t>(bytes[2]) << 16
         | static_cast<uint32_t>(bytes[3]) << 24;
}

/** The same for big-endian numbers, which the console reads without a change. */
inline uint32_t SwapBigEndian(uint32_t value) {
    uint8_t bytes[4];
    memcpy(bytes, &value, sizeof(bytes));
    return bytes[3] | static_cast<uint32_t>(bytes[2]) << 8 | static_cast<uint32_t>(bytes[1]) << 16
         | static_cast<uint32_t>(bytes[0]) << 24;
}
