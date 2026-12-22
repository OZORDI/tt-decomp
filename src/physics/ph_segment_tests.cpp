/**
 * ph_segment_tests.cpp — segment, line and plane helpers used by the bounds.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_bound_layout.hpp"

/** @ 0x8223C858 | size: 0x60. Parameter in 0..1 of the point of start + t * delta nearest to the origin. */
float phSegment_NearestToOrigin(const phVec4* start, const phVec4* delta) {
    const float along = -phDot3(*delta, *start);
    if (along <= 0.0f) {
        return 0.0f;
    }
    const float lengthSq = phDot3(*delta, *delta);
    if (lengthSq <= along) {
        return 1.0f;
    }
    return along / lengthSq;
}
