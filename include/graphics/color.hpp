/**
 * color.hpp — Float-color conversion at the native graphics boundary.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/**
 * util_PackColorRGBA @ 0x8223F840 | size: 0x128
 *
 * Convert four RGBA floats to a native uint32_t with numeric value 0xAARRGGBB.
 * Channels are saturated and truncated, not rounded to the nearest integer.
 * The original routine leaves the output pointer in r3; callers use that return.
 *
 * Preconditions: rgba points to four readable floats; outColor points to four
 * writable bytes. The input is consumed before the output is written, including
 * when the two buffers overlap. This host interface does not translate guest
 * addresses or serialize the result in Xbox 360 big-endian byte order.
 *
 * The existing semantic symbol is retained to avoid a second implementation.
 */
extern "C" std::uint32_t* util_PackColorRGBA(std::uint32_t* outColor, const float* rgba);

/** The same for three floats, with alpha 255. @ 0x8223F758 */
extern "C" std::uint32_t* util_PackColorRGB(std::uint32_t* outColor, const float* rgb);
