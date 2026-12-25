/**
 * dot_product.hpp — dot products as the vector unit forms them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * vmsum3fp and vmsum4fp round once, after the products have been added. Separate float operations round every step,
 * which shows where the result goes on into acos or where the vector is very short. A product of two floats is exact
 * as a double.
 */
#pragma once

namespace rage {

/** x, y and z of two vectors (vmsum3fp). */
template <typename VectorA, typename VectorB>
inline float DotProduct3(const VectorA& a, const VectorB& b) {
    return static_cast<float>(static_cast<double>(a.x) * b.x + static_cast<double>(a.y) * b.y +
                              static_cast<double>(a.z) * b.z);
}

/** All four lanes (vmsum4fp). */
template <typename VectorA, typename VectorB>
inline float DotProduct4(const VectorA& a, const VectorB& b) {
    return static_cast<float>(static_cast<double>(a.x) * b.x + static_cast<double>(a.y) * b.y +
                              static_cast<double>(a.z) * b.z + static_cast<double>(a.w) * b.w);
}

}  // namespace rage
