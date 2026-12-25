/**
 * ph_sphere_sweep.cpp — a moving sphere against the edges and corners of a
 * polygon. Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "ph_sphere_sweep.hpp"

/**
 * @ 0x823DA510 | size: 0x110
 *
 * Roots of x*x + b*x + c. Returns how many there are; a double root only fills
 * `outA`. Either pointer may be null, but `outB` needs `outA`.
 */
int phQuadratic_Solve(float b, float c, float* outA, float* outB) {
    const float discriminant = b * b - c * 4.0f;
    const float tolerance = phSelect(fabsf(b) - fabsf(c), fabsf(b), fabsf(c)) * 1e-6f;
    if (discriminant > tolerance) {
        const float root = sqrtf(discriminant);
        // Adds two numbers of the same sign, then gets the other root from c.
        const float a = ((b > 0.0f ? root : -root) + b) * -0.5f;
        if (outA != nullptr) {
            *outA = a;
        }
        if (outB != nullptr) {
            *outB = c / a;
        }
        return 2;
    }
    if (discriminant >= -tolerance) {
        if (outA != nullptr) {
            *outA = b * -0.5f;
        }
        return 1;
    }
    return 0;
}

/**
 * @ 0x8229D6D0 | size: 0x200
 *
 * Whether `normal` can be the contact normal of the edge between two faces: on
 * their side and, seen along the edge, between their normals or within
 * `tolerance` (a squared sine) of one of them. `matrix`, if given, first takes
 * the normal into the space of the faces.
 */
bool phEdge_IsNormalBetween(const phVec4* normal, const phVec4* normalA, const phVec4* normalB, const phMat44* matrix,
                            uint8_t reversed, float tolerance) {
    phVec4 n = *normal;
    if (matrix != nullptr) {
        n = {phDot3(matrix->row[0], *normal), phDot3(matrix->row[1], *normal), phDot3(matrix->row[2], *normal),
             normal->w};
    }
    const float side = phDot3(n, *normalB + *normalA);
    if (reversed ? side > 0.0f : side < 0.0f) {
        return false;
    }

    const phVec4 edge = phCross3(*normalA, *normalB);
    const float edgeSq = phDot3(edge, edge);
    if (edgeSq > 1e-6f) {
        const phVec4 direction = edge * (1.0f / sqrtf(edgeSq));
        n = phSubtractScaled(n, direction, phDot3(direction, n));
    }
    const phVec4 crossA = phCross3(n, *normalA);
    const phVec4 crossB = phCross3(n, *normalB);
    if (phDot3(crossA, crossB) <= 0.0f) {
        return true;
    }
    const float limit = phDot3(n, n) * tolerance;
    return phDot3(crossA, crossA) <= limit || phDot3(crossB, crossB) <= limit;
}

/**
 * @ 0x822B5B28 | size: 0xF8
 *
 * Whether the path enters the sphere around `vertex` ahead of the start, at a
 * point that lies outside the edge which leaves the vertex along `edge`.
 */
bool phVertex_IsFirstOnEdge(const phVec4* start, const phVec4* direction, float radiusSq, const phVec4* vertex,
                            const phVec4* edge) {
    const phVec4 toVertex = *vertex - *start;
    const float along = phDot3(*direction, toVertex);
    const phVec4 aside = phSubtractScaled(toVertex, *direction, along);
    const float halfChordSq = radiusSq - phDot3(aside, aside);
    if (!(halfChordSq > 0.0f)) {
        return false;
    }
    const float enter = along - sqrtf(halfChordSq);
    if (!(enter > 0.0f)) {
        return false;
    }
    const phVec4 contact = phAddScaled(*start, *direction, enter);
    return phDot3(*vertex - contact, *edge) > 0.0f;
}

/**
 * @ 0x822B63F8 | size: 0x1E8
 *
 * `direction` is the unit vector from `start` to `end`. `depth` is replaced if
 * the contact is deeper.
 */
bool phVertex_TestMovingSphere(const phVec4* start, const phVec4* direction, const phVec4* end, float radiusSq,
                               const phVec4* vertex, float* depth, phVec4* outPoint, phVec4* outNormal) {
    const phVec4 toVertex = *vertex - *start;
    const float along = phDot3(*direction, toVertex);
    if (!(along > 0.0f)) {
        return false;
    }
    const phVec4 aside = phSubtractScaled(toVertex, *direction, along);
    const float asideSq = phDot3(aside, aside);
    if (!(asideSq < radiusSq)) {
        return false;
    }
    const float halfChordSq = radiusSq - asideSq;
    float remaining = halfChordSq > 1e-6f ? sqrtf(halfChordSq) : 0.0f;

    const phVec4 toEnd = *end - *vertex;
    const float endSq = phDot3(toEnd, toEnd);
    const float pastSq = endSq - asideSq;  // distance along the path between the vertex and the end
    if (phDot3(toEnd, *direction) > 0.0f) {
        if (pastSq > 1e-6f) {
            remaining = sqrtf(pastSq) + remaining;
        }
    } else {
        if (endSq > radiusSq) {
            return false;
        }
        if (pastSq > 1e-6f) {
            remaining = remaining - sqrtf(pastSq);
        }
    }
    if (!(remaining > *depth)) {
        return false;
    }
    *outPoint = *vertex;
    *depth = remaining;
    *outNormal = phNormalize3(phSubtractScaled(*end, *direction, remaining) - *vertex);
    return true;
}


/**
 * The path against the cylinder around an edge. On a hit within the edge this
 * writes the point and the normal, and gives the depth in `outDepth`.
 */
