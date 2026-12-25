/**
 * cross_product.hpp — the cross product as the vector unit forms it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The original multiplies the turned lanes (vmulfp128) and takes the second product off without rounding it
 * (vnmsubfp). The fourth lane is therefore the error of the first product, not always 0. Two equal products give -0, as
 * vnmsubfp changes the sign of its result last.
 */
#pragma once

#include <math.h>

namespace rage {

template <typename Vector>
inline Vector CrossProduct(const Vector& a, const Vector& b) {
    return { -fmaf(a.z, b.y, -(a.y * b.z)), -fmaf(a.x, b.z, -(a.z * b.x)), -fmaf(a.y, b.x, -(a.x * b.y)),
             -fmaf(a.w, b.w, -(a.w * b.w)) };
}

}  // namespace rage
