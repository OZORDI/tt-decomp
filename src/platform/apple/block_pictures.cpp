/**
 * block_pictures.cpp — pictures compressed in blocks of 4 x 4 pixels, for devices that cannot read them
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/block_pictures.hpp"

#include <algorithm>
#include <cstring>

namespace metal {

namespace {

constexpr uint32_t kEdge = 4;
constexpr uint32_t kBlockPixels = kEdge * kEdge;

struct Color {
    uint8_t m_parts[4];
};

/** 5, 6 and 5 bits. */
Color ToColor(uint32_t packed) {
    const uint32_t red = packed >> 11 & 0x1F;
    const uint32_t green = packed >> 5 & 0x3F;
    const uint32_t blue = packed & 0x1F;
    return {{static_cast<uint8_t>(red << 3 | red >> 2), static_cast<uint8_t>(green << 2 | green >> 4),
             static_cast<uint8_t>(blue << 3 | blue >> 2), 0xFF}};
}

/** canBeClear: BC1 has blocks with three colours and pixels that cannot be seen. */
void DecodeColors(const uint8_t* pBlock, bool canBeClear, Color (&pixels)[kBlockPixels]) {
    const uint32_t first = pBlock[0] | pBlock[1] << 8;
    const uint32_t second = pBlock[2] | pBlock[3] << 8;
    Color colors[4] = {ToColor(first), ToColor(second), {}, {}};
    const bool hasFour = first > second || !canBeClear;
    for (int part = 0; part < 3; ++part) {
        const int a = colors[0].m_parts[part];
        const int b = colors[1].m_parts[part];
        colors[2].m_parts[part] = static_cast<uint8_t>(hasFour ? (2 * a + b) / 3 : (a + b) / 2);
        colors[3].m_parts[part] = static_cast<uint8_t>(hasFour ? (a + 2 * b) / 3 : 0);
    }
    colors[2].m_parts[3] = 0xFF;
    colors[3].m_parts[3] = hasFour ? 0xFF : 0;
    uint32_t indices;
    std::memcpy(&indices, pBlock + 4, sizeof(indices));
    for (uint32_t i = 0; i < kBlockPixels; ++i) {
        pixels[i] = colors[indices >> (2 * i) & 3];
    }
}

/** 8 bytes with one number for each pixel, as the alpha of BC3 and each part of BC4 and BC5. */
void DecodeNumbers(const uint8_t* pBlock, uint8_t (&numbers)[kBlockPixels]) {
    const int first = pBlock[0];
    const int second = pBlock[1];
    uint8_t steps[8] = {pBlock[0], pBlock[1], 0, 0, 0, 0, 0, 0xFF};
    const int count = first > second ? 7 : 5;
    for (int i = 1; i < count; ++i) {
        steps[i + 1] = static_cast<uint8_t>(((count - i) * first + i * second) / count);
    }
    uint64_t indices = 0;
    std::memcpy(&indices, pBlock + 2, 6);
    for (uint32_t i = 0; i < kBlockPixels; ++i) {
        numbers[i] = steps[indices >> (3 * i) & 7];
    }
}

/** The pixels of a block, one after the other, in the layout of the target. */
void DecodeBlock(BlockFormat format, const uint8_t* pBlock, uint8_t* pPixels) {
    uint8_t numbers[kBlockPixels];
    if (format == BlockFormat::Bc4 || format == BlockFormat::Bc5) {
        const uint32_t size = GetPixelSize(format);
        for (uint32_t part = 0; part < size; ++part) {
            DecodeNumbers(pBlock + part * 8, numbers);
            for (uint32_t i = 0; i < kBlockPixels; ++i) {
                pPixels[i * size + part] = numbers[i];
            }
        }
        return;
    }
    Color colors[kBlockPixels];
    DecodeColors(pBlock + (format == BlockFormat::Bc1 ? 0 : 8), format == BlockFormat::Bc1, colors);
    if (format == BlockFormat::Bc2) {
        for (uint32_t i = 0; i < kBlockPixels; ++i) {
            colors[i].m_parts[3] = static_cast<uint8_t>((pBlock[i / 2] >> (i % 2 * 4) & 0xF) * 0x11);
        }
    } else if (format == BlockFormat::Bc3) {
        DecodeNumbers(pBlock, numbers);
        for (uint32_t i = 0; i < kBlockPixels; ++i) {
            colors[i].m_parts[3] = numbers[i];
        }
    }
    std::memcpy(pPixels, colors, sizeof(colors));
}

}  // namespace

uint32_t GetPixelSize(BlockFormat format) {
    return format == BlockFormat::Bc4 ? 1 : format == BlockFormat::Bc5 ? 2 : 4;
}

void DecodeBlocks(BlockFormat format, const uint8_t* pSource, size_t sourcePitch, uint32_t width, uint32_t height,
                  uint8_t* pTarget) {
    const uint32_t blockSize = format == BlockFormat::Bc1 || format == BlockFormat::Bc4 ? 8 : 16;
    const size_t pixelSize = GetPixelSize(format);
    uint8_t pixels[kBlockPixels * 4];
    for (uint32_t y = 0; y < height; y += kEdge) {
        for (uint32_t x = 0; x < width; x += kEdge) {
            DecodeBlock(format, pSource + y / kEdge * sourcePitch + x / kEdge * blockSize, pixels);
            const size_t columns = std::min(kEdge, width - x);
            const uint32_t rows = std::min(kEdge, height - y);
            for (uint32_t row = 0; row < rows; ++row) {
                std::memcpy(pTarget + ((y + row) * static_cast<size_t>(width) + x) * pixelSize,
                            pixels + row * kEdge * pixelSize, columns * pixelSize);
            }
        }
    }
}

}  // namespace metal

#endif  // TT_PLATFORM_APPLE
