/**
 * texture_tiles.cpp — takes the textures of the console out of their tiles
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. See tools/assets/texture.py for the format and where the order of the blocks comes from.
 */
#include "installer/texture_tiles.hpp"

#include <algorithm>
#include <cstring>
#include <utility>
#include <vector>

namespace installer {

namespace {

/** Bits of one texel by data format, 0x82065C68 */
constexpr uint8_t kBits[64] = {1,  1,  8,  16, 16, 16, 32, 32, 8,  8,  16, 16, 16, 32,  32, 16, 32, 32,  4, 8,  8,
                               64, 32, 32, 16, 32, 64, 16, 32, 64, 16, 32, 64, 32, 64, 128, 32, 64, 128, 8, 16, 16,
                               32, 8,  8,  16, 16, 16, 32, 8,  32, 4,  8,  8,  32, 32, 32,  96, 4,  4,   4, 4,  32, 32};

constexpr uint32_t kPage = 4096;
constexpr int kTile = 32;           // blocks on each side
constexpr int kNoPackedLevel = 99;

uint32_t Bits(uint32_t word, int first, int count) {
    return word >> first & ((1u << count) - 1);
}

/** How many bits a number has: 0 for 0. */
int Length(int value) {
    int count = 0;
    for (; value > 0; value >>= 1) {
        ++count;
    }
    return count;
}

int RoundUp(int value, int unit) {
    return (value + unit - 1) / unit * unit;
}

bool IsCompressed(uint32_t format) {
    for (const uint32_t known : {18, 19, 20, 49, 51, 52, 53, 58, 59, 60, 61}) {
        if (format == known) {
            return true;
        }
    }
    return false;
}

struct ConsoleLevel {
    int      m_level, m_face;
    uint32_t m_address;
    int      m_width, m_height;     // in blocks, whole tiles
    int      m_x, m_y;              // where the level begins in them
};

class Texture {
public:
    explicit Texture(const TextureWords& words) {
        const uint32_t w0 = words.m_format0, w1 = words.m_address, w2 = words.m_sizes, w4 = words.m_levels, w5 = words.m_mipAddress;
        const uint32_t format = Bits(w1, 0, 6);
        m_endian = static_cast<int>(Bits(w1, 6, 2));
        m_isTiled = Bits(w0, 31, 1) != 0;
        m_isVolume = Bits(w5, 9, 2) == 2;
        m_isPacked = Bits(w5, 11, 1) != 0;
        m_width = static_cast<int>(m_isVolume ? Bits(w2, 0, 11) : Bits(w2, 0, 13)) + 1;
        m_height = static_cast<int>(m_isVolume ? Bits(w2, 11, 11) : Bits(w2, 13, 13)) + 1;
        m_depth = m_isVolume ? static_cast<int>(Bits(w2, 22, 10)) + 1 : 1;
        m_levels = static_cast<int>(Bits(w4, 6, 4)) + 1;
        m_faces = Bits(w5, 9, 2) == 3 ? 6 : 1;
        m_pitch = static_cast<int>(Bits(w0, 22, 9)) * 32;
        m_address = w1 & 0xFFFFF000;
        m_mipAddress = w5 & 0xFFFFF000;
        m_edge = IsCompressed(format) ? 4 : 1;
        m_block = std::max(kBits[format] * m_edge * m_edge / 8, 1);
    }

