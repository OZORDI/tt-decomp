/**
 * color.cpp — Native color packing.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "graphics/color.hpp"

#include <cstring>

namespace {

std::uint32_t ToChannel(float component) {
    // NaN reaches fctiwz in the original. Its integer-indefinite result has
    // a zero low byte; handle it explicitly rather than using an undefined
    // native float-to-integer conversion. Negative values also saturate to 0.
    if (!(component > 0.0f)) {
        return 0;
    }
    if (component >= 1.0f) {
        return 255;
    }
    return static_cast<std::uint32_t>(component * 255.0f);    // @ 0x82079BE0
}

}  // namespace

/** util_PackColorRGB @ 0x8223F758 | size: 0xE8 */
extern "C" std::uint32_t* util_PackColorRGB(std::uint32_t* outColor, const float* rgb) {
    const std::uint32_t packedColor =
        0xFF000000u | ToChannel(rgb[0]) << 16 | ToChannel(rgb[1]) << 8 | ToChannel(rgb[2]);
    std::memcpy(outColor, &packedColor, sizeof(packedColor));
    return outColor;
}

/**
 * util_PackColorRGBA (util_F840) @ 0x8223F840 | size: 0x128
 *
 * Recovered from the exact pass5 instruction sequence, not the conflicting
 * pseudocode indexed at this address. The final rlwimi chain packs A, R, G, B
 * from most to least significant byte. fmuls followed by fctiwz truncates each
 * scaled channel; there is no half-unit rounding bias.
 */
extern "C" std::uint32_t* util_PackColorRGBA(std::uint32_t* outColor, const float* rgba) {
    // Preserve the original load order and consume all inputs before writing.
    const std::uint32_t alpha = ToChannel(rgba[3]);
    const std::uint32_t blue = ToChannel(rgba[2]);
    const std::uint32_t green = ToChannel(rgba[1]);
    const std::uint32_t red = ToChannel(rgba[0]);
    const std::uint32_t packedColor = (alpha << 24) | (red << 16) | (green << 8) | blue;

    // A byte copy preserves overlapping input/output without type-punning a
    // float object through a uint32_t lvalue. Guest byte order is a separate API.
    std::memcpy(outColor, &packedColor, sizeof(packedColor));
    return outColor;
}
