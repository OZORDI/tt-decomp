/**
 * texture_tiles.hpp — takes the textures of the console out of their tiles
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The same as tools/assets/texture.py, where the order of the tiles is described.
 */
#pragma once

#include <functional>

#include "installer/byte_source.hpp"

namespace installer {

/** The six words of a D3DResource that describe a texture. */
struct TextureWords {
    uint32_t m_format0, m_address, m_sizes, m_swizzle, m_levels, m_mipAddress;
};

struct HostTexture {
    Buffer m_first;         // the first level, for all faces or slices
    Buffer m_others;        // the other levels, may be empty
};

/** Gives the memory at an address of the console; throws if it is not in the file. */
using ConsoleMemory = std::function<const uint8_t*(uint32_t address, size_t size)>;

HostTexture ConvertTexture(const TextureWords& words, const ConsoleMemory& memory);

}  // namespace installer
