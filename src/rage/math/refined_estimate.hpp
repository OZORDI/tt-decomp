/**
 * refined_estimate.hpp — reciprocal and square root as the inline vector code of the original finds them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The vector unit only estimates 1 / x (vrefp) and 1 / sqrt(x) (vrsqrtefp). The original improves the estimate
 * by one step of Newton's method (vnmsubfp, vmaddfp). The step also decides what comes out for unusual values:
 * where the plain division gives infinity or 0, it gives NaN.
 */
#pragma once

#include <cmath>

namespace rage {

/** 1 / x. NaN for 0 and for infinity. */
inline float RefinedReciprocal(float x) {
    const float estimate = 1.0f / x;
    return estimate + estimate * (1.0f - estimate * x);
}

/** 1 / sqrt(squared). 0 for 0, NaN for infinity. */
inline float RefinedInverseRoot(float squared) {
    if (squared == 0.0f) {
        return 0.0f;
    }
    const float estimate = 1.0f / std::sqrt(squared);
    return estimate + estimate * 0.5f * (1.0f - squared * (estimate * estimate));
}

/** The length of a vector from its square. NaN if the square is infinite. */
inline float RefinedLength(float squared) {
    return squared * RefinedInverseRoot(squared);
}

}  // namespace rage
