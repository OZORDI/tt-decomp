/**
 * net_compression.hpp — compression of the packets
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * An LZ77 method. Compressed data begins with the number of bytes that follow, 24 bits with the
 * low byte first. Then come groups of a byte with flags and eight tokens, the first of which
 * belongs to the highest flag:
 *
 *   1  one byte as it is
 *   0  a repetition, two bytes: the low 4 bits are the length - 3, the 12 bits above them the
 *      distance - 1
 *
 * The names are ours.
 */
#pragma once

#include <cstdint>

#include "platform/platform.h"

namespace rage {

/**
 * Returns the size of the compressed data, 0 for no data. In the worst case it is an eighth longer
 * than `source`, and 4 bytes. @ 0x8241FF60
 */
uint32_t netCompress(uint8_t* target, const uint8_t* source, uint32_t size);

/** Returns the size of the data. Checks neither of the buffers. @ 0x82420210 */
uint32_t netDecompress(uint8_t* target, const uint8_t* source);

#if !TT_PLATFORM_XBOX360
/** Whether `size` bytes are whole compressed data that needs no more than `room`. Not part of the original game. */
bool netCanDecompress(const uint8_t* source, uint32_t size, uint32_t room);
#endif

} // namespace rage