    HostTexture Convert(const ConsoleMemory& memory) const {
        const std::vector<ConsoleLevel> levels = GetConsoleLevels();
        size_t sizes[2] = {};
        for (int level = 0; level < m_levels; ++level) {
            sizes[level != 0] += GetHostFaceSize(level) * static_cast<size_t>(GetLayers(level));
        }
        HostTexture result = {Buffer(sizes[0]), Buffer(sizes[1])};
        size_t offset = 0;
        for (const ConsoleLevel& level : levels) {
            if (level.m_level == 1 && level.m_face == 0) {
                offset = 0;
            }
            uint8_t* const pOut = (level.m_level != 0 ? result.m_others : result.m_first).Data() + offset;
            const int layers = m_isVolume ? GetLayers(level.m_level) : 1;
            CopyLevel(level, memory, pOut);
            offset += GetHostFaceSize(level.m_level) * static_cast<size_t>(layers);
        }
        return result;
    }

private:
    std::pair<int, int> GetBlocks(int level) const {
        return {(std::max(m_width >> level, 1) + m_edge - 1) / m_edge, (std::max(m_height >> level, 1) + m_edge - 1) / m_edge};
    }
    /** The first level in the tile that the small ones share. */
    int GetPackedLevel() const {
        return m_isPacked ? std::max(Length(std::min(m_width, m_height) - 1) - 4, 0) : kNoPackedLevel;
    }
    std::pair<int, int> GetPackedPlace(int level) const {
        const int w = Length(m_width - 1), h = Length(m_height - 1);
        const int base = GetPackedLevel(), n = level - base;
        int x = 0, y = 0;
        if (n < 3) {
            (w > h ? y : x) = 16 >> n;
        } else if (w > h) {
            x = (1 << (w - base)) >> (n - 2);
        } else {
            y = (1 << (h - base)) >> (n - 2);
        }
        return {x / m_edge, y / m_edge};
    }
    int GetPackedSlice(int level) const {
        const int n = level - GetPackedLevel();
        if (m_depth == 1 || n < 3 || (1 << (std::max(Length(m_width - 1), Length(m_height - 1)) - GetPackedLevel())) >> (n - 2) >= 4) {
            return 0;
        }
        return std::max(Length(m_depth - 1) - n, 1) * 4;
    }
    /** Slices of a level with those that fill its tiles. */
    int GetStoredSlices(int level) const {
        if (!m_isVolume) {
            return 1;
        }
        return level != 0 ? RoundUp(std::max((1 << Length(m_depth - 1)) >> std::min(level, GetPackedLevel()), 1), 4) : RoundUp(m_depth, 4);
    }
    /** Faces or slices that the host has. */
    int GetLayers(int level) const { return m_isVolume ? std::max(m_depth >> level, 1) : m_faces; }

    size_t GetHostRow(int level) const { return static_cast<size_t>(RoundUp(GetBlocks(level).first, 32)) * static_cast<size_t>(m_block); }
    size_t GetHostFaceSize(int level) const {
        return (GetHostRow(level) * static_cast<size_t>(GetBlocks(level).second) + 15) / 16 * 16;
    }

    std::vector<ConsoleLevel> GetConsoleLevels() const {
        std::vector<ConsoleLevel> levels;
        const int packedLevel = GetPackedLevel();
        uint32_t offset = 0;
        for (int level = 0; level < m_levels; ++level) {
            const int stored = std::min(level, packedLevel);
            int w = m_pitch / m_edge, h = GetBlocks(0).second;
            uint32_t start = 0;
            if (level != 0) {
                const auto get = [this, stored](int n) { return (std::max((1 << Length(n - 1)) >> stored, 1) + m_edge - 1) / m_edge; };
                w = get(m_width);
                h = get(m_height);
                start = offset;
            }
            w = RoundUp(w, kTile);
            h = RoundUp(h, kTile);
            const uint32_t size = (static_cast<uint32_t>(w * h * GetStoredSlices(level) * m_block) + kPage - 1) / kPage * kPage;
            const auto [x, y] = level >= packedLevel ? GetPackedPlace(level) : std::pair(0, 0);
            // A texture of up to 16 texels has its levels in the tile of the first one, and may have no second address.
            const bool isAlone = level != 0 && !(packedLevel == 0 && m_mipAddress == 0);
            for (int face = 0; face < m_faces; ++face) {
                levels.push_back({level, face, (isAlone ? m_mipAddress : m_address) + start + static_cast<uint32_t>(face) * size, w, h, x, y});
            }
            if (level != 0 && level < packedLevel) {
                offset += size * static_cast<uint32_t>(m_faces);
            }
        }
        return levels;
    }

    void Swap(Buffer& data) const {
        uint8_t* const p = data.Data();
        const size_t unit = m_endian == 1 ? 2 : 4;
        if (m_endian == 0) {
            return;
        }
        if (data.Size() % unit != 0) {
            throw Error("a texture has a size that is not right");
        }
        for (size_t i = 0; i < data.Size(); i += unit) {
            if (m_endian == 1) {
                std::swap(p[i], p[i + 1]);
            } else if (m_endian == 2) {
                std::swap(p[i], p[i + 3]);
                std::swap(p[i + 1], p[i + 2]);
            } else {
                std::swap(p[i], p[i + 2]);
                std::swap(p[i + 1], p[i + 3]);
            }
        }
    }

