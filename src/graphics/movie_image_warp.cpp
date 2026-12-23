/**
 * movie_image_warp.cpp — draws a decoded movie image moved, scaled or turned
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of the movie decoder library, which is linked in without names; those here are ours. An image has a plane of
 * brightness and two of colour, each half as wide and high. A pixel (x, y) of the target is that of the source at
 *   (a x + b y + tx,  d x + e y + ty)
 * times a factor for the brightness of all of it.
 */
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace {

/** The fields of the decoder that are used here. */
struct MovieWarp {
    uint8_t  m_unk0000[0x10];      // +0x0000
    int32_t  m_sourceWidth;        // +0x0010  also from one line to the next
    uint8_t  m_unk0014[0x3B98];    // +0x0014
    int32_t  m_sourceHeight;       // +0x3BAC
    int32_t  m_targetWidth;        // +0x3BB0
    int32_t  m_targetHeight;       // +0x3BB4
    uint32_t m_unk3BB8;            // +0x3BB8
    uint32_t m_pSource[3];         // +0x3BBC  brightness, colour, colour
    uint32_t m_pTarget[3];         // +0x3BC8
};
static_assert(offsetof(MovieWarp, m_sourceHeight) == 0x3BAC, "MovieWarp");
static_assert(offsetof(MovieWarp, m_pTarget) == 0x3BC8, "MovieWarp");

enum Result : int32_t { kOk = 0, kInvalidArgument = 7 };

template <class T>
T* Pointer(uint32_t address) {
    return reinterpret_cast<T*>(static_cast<uintptr_t>(address));
}

/**
 * The value between a pixel, the next one and the one below, with positions that have `shift` bits behind the point,
 * times factor / 256.
 */
uint8_t Sample(const uint8_t* plane, int width, int x, int y, int shift, int factor) {
    const int one = 1 << shift;
    const int fractionX = x & (one - 1);
    const int fractionY = y & (one - 1);
    const uint8_t* pixel = plane + (y >> shift) * width + (x >> shift);
    const int sum = pixel[0] * (one - fractionY - fractionX) + pixel[width] * fractionY + pixel[1] * fractionX;
    return static_cast<uint8_t>(((sum * factor) >> 8) >> shift);
}

}  // namespace

// Faster ones for special cases, written with vector instructions. TODO: not decompiled.
int32_t MovieWarp_DrawMoved(void* decoder, double tx, double ty);                                       // @ 0x824FF7D0
int32_t MovieWarp_DrawMovedFaded(void* decoder, double tx, double ty, double factor);                   // @ 0x82500568
int32_t MovieWarp_DrawScaled(void* decoder, double scale, double tx, double ty);                        // @ 0x82502130
int32_t MovieWarp_DrawScaledFaded(void* decoder, double scale, double tx, double ty, double factor);    // @ 0x825035F0
int32_t MovieWarp_DrawStretched(void* decoder, double a, double tx, double e, double ty);               // @ 0x82504A68
int32_t MovieWarp_DrawStretchedFaded(void* decoder, double a, double tx, double e, double ty,           // @ 0x82505E80
                                     double factor);

/**
 * MovieWarp_DrawAny @ 0x82507BD0 | size: 0x4C8 (was phBoundCapsule_7BD0)
 *
 * For any transform. The colours come from every second pixel of every second line. A pixel outside the source is
 * left out, not skipped: the next one is written in its place.
 */
