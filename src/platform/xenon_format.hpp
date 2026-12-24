/**
 * xenon_format.hpp — how the console's graphics chip describes a texture
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. A D3DFORMAT and the words +0x10..+0x27 of a D3DResource hold the bit fields that the
 * chip reads; the game reads some of them itself, so the host build has to fill them in correctly. The layout was read
 * from the library code at 0x82357E68 (format), 0x82358568 (size) and 0x823594E0 (surfaces).
 */
#pragma once

#include <algorithm>
#include <cstdint>

#include "graphics/d3d_device.hpp"

namespace host {

/** Values of m_common >> 16 & 7. */
enum ResourceKind : uint32_t { kVertexBuffer = 1, kIndexBuffer = 2, kTexture = 3, kSurface = 4 };

/** D3DRESOURCETYPE */
enum ResourceType : uint32_t { kTypeSurface = 1, kTypeTexture = 3, kTypeVolume = 4, kTypeCube = 5 };

/** Bits 9-10 of the last word. */
enum Dimension : uint32_t { kDimension2D = 1, kDimension3D = 2, kDimensionCube = 3 };

inline ResourceKind GetKind(const D3DResource& resource) {
    return static_cast<ResourceKind>(resource.m_common >> 16 & 7);
}

/** The words, in place of m_format0, m_address, m_sizes, m_swizzle, m_levels and m_mipAddress. */
struct TextureWords {
    uint32_t& m_word0;    // 2-9 signs, 22-30 pitch in units of 32 blocks, 31 tiled
    uint32_t& m_word1;    // 0-5 data format, 6-7 byte order, 12-31 address
    uint32_t& m_word2;    // sizes - 1
    uint32_t& m_word3;    // 0 number format, 1-12 swizzle
    uint32_t& m_word4;    // 2-5 first mip level, 6-9 last one
    uint32_t& m_word5;    // 9-10 dimension, 12-31 address of the mip levels

    explicit TextureWords(D3DResource& resource)
        : m_word0(resource.m_format0), m_word1(resource.m_address), m_word2(resource.m_sizes),
          m_word3(resource.m_swizzle), m_word4(resource.m_levels), m_word5(resource.m_mipAddress) {}
};

inline uint32_t Field(uint32_t word, int first, int count) {
    return word >> first & ((1u << count) - 1);
}

/** Bits of one texel, by data format. @ 0x82065C68, second byte of each entry */
constexpr uint8_t kBitsPerTexel[64] = {
    1,  1,  8,  16, 16, 16, 32, 32, 8,  8,  16, 16, 16, 32, 32, 16,
    32, 32, 4,  8,  8,  64, 32, 32, 16, 32, 64, 16, 32, 64, 16, 32,
    64, 32, 64, 128, 32, 64, 128, 8, 16, 16, 32, 8, 8,  16, 16, 16,
    32, 8,  32, 4,  8,  8,  32, 32, 32, 96, 4,  4,  4,  4,  32, 32,
};

/** The compressed formats store blocks of 4 x 4 texels. */
inline bool IsBlockCompressed(uint32_t dataFormat) {
    switch (dataFormat) {
    case 18: case 19: case 20:              // DXT1, DXT3, DXT5
    case 49:                                // DXN
    case 51: case 52: case 53:              // DXT with 16 bits for each colour
    case 58: case 59: case 60: case 61:     // DXT3A, DXT5A, CTX1
        return true;
    default:
        return false;
    }
}

struct Size {
    uint32_t m_width, m_height, m_depth;
};

inline Size GetSize(D3DResource& resource) {
    const TextureWords words(resource);
    if (GetKind(resource) == kTexture && Field(words.m_word5, 9, 2) == kDimension3D) {
        return {Field(words.m_word2, 0, 11) + 1, Field(words.m_word2, 11, 11) + 1, Field(words.m_word2, 22, 10) + 1};
    }
    return {Field(words.m_word2, 0, 13) + 1, Field(words.m_word2, 13, 13) + 1, 1};
}

inline ResourceType GetType(D3DResource& resource) {
    if (GetKind(resource) == kSurface) {
        return kTypeSurface;
    }
    switch (Field(resource.m_mipAddress, 9, 2)) {
    case kDimensionCube: return kTypeCube;
    case kDimension3D:   return kTypeVolume;
    default:             return kTypeTexture;
    }
}

/** The inverse of SetFormat. */
inline D3DFORMAT GetFormat(D3DResource& resource) {
    const TextureWords words(resource);
    return static_cast<D3DFORMAT>(Field(words.m_word1, 0, 8) | words.m_word0 >> 31 << 8 |
                                  Field(words.m_word0, 2, 8) << 9 | Field(words.m_word3, 0, 1) << 17 |
                                  Field(words.m_word3, 1, 12) << 18);
}

inline void SetFormat(D3DResource& resource, D3DFORMAT format) {
    TextureWords words(resource);
    const uint32_t bits = static_cast<uint32_t>(format);
    words.m_word0 = (words.m_word0 & 0x7FFFFC03) | Field(bits, 9, 8) << 2 | Field(bits, 8, 1) << 31;
    words.m_word1 = (words.m_word1 & ~0xFFu) | (bits & 0xFF);
    words.m_word3 = (words.m_word3 & ~0x1FFFu) | Field(bits, 17, 1) | Field(bits, 18, 12) << 1;
}

/**
 * Where a mip level is and how its rows follow each other. The rows have the console's distance (a multiple of 32
 * blocks), but on the host they simply follow each other, without the console's tiles of 32 x 32 blocks. Mip levels
 * begin at the second address, one after the other.
 */
struct LevelLayout {
    Size     m_size;           // in texels
    uint32_t m_blocksWide, m_blocksHigh;
    uint32_t m_blockBytes;
    uint32_t m_rowPitch;       // bytes from one row of blocks to the next
    uint32_t m_slicePitch;     // bytes from one slice or face to the next
    uint32_t m_offset;         // of the level, from the address it belongs to
};

LevelLayout GetLevelLayout(D3DResource& texture, uint32_t level);

/** Bytes for the first level and for the others. */
void GetTextureMemorySize(D3DResource& texture, uint32_t* pBaseSize, uint32_t* pMipSize);

/** Fills in the words of a texture without memory. levels 0 = down to 1 x 1. */
void SetTextureHeader(D3DResource& texture, uint32_t width, uint32_t height, uint32_t depth, uint32_t levels,
                      D3DFORMAT format, Dimension dimension);

}  // namespace host
