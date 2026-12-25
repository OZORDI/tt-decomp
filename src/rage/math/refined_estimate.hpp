/**
 * refined_estimate.hpp — reciprocal and square root as the inline vector code of the original finds them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The vector unit only estimates 1 / x (vrefp) and 1 / sqrt(x) (vrsqrtefp). The original improves the estimate
 * by one step of Newton's method (vnmsubfp, vmaddfp), whose products are not rounded before they are added. The step
 * also decides what comes out for unusual values: where the plain division gives infinity or 0, it gives NaN.
 */
#pragma once

#include <math.h>

#include "rage/math/dot_product.hpp"
#include "rage/math/rounded_product.hpp"

namespace rage {

/** 1 / x. NaN for 0 and for infinity. */
inline float RefinedReciprocal(float x) {
    const float estimate = 1.0f / x;
    const float error = -fmaf(estimate, x, -1.0f);
    return fmaf(estimate, error, estimate);
}

/** What the step leaves in the fourth lane, where the original's constant is 0 instead of 1: only the rounding error. */
inline float RefinedReciprocalFourthLane(float x) {
    const float estimate = 1.0f / x;
    const float error = -(estimate * x);
    return fmaf(estimate, error, estimate);
}

/** 1 / sqrt(squared) without the refinement, rounded once. The console's own has fewer correct bits. 0 for 0. */
inline float EstimatedInverseRoot(float squared) {
    return squared == 0.0f ? 0.0f : static_cast<float>(1.0 / sqrt(static_cast<double>(squared)));
}

/** 1 / sqrt(squared). 0 for 0, NaN for infinity. */
inline float RefinedInverseRoot(float squared) {
    const float estimate = EstimatedInverseRoot(squared);
    const float error = -fmaf(squared, estimate * estimate, -1.0f);
    return fmaf(error, 0.5f * estimate, estimate);
}

/** The same in the fourth lane, where the original's constants 1 and 0.5 are 0: the plain estimate, NaN for infinity. */
inline float RefinedInverseRootFourthLane(float squared) {
    const float estimate = EstimatedInverseRoot(squared);
    const float error = -(squared * (estimate * estimate));
    return fmaf(error, 0.0f, estimate);
}

/** v / length(v). A vector without length stays as it is. */
template <typename Vector>
inline Vector RefinedNormalized(const Vector& v) {
    const float squared = DotProduct3(v, v);
    const float scale = RefinedInverseRoot(squared);
    return {v.x * scale, v.y * scale, v.z * scale, v.w * RefinedInverseRootFourthLane(squared)};
}

/** The length of a vector from its square. NaN if the square is infinite. */
inline float RefinedLength(float squared) {
    return RoundedProduct(squared, RefinedInverseRoot(squared));
}

}  // namespace rage