static bool SweepEdgeSide(const phVec4* start, const phVec4* travel, const phVec4* edgeStart,
                               const phVec4* edgeDelta, float radius, float travelLength, float depth, float* outDepth,
                               phVec4* outPoint, phVec4* outNormal) {
    const float edgeSq = phDot3(*edgeDelta, *edgeDelta);
    if (!(edgeSq > 0.0f)) {
        return false;
    }
    const float slant = phDot3(*edgeDelta, *travel);
    const float divisor = edgeSq * travelLength * travelLength - slant * slant;
    if (!(fabsf(divisor) > 1e-6f)) {
        return false;  // parallel
    }
    const phVec4 toEdge = *edgeStart - *start;
    const float edgeDot = phDot3(*edgeDelta, toEdge);
    const float travelDot = phDot3(*travel, toEdge);
    const float inverse = 1.0f / divisor;
    float a = 0.0f;
    float b = 0.0f;
    const int roots = phQuadratic_Solve(
        (edgeDot * slant - travelDot * edgeSq) * 2.0f * inverse,
        ((phDot3(toEdge, toEdge) - radius * radius) * edgeSq - edgeDot * edgeDot) * inverse, &a, &b);
    if (roots <= 0) {
        return false;
    }
    float t = a;  // the first one that is not negative
    if (roots == 2) {
        if (a >= 0.0f) {
            if (b >= 0.0f) {
                t = phSelect(a - b, b, a);
            }
        } else {
            t = phSelect(a - b, a, b);
        }
    }
    if (!(t >= 0.0f && t <= 1.0f)) {
        return false;
    }
    const float remaining = (1.0f - t) * travelLength;
    if (!(remaining > depth)) {
        return false;
    }
    const phVec4 center = phAddScaled(*start, *travel, t);
    const float along = -(phDot3(*edgeDelta, *edgeStart - center) / edgeSq);
    if (!(along >= 0.0f && along <= 1.0f)) {
        return false;
    }
    *outPoint = phAddScaled(*edgeStart, *edgeDelta, along);
    *outNormal = phNormalize3(center - *outPoint);
    *outDepth = remaining;
    return true;
}

/** The two ends of an edge, for a path that misses its side. */
static bool SweepEdgeEnds(const phVec4* start, const phVec4* travel, const phVec4* end, const phVec4* edgeStart,
                          const phVec4* edgeDelta, float radius, float travelLength, float* depth, phVec4* outPoint,
                          phVec4* outNormal) {
    const phVec4 direction = phDivide3(*travel, travelLength);
    const float radiusSq = radius * radius;
    if (phVertex_IsFirstOnEdge(start, &direction, radiusSq, edgeStart, edgeDelta)) {
        return phVertex_TestMovingSphere(start, &direction, end, radiusSq, edgeStart, depth, outPoint, outNormal);
    }
    const phVec4 edgeEnd = *edgeStart + *edgeDelta;
    const phVec4 backwards = -*edgeDelta;
    if (phVertex_IsFirstOnEdge(start, &direction, radiusSq, &edgeEnd, &backwards)) {
        return phVertex_TestMovingSphere(start, &direction, end, radiusSq, &edgeEnd, depth, outPoint, outNormal);
    }
    return false;
}

/**
 * @ 0x822B6000 | size: 0x3F8
 *
 * An edge between two faces. A contact on its side counts if the sphere moves
 * against both faces, or if the contact normal lies between theirs.
 */
bool phEdge_TestMovingSphere(const phVec4* start, const phVec4* travel, const phVec4* end, const phVec4* edgeStart,
                             const phVec4* edgeDelta, float radius, float travelLength, const phVec4* normalA,
                             const phVec4* normalB, float* depth, phVec4* outPoint, phVec4* outNormal) {
    if (!(travelLength > 1e-4f)) {
        return false;
    }
    float remaining;
    if (!SweepEdgeSide(start, travel, edgeStart, edgeDelta, radius, travelLength, *depth, &remaining, outPoint,
                      outNormal)) {
        return SweepEdgeEnds(start, travel, end, edgeStart, edgeDelta, radius, travelLength, depth, outPoint,
                             outNormal);
    }
    if (!(phDot3(*travel, *normalA + *normalB) < 0.0f) &&
        !phEdge_IsNormalBetween(outNormal, normalA, normalB, nullptr, 0, 0.003f)) {
        return false;
    }
    *depth = remaining;
    return true;
}

/**
 * @ 0x822B5C20 | size: 0x3E0
 *
 * The same for an edge with one face, whose normal is `normal`. The callers
 * pass 0 as the ninth argument, which is not used.
 */
bool phOpenEdge_TestMovingSphere(const phVec4* start, const phVec4* travel, const phVec4* end, const phVec4* edgeStart,
                                 const phVec4* edgeDelta, float radius, float travelLength, const phVec4* normal,
                                 float unused, float* depth, phVec4* outPoint, phVec4* outNormal) {
    (void)unused;
    if (!(travelLength > 1e-4f)) {
        return false;
    }
    float remaining;
    if (!SweepEdgeSide(start, travel, edgeStart, edgeDelta, radius, travelLength, *depth, &remaining, outPoint,
                      outNormal)) {
        return SweepEdgeEnds(start, travel, end, edgeStart, edgeDelta, radius, travelLength, depth, outPoint,
                             outNormal);
    }
    if (!(phDot3(*outNormal, *normal) > 0.0f) && !(phDot3(*travel, *normal) < 0.0f)) {
        return false;
    }
    *depth = remaining;
    return true;
}
