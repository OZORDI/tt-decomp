/**
 * block_pictures.hpp — pictures compressed in blocks of 4 x 4 pixels, for devices that cannot read them
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. All Macs read BC1 to BC5, but many iPhones and iPads and the simulator do not.
 */
#pragma once

#include <cstddef>
#include <cstdint>

namespace metal {

enum class BlockFormat { None, Bc1, Bc2, Bc3, Bc4, Bc5 };

/** Bytes of a pixel after DecodeBlocks: red, green, blue and alpha; or only red; or red and green. */
uint32_t GetPixelSize(BlockFormat format);

/** One picture. sourcePitch: bytes of a row of blocks; pTarget has rows of width pixels without gaps. */
void DecodeBlocks(BlockFormat format, const uint8_t* pSource, size_t sourcePitch, uint32_t width, uint32_t height,
                  uint8_t* pTarget);

}  // namespace metal
