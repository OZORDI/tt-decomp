/**
 * sha256.hpp — digests of files, to know them again
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#pragma once

#include <array>
#include <string>

#include "installer/byte_source.hpp"

namespace installer {

using Digest = std::array<uint8_t, 32>;

Digest GetDigest(const void* pData, size_t size);
Digest GetDigest(const ByteSource& source);
/** The first `count` bytes as hexadecimal digits. */
std::string ToHex(const Digest& digest, size_t count = 32);

}  // namespace installer
