/**
 * scaled_sum.hpp — a vector plus or minus a scaled vector, rounded once
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The vector operators of the original round each product by itself: base + v * s is vmulfp, then vaddfp. Where its code
 * has vmaddfp or vnmsubfp instead, the programmers called something that does both at once. The names of this pair are
 * ours; the original's are not known. For plain floats there is no such difference, the compiler joins those itself.
 *
 * For all vector types with x, y, z and w. The third argument is one factor for all lanes or a vector with one for each.
 * A difference of two products, as in a cross product, is SubtractScaled with the first product as `base`.
 */
#pragma once

#include <math.h>

namespace rage {

/** base + v * s (vmaddfp). */
template <typename Vector>
inline Vector AddScaled(const Vector& base, const Vector& v, float s) {
    return {fmaf(v.x, s, base.x), fmaf(v.y, s, base.y), fmaf(v.z, s, base.z), fmaf(v.w, s, base.w)};
}

template <typename Vector>
inline Vector AddScaled(const Vector& base, const Vector& v, const Vector& s) {
    return {fmaf(v.x, s.x, base.x), fmaf(v.y, s.y, base.y), fmaf(v.z, s.z, base.z), fmaf(v.w, s.w, base.w)};
}

/** base - v * s (vnmsubfp). The outer minus belongs to it: where both are equal the instruction gives -0, not 0. */
template <typename Vector>
inline Vector SubtractScaled(const Vector& base, const Vector& v, float s) {
    return {-fmaf(v.x, s, -base.x), -fmaf(v.y, s, -base.y), -fmaf(v.z, s, -base.z), -fmaf(v.w, s, -base.w)};
}

template <typename Vector>
inline Vector SubtractScaled(const Vector& base, const Vector& v, const Vector& s) {
    return {-fmaf(v.x, s.x, -base.x), -fmaf(v.y, s.y, -base.y), -fmaf(v.z, s.z, -base.z), -fmaf(v.w, s.w, -base.w)};
}

}  // namespace rage
