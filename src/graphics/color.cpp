/**
 * color.cpp — Native color packing.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "graphics/color.hpp"

#include <cstring>

/**
 * util_PackColorRGBA (util_F840) @ 0x8223F840 | size: 0x128
 *
 * Recovered from the exact pass5 instruction sequence, not the conflicting
 * pseudocode indexed at this address. The final rlwimi chain packs A, R, G, B
 * from most to least significant byte. fmuls followed by fctiwz truncates each
 * scaled channel; there is no half-unit rounding bias.
 */
extern "C" std::uint32_t* util_PackColorRGBA(std::uint32_t* outColor, const float* rgba) {
    const auto toChannel = [](float component) -> std::uint32_t {
        // NaN reaches fctiwz in the original. Its integer-indefinite result has
        // a zero low byte; handle it explicitly rather than using an undefined
        // native float-to-integer conversion. Negative values also saturate to 0.
        if (!(component > 0.0f)) {
            return 0;
        }
        if (component >= 1.0f) {
            return 255;
        }
        return static_cast<std::uint32_t>(component * 255.0f); // @ 0x82079BE0
    };

    // Preserve the original load order and consume all inputs before writing.
    const std::uint32_t alpha = toChannel(rgba[3]);
    const std::uint32_t blue = toChannel(rgba[2]);
    const std::uint32_t green = toChannel(rgba[1]);
    const std::uint32_t red = toChannel(rgba[0]);
    const std::uint32_t packedColor = (alpha << 24) | (red << 16) | (green << 8) | blue;

    // A byte copy preserves overlapping input/output without type-punning a
    // float object through a uint32_t lvalue. Guest byte order is a separate API.
    std::memcpy(outColor, &packedColor, sizeof(packedColor));
    return outColor;
}
