/**
 * normalize.hpp — a vector of length 1 as the inline vector code of the original finds it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/math/dot_product.hpp"
#include "rage/math/refined_estimate.hpp"

namespace rage {

/** 0 for a vector without a length. The unused fourth lane keeps the estimate: the constants of the refinement are 0 there. */
template <typename Vector>
inline Vector NormalizeAsVectorUnit(const Vector& v) {
    const float squared = DotProduct3(v, v);
    const float scale = RefinedInverseRoot(squared);
    return { v.x * scale, v.y * scale, v.z * scale, v.w * EstimatedInverseRoot(squared) };
}

}  // namespace rage