    /** The number of a block in the console's memory. `wide` and `high` are whole tiles. */
    size_t GetTiledPlace(size_t x, size_t y, size_t wide) const {
        const int log = Length(m_block) - 1;
        const size_t macro = ((x >> 5) + (y >> 5) * (wide >> 5)) << (log + 7);
        const size_t micro = ((x & 7) + ((y & 6) << 2)) << log;
        const size_t offset = macro + ((micro & ~size_t{15}) << 1) + (micro & 15) + ((y & 8) << (3 + log)) + ((y & 1) << 4);
        const size_t address = ((offset & ~size_t{511}) << 3) + ((offset & 448) << 2) + (offset & 63) + ((y & 16) << 7)
                             + (((((y & 8) >> 2) + (x >> 3)) & 3) << 6);
        return address >> log;
    }
    /** The same for a volume, whose tiles are 32 x 16 x 4 blocks. */
    size_t GetTiledPlace(size_t x, size_t y, size_t z, size_t wide, size_t high) const {
        const int log = Length(m_block) - 1;
        const size_t outer = (((z >> 2) * (high >> 4) + (y >> 4)) * (wide >> 5) + (x >> 5)) << 7;
        const size_t inner = (z & 3) << 5 | (y >> 1 & 3) << 3 | (x & 7);
        const size_t offset = (outer | inner) << log;
        const size_t bank = ((y >> 3) ^ (z >> 2)) & 1;
        const size_t pipe = (x >> 3 & 3) ^ bank << 1;
        const size_t address = (y & 1) << 4 | pipe << 6 | bank << 11 | (offset & 15) | (offset >> 4 & 1) << 5 | (offset >> 5 & 7) << 8
                             | offset >> 8 << 12;
        return address >> log;
    }

    void CopyLevel(const ConsoleLevel& level, const ConsoleMemory& memory, uint8_t* pOut) const {
        const size_t w = static_cast<size_t>(level.m_width), h = static_cast<size_t>(level.m_height);
        const size_t block = static_cast<size_t>(m_block);
        const size_t deep = static_cast<size_t>(GetStoredSlices(level.m_level));
        Buffer data(w * h * deep * block);
        std::memcpy(data.Data(), memory(level.m_address, data.Size()), data.Size());
        Swap(data);
        const auto [wide, high] = GetBlocks(level.m_level);
        const size_t slice = m_isVolume ? static_cast<size_t>(GetPackedSlice(level.m_level)) : 0;
        const size_t slices = m_isVolume ? static_cast<size_t>(GetLayers(level.m_level)) : 1;
        if (static_cast<size_t>(level.m_y + high) > h || static_cast<size_t>(level.m_x + wide) > w || slice + slices > deep) {
            throw Error("a level of a texture does not fit into its tile");
        }
        const size_t row = GetHostRow(level.m_level);
        for (size_t z = 0; z < slices; ++z) {
            for (size_t line = 0; line < static_cast<size_t>(high); ++line) {
                uint8_t* pRow = pOut + z * GetHostFaceSize(level.m_level) + line * row;
                for (size_t column = 0; column < static_cast<size_t>(wide); ++column, pRow += block) {
                    const size_t x = static_cast<size_t>(level.m_x) + column, y = static_cast<size_t>(level.m_y) + line;
                    const size_t place = !m_isTiled   ? ((slice + z) * h + y) * w + x
                                         : m_isVolume ? GetTiledPlace(x, y, slice + z, w, h)
                                                      : GetTiledPlace(x, y, w);
                    if ((place + 1) * block > data.Size()) {
                        throw Error("a texture is damaged");
                    }
                    std::memcpy(pRow, data.Data() + place * block, block);
                }
            }
        }
    }

    int m_endian;
    bool m_isTiled, m_isVolume, m_isPacked;
    int m_width, m_height, m_depth, m_levels, m_faces, m_pitch;
    uint32_t m_address, m_mipAddress;
    int m_edge, m_block;
};

}  // namespace

HostTexture ConvertTexture(const TextureWords& words, const ConsoleMemory& memory) {
    return Texture(words).Convert(memory);
}

}  // namespace installer