int32_t MovieWarp_DrawAny(void* decoder, double a, double b, double tx, double d, double e, double ty,
                          double factor) {
    const MovieWarp* warp = static_cast<const MovieWarp*>(decoder);
    if (warp == nullptr) {
        return kInvalidArgument;
    }

    const uint8_t* const sourceY = Pointer<const uint8_t>(warp->m_pSource[0]);
    const uint8_t* const sourceU = Pointer<const uint8_t>(warp->m_pSource[1]);
    const uint8_t* const sourceV = Pointer<const uint8_t>(warp->m_pSource[2]);
    uint8_t* targetY = Pointer<uint8_t>(warp->m_pTarget[0]);
    uint8_t* targetU = Pointer<uint8_t>(warp->m_pTarget[1]);
    uint8_t* targetV = Pointer<uint8_t>(warp->m_pTarget[2]);
    const int width = warp->m_sourceWidth;
    const int colourWidth = width / 2;

    // The more the image is enlarged, the more bits are used behind the point.
    const double scaleX = sqrt(a * a + b * b);
    const double scaleY = sqrt(d * d + e * e);
    const double scale = scaleX < scaleY ? scaleX : scaleY;
    const int shift = scale < 0.25 ? 9 : scale < 0.5 ? 8 : 7;
    const double one = 1 << shift;

    int factor256 = static_cast<int32_t>(factor * 256.0 + 0.5);
    factor256 = factor256 <= 0 ? 0 : factor256 > 256 ? 256 : factor256;

    const int endX = width << shift;
    const int endY = warp->m_sourceHeight << shift;
    const int stepXx = static_cast<int32_t>(one * a);
    const int stepXy = static_cast<int32_t>(one * b);
    const int stepYx = static_cast<int32_t>(one * d);
    const int stepYy = static_cast<int32_t>(one * e);
    int lineX = static_cast<int32_t>(one * tx) - stepXx;
    int lineY = static_cast<int32_t>(one * ty) - stepYx;

    // An odd height gets one line more than it has.
    for (int row = 0; row < warp->m_targetHeight || (row & 1) != 0; row++) {
        bool hasColour = (row & 1) == 0;
        int x = lineX;
        int y = lineY;
        for (int column = 0; column < warp->m_targetWidth; column++) {
            x += stepXx;
            y += stepYx;
            if (x < 0 || x >= endX || y < 0 || y >= endY) {
                continue;
            }
            *targetY++ = Sample(sourceY, width, x, y, shift, factor256);
            if ((row & 1) != 0) {
                continue;
            }
            if (hasColour) {
                // Half the position with the same number of bits.
                *targetU++ = Sample(sourceU, colourWidth, x >> 1, y >> 1, shift, factor256);
                *targetV++ = Sample(sourceV, colourWidth, x >> 1, y >> 1, shift, factor256);
            }
            hasColour = !hasColour;
        }
        lineX += stepXy;
        lineY += stepYy;
    }
    return kOk;
}

/**
 * MovieWarp_Draw @ 0x82508098 | size: 0x1A0 (was phBoundOTGrid::SetupCollisionGrid)
 * Selects the function for a transform. Returns 0, or 7 if a pointer is null.
 */
int32_t MovieWarp_Draw(void* decoder, const uint8_t* sourceY, const uint8_t* sourceU, const uint8_t* sourceV,
                       uint8_t* targetY, uint8_t* targetU, uint8_t* targetV, double a, double b, double tx, double d,
                       double e, double ty, double factor) {
    if (decoder == nullptr || sourceY == nullptr || sourceU == nullptr || sourceV == nullptr || targetY == nullptr ||
        targetU == nullptr || targetV == nullptr) {
        return kInvalidArgument;
    }
    MovieWarp* warp = static_cast<MovieWarp*>(decoder);
    const void* const planes[6] = {sourceY, sourceU, sourceV, targetY, targetU, targetV};
    for (int i = 0; i < 3; i++) {
        warp->m_pSource[i] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(planes[i]));
        warp->m_pTarget[i] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(planes[i + 3]));
    }

    const bool isFaded = factor != 1.0;
    if (b != 0.0 || d != 0.0) {
        MovieWarp_DrawAny(decoder, a, b, tx, d, e, ty, factor);
    } else if (a != e) {
        if (isFaded) {
            MovieWarp_DrawStretchedFaded(decoder, a, tx, e, ty, factor);
        } else {
            MovieWarp_DrawStretched(decoder, a, tx, e, ty);
        }
    } else if (a != 1.0) {
        if (isFaded) {
            MovieWarp_DrawScaledFaded(decoder, a, tx, ty, factor);
        } else {
            MovieWarp_DrawScaled(decoder, a, tx, ty);
        }
    } else if (isFaded) {
        MovieWarp_DrawMovedFaded(decoder, tx, ty, factor);
    } else {
        MovieWarp_DrawMoved(decoder, tx, ty);
    }
    return kOk;
}
