/**
 * ph_segment_tests.cpp — segment, line and plane helpers used by the bounds.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_segment_tests.hpp"

#include <cmath>

static const phVec4 kHalves = {0.5f, 0.5f, 0.5f, 0.0f};  // @ 0x825CB7D0
static const float kTinySq = 1e-12f;                    // @ 0x82079C58
static const float kTiny = 1e-6f;                       // @ 0x82079B10
static const float kParallelLimit = 7.62939453e-06f;    // 2^-17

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

/** 1 / sqrt(lengthSq), or 0 for a vector without length. */
static float InverseLength(float lengthSq) {
    return lengthSq == 0.0f ? 0.0f : 1.0f / sqrtf(lengthSq);
}

/**
 * @ 0x8223C460 | size: 0x158
 *
 * Distance of the origin from a line. `outNormal` (may be null) gets the unit
 * vector from the line to the origin; if the line passes through the origin,
 * the one from `point`, or the x axis if that is the origin too.
 */
float phLine_DistanceToOrigin(const phVec4* point, const phVec4* direction, phVec4* outNormal) {
    phVec4 normal = phCross3(phCross3(*point, *direction), *direction);
    float lengthSq = phDot3(normal, normal);
    if (lengthSq > kTinySq) {
        normal = normal * InverseLength(lengthSq);
    } else {
        normal = -*point;
        lengthSq = phDot3(normal, normal);
        if (lengthSq > kTinySq) {
            normal = normal * InverseLength(lengthSq);
        } else {
            normal = {1.0f, 0.0f, 0.0f, 0.0f};
        }
    }
    if (outNormal != nullptr) {
        *outNormal = normal;
    }
    return -phDot3(normal, *point);
}

/**
 * @ 0x8223C5B8 | size: 0x2A0
 *
 * Distance between two lines. `outNormal` (may be null) gets the unit vector
 * from line B to line A. Lines count as parallel when the squared sine of their
 * angle is below `parallelTolerance`.
 */
float phLines_Distance(const phVec4* pointA, const phVec4* directionA, const phVec4* pointB, const phVec4* directionB,
                       phVec4* outNormal, float parallelTolerance) {
    const phVec4 cross = phCross3(*directionB, *directionA);
    const float crossSq = phDot3(cross, cross);
    const float lengthSqA = phDot3(*directionA, *directionA);
    if (crossSq < phDot3(*directionB, *directionB) * lengthSqA * parallelTolerance) {
        const phVec4 between = *pointB - *pointA;
        // Without `outNormal` the original uses an uninitialised vector here.
        phVec4 normal = phNormalize3(phCross3(phCross3(between, *directionB), *directionB));
        if (outNormal != nullptr) {
            *outNormal = normal;
        }
        return -phDot3(normal, between);
    }
    if (crossSq > 0.0f) {
        phVec4 normal = phDivide3(cross, sqrtf(crossSq));
        float distance = phDot3(normal, *pointA - *pointB);
        if (distance < 0.0f) {
            normal = phScale3(normal, -1.0f);
            distance = -distance;
        }
        if (outNormal != nullptr) {
            *outNormal = normal;
        }
        return distance;
    }
    if (lengthSqA <= 0.0f) {
        const phVec4 between = *pointB - *pointA;
        return phLine_DistanceToOrigin(&between, directionB, outNormal);
    }
    const phVec4 between = *pointA - *pointB;
    const float distance = phLine_DistanceToOrigin(&between, directionA, outNormal);
    if (outNormal != nullptr) {
        *outNormal = -*outNormal;
    }
    return distance;
}

/** The four places where the ends of one of two segments A and B can be the nearest points. */
enum SegmentEnd { START_OF_A, END_OF_A, START_OF_B, END_OF_B };

/**
 * Picks the end that is nearest to the other segment. `bAtStart` and `bAtEnd`
 * are the points of B nearest to the ends of A, `distance` is the distance of
 * each end from the line of the other segment. An end of A whose nearest point
 * is an end of B cannot win against that end of B.
 */
static SegmentEnd PickNearestEnd(float bAtStart, float bAtEnd, const float* distance) {
    const bool startFacesB = bAtStart != 0.0f && bAtStart != 1.0f;
    const bool endFacesB = bAtEnd != 0.0f && bAtEnd != 1.0f;
    if (startFacesB && endFacesB) {
        return distance[START_OF_A] < distance[END_OF_A] ? START_OF_A : END_OF_A;
    }
    if (startFacesB || endFacesB) {
        const SegmentEnd endOfA = startFacesB ? START_OF_A : END_OF_A;
        const SegmentEnd endOfB = (startFacesB ? bAtEnd : bAtStart) == 0.0f ? START_OF_B : END_OF_B;
        return distance[endOfB] < distance[endOfA] ? endOfB : endOfA;
    }
    if (bAtStart == bAtEnd) {
        return bAtStart == 0.0f ? START_OF_B : END_OF_B;
    }
    return distance[START_OF_B] < distance[END_OF_B] ? START_OF_B : END_OF_B;
}

/**
 * @ 0x8223C8B8 | size: 0x4B8
 *
 * Nearest points of two segments. Returns true if they lie inside both; then
 * they are the nearest points of the lines as well.
 */
bool phSegments_Nearest(const phVec4* startA, const phVec4* deltaA, const phVec4* startB, const phVec4* deltaB,
                        float* outA, float* outB) {
    if (phLines_Nearest(startA, deltaA, startB, deltaB, outA, outB)) {
        return true;
    }
    const phVec4 endA = *deltaA + *startA;
    const phVec4 endB = *deltaB + *startB;
    const phVec4 fromStartA = *startB - *startA;
    const phVec4 fromEndA = *startB - endA;
    const phVec4 fromStartB = *startA - *startB;
    const phVec4 fromEndB = *startA - endB;
    const float bAtStart = phSegment_NearestToOrigin(&fromStartA, deltaB);
    const float bAtEnd = phSegment_NearestToOrigin(&fromEndA, deltaB);

    // The original only calculates the distances that it compares.
    const float distance[4] = {
        phLine_DistanceToOrigin(&fromStartA, deltaB, nullptr),
        phLine_DistanceToOrigin(&fromEndA, deltaB, nullptr),
        phLine_DistanceToOrigin(&fromStartB, deltaA, nullptr),
        phLine_DistanceToOrigin(&fromEndB, deltaA, nullptr),
    };
    switch (PickNearestEnd(bAtStart, bAtEnd, distance)) {
        case START_OF_A: *outA = 0.0f; *outB = bAtStart; break;
        case END_OF_A:   *outA = 1.0f; *outB = bAtEnd; break;
        case START_OF_B: *outA = phSegment_NearestToOrigin(&fromStartB, deltaA); *outB = 0.0f; break;
        case END_OF_B:   *outA = phSegment_NearestToOrigin(&fromEndB, deltaA); *outB = 1.0f; break;
    }
    return false;
}

/** Position of `y` between y0 and y1, limited to 0..1. */
static float ClampedFraction(float y, float y0, float y1, float inverseRange) {
    if (!(y > y0)) {  // also for NaN
        return 0.0f;
    }
    return y < y1 ? (y - y0) * inverseRange : 1.0f;
}

/**
 * @ 0x8223CD70 | size: 0x450
 *
 * phSegments_Nearest for the part of the y axis from y0 to y1.
 */
bool phSegment_NearestToYAxis(const phVec4* start, const phVec4* delta, float y0, float y1, float* outSegment,
                              float* outAxis) {
    if (phLine_NearestToYAxis(start, delta, y0, y1, outSegment, outAxis)) {
        return true;
    }
    const float inverseRange = fabsf(y1 - y0) > kTinySq ? 1.0f / (y1 - y0) : 0.0f;
    const phVec4 end = *start + *delta;
    const float axisAtStart = ClampedFraction(start->y, y0, y1, inverseRange);
    const float axisAtEnd = ClampedFraction(end.y, y0, y1, inverseRange);

    phVec4 fromY0 = *start;
    phVec4 fromY1 = *start;
    fromY0.y = start->y - y0;
    fromY1.y = start->y - y1;
    const float distance[4] = {
        sqrtf(start->x * start->x + start->z * start->z),
        sqrtf(end.x * end.x + end.z * end.z),
        phLine_DistanceToOrigin(&fromY0, delta, nullptr),
        phLine_DistanceToOrigin(&fromY1, delta, nullptr),
    };
    // A fraction may be rounded to just above 1. The original takes that for the end of the axis, but not for the end of
    // the segment if its start lies beside the axis.
    const float startPlace = axisAtStart >= 1.0f ? 1.0f : axisAtStart;
    const bool startIsBeside = startPlace != 0.0f && startPlace != 1.0f;
    const float endPlace = axisAtEnd >= 1.0f && !startIsBeside ? 1.0f : axisAtEnd;
    switch (PickNearestEnd(startPlace, endPlace, distance)) {
        case START_OF_A: *outSegment = 0.0f; *outAxis = axisAtStart; break;
        case END_OF_A:   *outSegment = 1.0f; *outAxis = axisAtEnd; break;
        case START_OF_B: *outSegment = phSegment_NearestToOrigin(&fromY0, delta); *outAxis = 0.0f; break;
        case END_OF_B:   *outSegment = phSegment_NearestToOrigin(&fromY1, delta); *outAxis = 1.0f; break;
    }
    return false;
}

static bool IsInside01(float t) {
    return t > 0.0f && t < 1.0f;
}

/**
 * @ 0x8223D1C0 | size: 0x190
 *
 * Nearest points of the lines of two segments; true if both lie inside the
 * segments. For parallel lines the middle of A is taken.
 */
bool phLines_Nearest(const phVec4* startA, const phVec4* deltaA, const phVec4* startB, const phVec4* deltaB,
                     float* outA, float* outB) {
    const phVec4 between = *startA - *startB;
    const float lengthSqB = phDot3(*deltaB, *deltaB);
    if (lengthSqB > kTinySq) {
        // Compare the parts of A that are perpendicular to B.
        const float inverse = 1.0f / lengthSqB;
        const phVec4 across = phSubtractScaled(*deltaA, *deltaB, phDot3(*deltaA, *deltaB) * inverse);
        const float acrossSq = phDot3(across, across);
        if (acrossSq > kTinySq) {
            const phVec4 offset = phSubtractScaled(between, *deltaB, phDot3(between, *deltaB) * inverse);
            *outA = -(phDot3(offset, across) / acrossSq);
        } else {
            *outA = 0.5f;
        }
        const phVec4 fromA = *startB - phAddScaled(*startA, *deltaA, *outA);
        *outB = phSegment_NearestToOrigin(&fromA, deltaB);
    } else {
        *outB = 0.5f;
        *outA = phSegment_NearestToOrigin(&between, deltaA);
    }
    return IsInside01(*outA) && IsInside01(*outB);
}

/**
 * @ 0x8223D350 | size: 0x238
 *
 * phLines_Nearest for the part of the y axis from y0 to y1. For an almost
 * vertical segment the middle of the common part is taken, or the middle of the
 * gap if there is none.
 */
bool phLine_NearestToYAxis(const phVec4* start, const phVec4* delta, float y0, float y1, float* outSegment,
                           float* outAxis) {
    const float horizontalSq = delta->z * delta->z + delta->x * delta->x;
    const float range = fabsf(y1 - y0);
    if (horizontalSq < fabsf(delta->y * 0.01f)) {
        const float endY = start->y + delta->y;
        const float segmentTop = delta->y > 0.0f ? endY : start->y;
        const float segmentBottom = delta->y > 0.0f ? start->y : endY;
        const float axisTop = y1 > y0 ? y1 : y0;
        const float axisBottom = y1 > y0 ? y0 : y1;
        const bool overlap = segmentTop > axisBottom && segmentBottom < axisTop;
        float middle;
        if (overlap) {
            const float bottom = segmentBottom < axisBottom ? axisBottom : segmentBottom;
            const float top = segmentTop > axisTop ? axisTop : segmentTop;
            middle = (bottom + top) * 0.5f;
        } else if (segmentTop <= axisBottom) {
            middle = (axisBottom + segmentTop) * 0.5f;
        } else {
            middle = (axisTop + segmentBottom) * 0.5f;
        }
        *outSegment = (middle - start->y) / delta->y;
        *outAxis = range > kTinySq ? (middle - y0) / (y1 - y0) : 0.5f;
        return overlap;
    }

    *outSegment =
        horizontalSq > kTinySq ? -((start->z * delta->z + start->x * delta->x) / horizontalSq) : 0.5f;
    *outAxis = range > kTiny ? (delta->y * *outSegment + start->y - y0) / (y1 - y0) : 0.5f;
    return IsInside01(*outSegment) && IsInside01(*outAxis);
}

/**
 * @ 0x8223D588 | size: 0x320
 *
 * Whether edge B, which moved by `travelB` to where it is now, passed through
 * edge A. `outB` gets the point of B that met A and `outA` the one of A.
 */
bool phEdges_TestMoving(const phVec4* startA, const phVec4* endA, const phVec4* deltaA, const phVec4* startB,
                        const phVec4* endB, const phVec4* deltaB, const phVec4* travelB, phVec4* outA,
                        phVec4* outB) {
    // The parallelogram that A covers relative to B.
    phVec4 normal = phCross3(*deltaA, *travelB);
    const float normalSq = phDot3(normal, normal);
    if (!(normalSq > kTinySq)) {
        return false;
    }
    float endHeight = phDot3(*endB - *startA, normal);
    float startHeight = phDot3(*startB - *startA, normal);
    if (std::signbit(endHeight) == std::signbit(startHeight) || (startHeight == 0.0f && endHeight == 0.0f)) {
        return false;
    }
    const float inverse = 1.0f / sqrtf(normalSq);
    normal = normal * inverse;
    startHeight = phProduct(startHeight, inverse);
    endHeight = phProduct(endHeight, inverse);
    const float t = startHeight / (startHeight - endHeight);  // the original's range check on t can never fail

    const phVec4 point = phAddScaled(*startB, *deltaB, t);
    const phVec4 fromStart = point - *startA;
    const phVec4 fromCorner = fromStart - *travelB - *deltaA;
    const phVec4 acrossEdge = phCross3(*deltaA, normal);
    if (phDot3(fromStart, acrossEdge) > 0.0f || phDot3(fromCorner, -acrossEdge) > 0.0f) {
        return false;
    }
    const phVec4 acrossTravel = phCross3(*travelB, normal);
    const phVec4 fromEnd = fromCorner + *travelB;
    if (phDot3(fromEnd, acrossTravel) > 0.0f || phDot3(fromEnd - *travelB + *deltaA, -acrossTravel) > 0.0f) {
        return false;
    }
    *outB = point;

    // Where A crosses the plane that B sweeps.
    const phVec4 sweep = phCross3(*travelB, *deltaB);
    const float inverseSweep = 1.0f / sqrtf(phDot3(sweep, sweep));
    const float startSide = phProduct(phDot3(*startA - *startB, sweep), inverseSweep);
    const float change = startSide - phProduct(phDot3(*endA - *startB, sweep), inverseSweep);
    if (!(fabsf(change) > kTiny)) {
        return false;
    }
    const float along = startSide / change;
    if (!(along >= 0.0f && along <= 1.0f)) {
        return false;
    }
    *outA = phAddScaled(*startA, *deltaA, along);
    return true;
}

/** @ 0x822B48F8 | size: 0x68. Whether two values have the same sign and neither is under 1% of the other. */
static bool AreOnSameSide(const float* a, const float* b) {
    if (*a > 0.0f) {
        return *b > *a * 0.01f && *a > *b * 0.01f;
    }
    return *b < *a * 0.01f && *a < *b * 0.01f;
}

/** The point of a segment where a value that is `atStart` and `atEnd` at its ends would be zero. */
static phVec4 ZeroPoint(const phVec4& start, const phVec4& end, float atStart, float atEnd) {
    const float difference = atEnd - atStart;
    if (fabsf(difference) > 1e-12f) {
        return phDivide3(phSubtractScaled(start * atEnd, end, atStart), difference);
    }
    return phScale3(end + start, 0.5f);
}

/**
 * @ 0x822B4960 | size: 0x3C0
 *
 * Two edges that cross when seen along their common normal. `outNormal` points
 * from B to A and `outDepth` is their distance along it. With `fixedNormal`
 * that direction is used instead, if it is not at a right angle. If they do not
 * cross `outCrosses` is 0, and the other results may be partly written.
 */
void phEdges_Overlap(const phVec4* startA, const phVec4* endA, const phVec4* deltaA, const phVec4* startB,
                     const phVec4* endB, const phVec4* deltaB, phVec4* outNormal, phVec4* outA, phVec4* outB,
                     float* outDepth, uint8_t* outCrosses, const phVec4* fixedNormal) {
    *outNormal = phCross3(*deltaA, *deltaB);
    const float lengthSq = phDot3(*outNormal, *outNormal);
    if (!(lengthSq > 1e-12f)) {
        *outCrosses = 0;
        return;
    }
    *outNormal = *outNormal * (1.0f / sqrtf(lengthSq));
    const phVec4 between = *startA - *startB;
    *outDepth = phDot3(*outNormal, between);
    if (*outDepth < 0.0f) {
        *outDepth = -*outDepth;
        *outNormal = -*outNormal;
    }
    if (fixedNormal != nullptr) {
        const float cosine = phDot3(*outNormal, *fixedNormal);
        if (!(cosine > 1e-6f)) {
            *outCrosses = 0;
            return;
        }
        *outNormal = *fixedNormal;
        *outDepth = *outDepth / cosine;
    }

    const phVec4 acrossB = phCross3(*outNormal, *deltaB);
    const float startSideA = phDot3(between, acrossB);
    const float endSideA = phDot3(*endA - *startB, acrossB);
    if (AreOnSameSide(&startSideA, &endSideA)) {
        *outCrosses = 0;
        return;
    }
    *outA = ZeroPoint(*startA, *endA, startSideA, endSideA);

    const phVec4 acrossA = phCross3(*outNormal, *deltaA);
    const float startSideB = -phDot3(between, acrossA);
    const float endSideB = phDot3(*endB - *startA, acrossA);
    if (AreOnSameSide(&startSideB, &endSideB)) {
        *outCrosses = 0;
        return;
    }
    *outB = ZeroPoint(*startB, *endB, startSideB, endSideB);
    *outCrosses = 1;
}

// ── Polygons ────────────────────────────────────────────────────────────────

/**
 * @ 0x8223BED0 | size: 0x4E4
 *
 * Tests a sphere against a flat convex polygon and returns a phPolygonFeature.
 * `outIndex` gets the vertex, or the edge from that vertex to the next one.
 * The normal points to the sphere.
 */
int phPolygon_TestSphere(const phVec4* center, float radius, const phVec4* vertices, int vertexCount,
                         const phVec4* normal, phVec4* outOnSphere, phVec4* outOnPolygon, int* outIndex,
                         phVec4* outNormal, float* outDepth) {
    // Where the center lies as seen from each edge.
    enum { OUTSIDE = 0, INSIDE = 1, BEFORE_START = -1, BEHIND_END = -2 };
    int side[8];

    const float height = phDot3(*normal, *center - vertices[0]);
    if (fabsf(height) > radius) {
        return PH_POLYGON_NONE;
    }

    bool insideAll = true;
    for (int i = 0; i < vertexCount; i++) {
        const phVec4& from = vertices[i];
        const phVec4& to = vertices[(i + 1) % vertexCount];
        const phVec4 edge = to - from;
        const phVec4 offset = *center - from;
        side[i] = OUTSIDE;
        if (phDot3(phCross3(*normal, edge), offset) >= 0.0f) {
            side[i] = INSIDE;
            continue;
        }
        insideAll = false;
        if (phDot3(edge, offset) < 0.0f) {
            side[i] = BEFORE_START;
            continue;
        }
        if (phDot3(edge, *center - to) > 0.0f) {
            side[i] = BEHIND_END;
            continue;
        }
        if (phDot3(*normal, offset) <= 0.0f) {
            continue;
        }

        // Beside this edge and above the polygon: the edge is nearest.
        const float toSq = phDot3(*center - to, *center - to);
        const float fromSq = phDot3(offset, offset);
        const float edgeSq = phDot3(edge, edge);
        const float difference = fromSq - toSq;
        const float inverse = 1.0f / edgeSq;
        const float distanceSq = ((toSq + fromSq) * 2.0f - edgeSq - difference * difference * inverse) * 0.25f;
        float distance = 0.0f;
        if (distanceSq > 0.0f) {
            if (distanceSq > radius * radius) {
                return PH_POLYGON_NONE;
            }
            distance = sqrtf(distanceSq);
        }
        *outIndex = i;
        *outDepth = radius - distance;
        const float alongSq = (fromSq - distanceSq) * inverse;
        phVec4 along = {0.0f, 0.0f, 0.0f, 0.0f};
        if (alongSq > 0.0f) {
            along = edge * sqrtf(alongSq);
        }
        *outOnPolygon = along + from;
        *outNormal = *center - *outOnPolygon;
        const float lengthSq = phDot3(*outNormal, *outNormal);
        if (lengthSq > kTinySq) {
            *outNormal = phDivide3(*outNormal, sqrtf(lengthSq));
        } else {
            *outNormal = *normal;
        }
        *outOnSphere = phSubtractScaled(*outOnPolygon, *outNormal, *outDepth);
        return PH_POLYGON_EDGE;
    }

    if (insideAll) {
        *outIndex = 0;
        *outDepth = radius - height;
        *outOnPolygon = phSubtractScaled(*center, *normal, height);
        *outOnSphere = phSubtractScaled(*center, *normal, radius);
        *outNormal = *normal;
        return PH_POLYGON_FACE;
    }

    // Behind the end of one edge and before the start of the next one: a vertex.
    int vertex = 0;
    int i = 0;
    for (; i < vertexCount; i++) {
        vertex = (i + 1) % vertexCount;
        if ((side[i] == BEHIND_END || side[vertex] == BEFORE_START) && side[i] != side[vertex]) {
            break;
        }
    }
    if (i == vertexCount) {
        return PH_POLYGON_NONE;
    }
    *outOnPolygon = vertices[vertex];
    *outNormal = *center - vertices[vertex];
    const float distanceSq = phDot3(*outNormal, *outNormal);
    if (distanceSq > radius * radius) {
        return PH_POLYGON_NONE;
    }
    *outIndex = vertex;
    float distance = 0.0f;
    if (distanceSq > kTinySq) {
        distance = sqrtf(distanceSq);
        *outNormal = phDivide3(*outNormal, distance);
    } else {
        *outNormal = *normal;
    }
    *outDepth = radius - distance;
    *outOnSphere = phSubtractScaled(*outOnPolygon, *outNormal, *outDepth);
    return PH_POLYGON_VERTEX;
}

/**
 * @ 0x8223DBC8 | size: 0x160
 *
 * Tests a segment against the front of a triangle. Returns 0 for a hit, 1 if
 * the segment is almost parallel, 2 if it does not go from the front to the
 * back, 3 if the plane is hit outside the segment, and 4 or 5 if it passes
 * beside the triangle; only in the last two cases can another triangle of the
 * same plane be hit. The heights are the distances of the ends from the plane.
 */
int phTriangle_TestSegment(const phVec4* start, const phVec4* delta, const phVec4* end, const phVec4* normal,
                           const phVec4* v0, const phVec4* v1, const phVec4* v2, float* outStartHeight,
                           float* outEndHeight, float* outT) {
    const phVec4 offset = *start - *v0;
    *outStartHeight = phDot3(offset, *normal);
    if (*outStartHeight < 0.0f) {
        return 2;
    }
    *outEndHeight = phDot3(*end - *v0, *normal);
    if (*outEndHeight >= 0.0f) {
        return 2;
    }
    *outT = *outStartHeight / (*outStartHeight - *outEndHeight);
    if (*outT < 0.0f || *outT > 1.0f) {
        return 3;
    }

    const phVec4 edge1 = *v1 - *v0;
    const phVec4 edge2 = *v2 - *v0;
    const phVec4 cross = phCross3(*delta, edge2);
    const float determinant = phDot3(edge1, cross);
    if (determinant < kParallelLimit) {
        return 1;
    }
    const float u = phDot3(offset, cross);
    if (u < 0.0f || u > determinant) {
        return 4;
    }
    const float v = phDot3(*delta, phCross3(offset, edge1));
    if (v < 0.0f || v + u > determinant) {
        return 5;
    }
    return 0;
}

/**
 * Whether a line passes through the triangle (0, edge1, edge2), from either
 * side. Returns 0, or 1 if it is almost parallel, or 2 or 3 if it misses.
 */
static int TestLineTwoSided(const phVec4& offset, const phVec4& delta, const phVec4& edge1, const phVec4& edge2) {
    const phVec4 cross = phCross3(delta, edge2);
    float determinant = phDot3(edge1, cross);
    const float sign = determinant > 0.0f ? 1.0f : -1.0f;
    determinant *= sign;
    if (determinant < kParallelLimit) {
        return 1;
    }
    const float u = phDot3(offset, cross) * sign;
    if (u < 0.0f || u > determinant) {
        return 2;
    }
    const float v = phDot3(delta, phCross3(offset, edge1)) * sign;
    if (v < 0.0f || v + u > determinant) {
        return 3;
    }
    return 0;
}

/**
 * @ 0x8223DD28 | size: 0x26C
 *
 * Tests a segment against both sides of a triangle, or of a quad if `v3` is not
 * null. Returns 0 for a hit, 1 or 2 if the segment is almost parallel to the
 * first or second triangle, 3 if both ends are on the same side, 4 if the plane
 * is hit outside the segment, 5 or 6 if the only triangle is missed and 7 or 8
 * if the second one is.
 */
int phPolygon_TestSegmentTwoSided(const phVec4* start, const phVec4* delta, const phVec4* end, const phVec4* normal,
                                  const phVec4* v0, const phVec4* v1, const phVec4* v2, const phVec4* v3,
                                  float* outStartHeight, float* outEndHeight, float* outT) {
    const phVec4 offset = *start - *v0;
    *outStartHeight = phDot3(offset, *normal);
    *outEndHeight = phDot3(*end - *v0, *normal);
    if (std::signbit(*outStartHeight) == std::signbit(*outEndHeight)) {
        return 3;
    }
    *outT = *outStartHeight / (*outStartHeight - *outEndHeight);
    if (*outT < 0.0f || *outT > 1.0f) {
        return 4;
    }

    const phVec4 edge2 = *v2 - *v0;
    const int first = TestLineTwoSided(offset, *delta, *v1 - *v0, edge2);
    if (first <= 1) {
        return first;
    }
    if (v3 == nullptr) {
        return first == 2 ? 5 : 6;
    }
    switch (TestLineTwoSided(offset, *delta, edge2, *v3 - *v0)) {
        case 0:  return 0;
        case 1:  return 2;
        case 2:  return 7;
        default: return 8;
    }
}

static const phVec4* PolygonVertex(const phPolygonLayout* polygon, const phVec4* vertices, int index) {
    return &vertices[polygon->m_vertex[index]];
}

static phVec4 PolygonNormal(const phPolygonLayout* polygon) {
    return {polygon->m_normal[0], polygon->m_normal[1], polygon->m_normal[2], polygon->m_area};
}

/**
 * @ 0x822200C0 | size: 0x188
 *
 * Tests a segment against the front of a polygon. A hit beyond `maxT` does not
 * count. `hit` may be null.
 */
bool phPolygonLayout_TestSegment(const phPolygonLayout* polygon, const phVec4* vertices, const phSegment* segment,
                                 phSegmentHit* hit, float maxT) {
    const phVec4 delta = segment->end - segment->start;
    const phVec4 normal = PolygonNormal(polygon);
    const phVec4* v0 = PolygonVertex(polygon, vertices, 0);
    const phVec4* v2 = PolygonVertex(polygon, vertices, 2);
    float startHeight;
    float endHeight;
    float t;
    int result = phTriangle_TestSegment(&segment->start, &delta, &segment->end, &normal, v0,
                                        PolygonVertex(polygon, vertices, 1), v2, &startHeight, &endHeight, &t);
    if (result >= 4 && polygon->m_vertex[3] != 0) {
        result = phTriangle_TestSegment(&segment->start, &delta, &segment->end, &normal, v0, v2,
                                        PolygonVertex(polygon, vertices, 3), &startHeight, &endHeight, &t);
    }
    if (result != 0 || t > maxT) {
        return false;
    }
    if (hit != nullptr) {
        hit->m_position = phAddScaled(segment->start, delta, t);
        hit->m_normal = normal;
        phSegmentHit_SetCommon(hit, t, -endHeight, 0, phPolygon_GetMaterialIndex(polygon), 1);
    }
    return true;
}

/**
 * @ 0x82220248 | size: 0x17C
 *
 * Tests a segment against both sides of a polygon. A hit between `firstT` and
 * `lastT` does not count: the caller looks for the first and the last one.
 */
bool phPolygonLayout_TestSegmentTwoSided(const phPolygonLayout* polygon, const phVec4* vertices,
                                         const phSegment* segment, phSegmentHit* hit, float firstT, float lastT) {
    const phVec4 delta = segment->end - segment->start;
    const phVec4 normal = PolygonNormal(polygon);
    const phVec4* v3 = polygon->m_vertex[3] != 0 ? PolygonVertex(polygon, vertices, 3) : nullptr;
    float startHeight;
    float endHeight;
    float t;
    if (phPolygon_TestSegmentTwoSided(&segment->start, &delta, &segment->end, &normal,
                                      PolygonVertex(polygon, vertices, 0), PolygonVertex(polygon, vertices, 1),
                                      PolygonVertex(polygon, vertices, 2), v3, &startHeight, &endHeight, &t) != 0) {
        return false;
    }
    if (t < lastT && t > firstT) {
        return false;
    }
    hit->m_position = segment->start + delta * t;
    hit->m_t = t;
    hit->m_normal = normal;
    hit->m_materialId = phPolygon_GetMaterialIndex(polygon);
    const bool fromFront = startHeight > 0.0f;
    hit->m_depth = -(fromFront ? endHeight : startHeight);
    hit->m_startsOutside = fromFront;
    return true;
}

/**
 * phPlane_FromPoints @ 0x821330C0 | size: 0xC8
 *
 * The normal is (v1 - v0) x (v2 - v0), or zero if the points are on a line.
 */
void phPlane_FromPoints(phVec4* outPlane, const phVec4* v0, const phVec4* v1, const phVec4* v2) {
    const phVec4 normal = phNormalize3(phCross3(*v1 - *v0, *v2 - *v0));
    outPlane->x = normal.x;
    outPlane->y = normal.y;
    outPlane->z = normal.z;
    outPlane->w = phDot3(normal, *v0);
}

/**
 * phPlane_IntersectRay @ 0x8223E120 | size: 0x70
 *
 * How far along `direction` a point in front of the plane (normal and distance) reaches it. That is negative
 * if the point moves away. False if it is behind the plane or moves parallel to it. The last argument is only
 * stored.
 */
bool phPlane_IntersectRay(const phVec4* start, const phVec4* direction, const phVec4* plane, float* outDistance,
                          bool /*unused*/) {
    const float height = phDot3(*plane, *start) - plane->w;
    if (height < 0.0f) {
        return false;
    }
    const float approach = phDot3(*direction, *plane);
    if (approach == 0.0f) {
        return false;
    }
    *outDistance = -(height / approach);
    return true;
}

/**
 * @ 0x8223E190 | size: 0x30C
 *
 * Tests a capsule, given by its axis and radius, against the edge of a polygon
 * and returns a phEdgeContact. `outAlong` is the place of the contact on the
 * capsule axis, `outOnAxis` the point there. `outVertex` gets 1 or 2 for the
 * start or end of the edge, 0 for a crossing.
 */
int phEdge_TestCapsule(const phVec4* capsuleStart, const phVec4* capsuleEnd, const phVec4* edgeStart,
                       const phVec4* edgeEnd, float radius, int* outVertex, phVec4* outNormal, float* outDepth,
                       phVec4* outOnAxis, float* outAlong) {
    const phVec4 edge = *edgeEnd - *edgeStart;
    const phVec4 axis = *capsuleEnd - *capsuleStart;
    phVec4 normal;
    const float distance = phLines_Distance(edgeStart, &edge, capsuleStart, &axis, &normal, 0.0012217f);
    if (distance > radius) {
        return PH_EDGE_NONE;
    }

    float alongEdge;
    if (phSegments_Nearest(edgeStart, &edge, capsuleStart, &axis, &alongEdge, outAlong)) {
        *outDepth = radius - distance;
        *outVertex = 0;
        *outNormal = -normal;
        *outOnAxis = phAddScaled(*capsuleStart, axis, *outAlong);
        return PH_EDGE_CROSSING;
    }
    if (!IsInside01(*outAlong)) {
        const bool atStart = *outAlong < 0.5f;
        *outAlong = atStart ? 0.0f : 1.0f;
        *outOnAxis = atStart ? *capsuleStart : *capsuleEnd;
        return PH_EDGE_CAPSULE_END;
    }

    *outNormal = alongEdge < 0.5f ? *edgeStart : *edgeEnd;
    *outVertex = alongEdge < 0.5f ? 1 : 2;
    *outOnAxis = phAddScaled(*capsuleStart, axis, *outAlong);
    *outNormal = *outNormal - *outOnAxis;
    const float distanceSq = phDot3(*outNormal, *outNormal);
    if (distanceSq > radius * radius) {
        return PH_EDGE_NONE;
    }
    if (distanceSq > 0.0f) {
        const float vertexDistance = sqrtf(distanceSq);
        *outDepth = radius - vertexDistance;
        *outNormal = phDivide3(*outNormal, -vertexDistance);
    } else {
        // The vertex lies on the axis: push along the edge.
        *outDepth = radius;
        *outNormal = *edgeStart - *edgeEnd;
        if (*outVertex == 2) {
            *outNormal = -*outNormal;
        }
        *outNormal = phNormalize3(*outNormal);
    }
    return PH_EDGE_VERTEX;
}

// ── Boxes ───────────────────────────────────────────────────────────────────

/** Adds a crossing to the first and last ones found so far. */
static void AddCrossing(float t, int edge, int* count, float* first, float* last, int* firstEdge, int* lastEdge) {
    if (*count == 0) {
        *first = t;
        *last = t;
        *firstEdge = edge;
        *lastEdge = edge;
        *count = 1;
        return;
    }
    if (t < *first) {
        *first = t;
        *firstEdge = edge;
    } else if (t > *last) {
        *last = t;
        *lastEdge = edge;
    }
    *count = 2;
}

/**
 * @ 0x8223D8A8 | size: 0x320
 *
 * Clips a line to one face of a box: finds where it crosses the outline as seen
 * along `faceNormal`, one of the axes. Edges are numbered in the turning
 * direction of the face. Returns false if the segment 0..1 is outside; both
 * outputs are 0.5 if the line misses the face.
 */
bool phRectangle_ClipLine(const phVec4* point, const phVec4* delta, const phVec4* faceNormal,
                          const phVec4* halfExtents, float* outFirst, float* outLast, int* outFirstEdge,
                          int* outLastEdge) {
    int u;
    int v;
    if (faceNormal->x > 0.0f) {
        u = 2, v = 1;
    } else if (faceNormal->x < 0.0f) {
        u = 1, v = 2;
    } else if (faceNormal->y > 0.0f) {
        u = 0, v = 2;
    } else if (faceNormal->y < 0.0f) {
        u = 2, v = 0;
    } else if (faceNormal->z > 0.0f) {
        u = 1, v = 0;
    } else if (faceNormal->z < 0.0f) {
        u = 0, v = 1;
    } else {
        *outFirst = 0.5f;
        *outLast = 0.5f;
        return false;
    }
    const float pointU = (&point->x)[u];
    const float pointV = (&point->x)[v];
    const float deltaU = (&delta->x)[u];
    const float deltaV = (&delta->x)[v];
    const float halfU = (&halfExtents->x)[u];
    const float halfV = (&halfExtents->x)[v];

    int count = 0;
    if (deltaV != 0.0f) {
        const float inverse = 1.0f / deltaV;
        for (int edge = 0; edge <= 2; edge += 2) {
            const float t = ((edge == 0 ? halfV : -halfV) - pointV) * inverse;
            if (fabsf(deltaU * t + pointU) <= halfU) {
                AddCrossing(t, edge, &count, outFirst, outLast, outFirstEdge, outLastEdge);
            }
        }
    }
    if (deltaU != 0.0f) {
        const float inverse = 1.0f / deltaU;
        for (int edge = 1; edge <= 3 && count < 2; edge += 2) {
            const float t = ((edge == 1 ? halfU : -halfU) - pointU) * inverse;
            if (fabsf(t * deltaV + pointV) <= halfV) {
                AddCrossing(t, edge, &count, outFirst, outLast, outFirstEdge, outLastEdge);
            }
        }
    }
    if (count == 0) {
        *outFirst = 0.5f;
        *outLast = 0.5f;
        return false;
    }
    return !(*outFirst <= 0.0f && *outLast <= 0.0f) && !(*outFirst >= 1.0f && *outLast >= 1.0f);
}

/**
 * @ 0x8223E4A0 | size: 0x1A8
 *
 * Whether a triangle (`v3` null) or quad may touch a box. Only the polygon
 * normal and the box axes are tried as separating directions, not the products
 * of the edges.
 */
bool phPolygon_TouchesBox(const phVec4* v0, const phVec4* v1, const phVec4* v2, const phVec4* v3,
                          const phVec4* normal, const phVec4* boxCenter, const phMat44* boxAxes,
                          const float* halfExtents) {
    const phVec4 offset = *v0 - *boxCenter;
    const float reach = fabsf(phDot3(*normal, boxAxes->row[0])) * halfExtents[0] +
                        (halfExtents[2] * fabsf(phDot3(*normal, boxAxes->row[2])) +
                         halfExtents[1] * fabsf(phDot3(*normal, boxAxes->row[1])));
    const float height = phDot3(*normal, offset);
    if (height > reach || height < -reach) {
        return false;
    }
    for (int axis = 0; axis < 3; axis++) {
        const phVec4& direction = boxAxes->row[axis];
        const float p0 = phDot3(direction, offset);
        const float p1 = phDot3(direction, *v1 - *v0) + p0;
        const float p2 = phDot3(direction, *v2 - *v0) + p0;
        float highest = p0 - p1 >= 0.0f ? p0 : p1;
        float lowest = p0 - p1 >= 0.0f ? p1 : p0;
        highest = highest - p2 >= 0.0f ? highest : p2;
        lowest = lowest - p2 >= 0.0f ? p2 : lowest;
        if (v3 != nullptr) {
            const float p3 = phDot3(direction, *v3 - *v0) + p0;
            highest = highest - p3 >= 0.0f ? highest : p3;
            lowest = lowest - p3 >= 0.0f ? p3 : lowest;
        }
        if (lowest > halfExtents[axis] || highest < -halfExtents[axis]) {
            return false;
        }
    }
    return true;
}

/**
 * @ 0x8223E778 | size: 0x298
 *
 * Clips a line to a box around the origin. The range is not limited to 0..1.
 * Returns false if the line misses the box, or if `delta` is zero.
 */
bool phBox_ClipLine(const float* start, const float* delta, const float* halfExtents, float* outEnter,
                    float* outLeave) {
    float enter = -1.0f;
    float leave = 2.0f;
    bool found = false;
    for (int axis = 0; axis < 3; axis++) {
        if (delta[axis] == 0.0f) {
            if (fabsf(start[axis]) > halfExtents[axis]) {
                return false;
            }
            continue;
        }
        const float inverse = 1.0f / delta[axis];
        const float atMax = (halfExtents[axis] - start[axis]) * inverse;
        const float atMin = (-halfExtents[axis] - start[axis]) * inverse;
        const float near = delta[axis] > 0.0f ? atMin : atMax;
        const float far = delta[axis] > 0.0f ? atMax : atMin;
        if (!found || far < leave) {
            leave = far;
        }
        if (!found || near > enter) {
            enter = near;
        }
        found = true;
        if (enter > leave) {
            return false;
        }
    }
    if (!found) {
        return false;
    }
    if (outEnter != nullptr) {
        *outEnter = enter;
    }
    if (outLeave != nullptr) {
        *outLeave = leave;
    }
    return true;
}

/** @ 0x8223EA10 | size: 0x80. phCenteredBox_TestSegment for a box given by its corners. */
int phBox_TestSegment(const phVec4* start, const phVec4* delta, const phVec4* boxMin, const phVec4* boxMax,
                      float* outFirst, phVec4* outFirstNormal, int* outFirstSide, float* outLast,
                      phVec4* outLastNormal, int* outLastSide) {
    const phVec4 center = phScale(*boxMax + *boxMin, kHalves);
    const phVec4 localStart = *start - center;
    const phVec4 halfExtents = *boxMax - center;
    return phCenteredBox_TestSegment(&localStart, delta, &halfExtents, outFirst, outFirstNormal, outFirstSide, outLast,
                                    outLastNormal, outLastSide);
}

/** Outward normals of the box sides +x, -x, +y, -y, +z, -z. */
static const phVec4 kBoxSideNormals[6] = {  // @ 0x825CB880
    {1.0f, 0.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f},
    {0.0f, -1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, -1.0f, 0.0f},
};

static void WriteBoxCrossing(float t, int side, float* outT, phVec4* outNormal, int* outSide) {
    *outT = t;
    *outSide = side;
    *outNormal = kBoxSideNormals[side];
}

/**
 * @ 0x8223EA90 | size: 0x21C
 *
 * Where a segment enters and leaves a box around the origin. Returns how many
 * crossings there are; the only crossing of a segment that starts or ends
 * inside is the first one. `outFirst` or `outLast` may be null.
 */
int phCenteredBox_TestSegment(const phVec4* start, const phVec4* delta, const phVec4* halfExtents, float* outFirst,
                             phVec4* outFirstNormal, int* outFirstSide, float* outLast, phVec4* outLastNormal,
                             int* outLastSide) {
    float enter = -1.0f;
    float leave = 2.0f;
    int enterSide = -1;
    int leaveSide = -1;
    for (int axis = 0; axis < 3; axis++) {
        const float position = (&start->x)[axis];
        const float travel = (&delta->x)[axis];
        const float half = (&halfExtents->x)[axis];
        const float distance = fabsf(travel);
        const float room = half - fabsf(position);  // to the nearer side; negative outside
        const bool movesAway = std::signbit(position) == std::signbit(travel);
        const int positiveSide = axis * 2;
        if (room < 0.0f) {
            if (movesAway || room < -distance) {
                return 0;
            }
            const float inverse = 1.0f / distance;
            const float atNear = -(inverse * room);
            if (atNear > enter) {
                enterSide = position > 0.0f ? positiveSide : positiveSide + 1;
                enter = atNear;
            }
            const float atFar = (half * 2.0f - room) * inverse;
            if (atFar < leave && atFar < 1.0f) {
                leaveSide = position > 0.0f ? positiveSide + 1 : positiveSide;
                leave = atFar;
            }
        } else {
            const float toLeave = movesAway ? room : half * 2.0f - room;
            if (toLeave < distance && toLeave < distance * leave) {
                leaveSide = travel > 0.0f ? positiveSide : positiveSide + 1;
                leave = toLeave / distance;
            }
        }
        if (enter > leave) {
            return 0;
        }
    }

    if (enterSide < 0) {
        if (leaveSide < 0) {
            return 0;
        }
        if (outFirst != nullptr) {
            WriteBoxCrossing(leave, leaveSide, outFirst, outFirstNormal, outFirstSide);
        }
        return 1;
    }
    if (outFirst != nullptr) {
        WriteBoxCrossing(enter, enterSide, outFirst, outFirstNormal, outFirstSide);
    }
    if (leaveSide < 0) {
        return 1;
    }
    if (outLast != nullptr) {
        WriteBoxCrossing(leave, leaveSide, outLast, outLastNormal, outLastSide);
    }
    return 2;
}

// ── Matrices ────────────────────────────────────────────────────────────────

/** @ 0x820D2038 | size: 0x80. Transforms a point in place. */
void phMat44_TransformPoint(const phMat44* matrix, phVec4* point) {
    *point = phTransformPoint(*matrix, *point);
}

/** Determinant of the matrix without one row and one column. */
static float Minor(const phMat44* matrix, int withoutRow, int withoutColumn) {
    const float* rows[3];
    int columns[3];
    for (int i = 0, row = 0, column = 0; i < 4; i++) {
        if (i != withoutRow) {
            rows[row++] = &matrix->row[i].x;
        }
        if (i != withoutColumn) {
            columns[column++] = i;
        }
    }
    const float* a = rows[0];
    const float* b = rows[1];
    const float* c = rows[2];
    const int x = columns[0];
    const int y = columns[1];
    const int z = columns[2];
    return a[x] * b[y] * c[z] + (a[y] * b[z] * c[x] + a[z] * b[x] * c[y]) - a[x] * b[z] * c[y] - a[y] * b[x] * c[z] -
           a[z] * b[y] * c[x];
}

/** @ 0x8223F008 | size: 0x138. All four rows and columns count. */
float phMat44_Determinant(const phMat44* matrix) {
    const phVec4& first = matrix->row[0];
    return first.z * Minor(matrix, 0, 2) + (first.x * Minor(matrix, 0, 0) - first.y * Minor(matrix, 0, 1)) -
           first.w * Minor(matrix, 0, 3);
}

/** @ 0x8223F140 | size: 0x614. Full inverse of a 4x4 matrix. `out` must not alias `matrix`. */
void phMat44_Inverse(phMat44* out, const phMat44* matrix) {
    const float inverse = 1.0f / phMat44_Determinant(matrix);
    for (int row = 0; row < 4; row++) {
        for (int column = 0; column < 4; column++) {
            const float value = Minor(matrix, column, row) * inverse;
            (&out->row[row].x)[column] = (row + column) & 1 ? -value : value;
        }
    }
}

/** @ 0x822B65E0 | size: 0xC8. How far a point that is fixed to an object moved since the last step. */
void phMat44_TravelOfPoint(const phMat44* matrix, const phMat44* lastMatrix, const phVec4* point, phVec4* outTravel) {
    const phVec4 local = phUnrotate(*matrix, *point - matrix->row[3]);
    phMat44 change;
    for (int i = 0; i < 4; i++) {
        change.row[i] = matrix->row[i] - lastMatrix->row[i];
    }
    *outTravel = phTransformPoint(change, local);
}

/** phSegment_ComesNearOrigin @ 0x8228D788 | size: 0xB4 */
bool phSegment_ComesNearOrigin(float radiusSq, const phVec4* start, const phVec4* end) {
    const phVec4 delta = *end - *start;
    const float along = phDot3(*start, delta);
    if (along >= 0.0f) {
        return phDot3(*start, *start) <= radiusSq;
    }
    const float lengthSq = phDot3(delta, delta);
    if (-along >= lengthSq) {
        return phDot3(*end, *end) <= radiusSq;
    }
    // The nearest point lies between the ends.
    return phDot3(*start, *start) * lengthSq - along * along <= lengthSq * radiusSq;
}

/**
 * phMat44_TransformPoints @ 0x82296DB8 | size: 0x370
 *
 * Sets w to 0. The original handles four points per loop, from the last one down, and adds the three products in
 * another order for the points that are left at the start. The order decides the last bits, because each step is
 * rounded.
 */
void phMat44_TransformPoints(const phMat44* matrix, const phVec4* points, phVec4* out, int count) {
    const phVec4& x = matrix->row[0];
    const phVec4& y = matrix->row[1];
    const phVec4& z = matrix->row[2];
    const phVec4& offset = matrix->row[3];
    const int leftOver = count % 4;
    for (int i = count - 1; i >= leftOver; i--) {
        const phVec4 p = points[i];
        out[i] = {phProduct(p.y, y.x) + p.z * z.x + p.x * x.x + offset.x,
                  phProduct(p.y, y.y) + p.z * z.y + p.x * x.y + offset.y,
                  phProduct(p.y, y.z) + p.z * z.z + p.x * x.z + offset.z, 0.0f};
    }
    for (int i = leftOver - 1; i >= 0; i--) {
        const phVec4 p = points[i];
        out[i] = {phProduct(p.y, y.x) + p.x * x.x + p.z * z.x + offset.x,
                  phProduct(p.z, z.y) + p.x * x.y + p.y * y.y + offset.y,
                  phProduct(p.z, z.z) + p.x * x.z + p.y * y.z + offset.z, 0.0f};
    }
}

/**
 * phSegment_MakeCapsuleFrame @ 0x82411410 | size: 0x240
 *
 * Frame of a capsule from `start` to `end`: the y axis along the segment and the
 * position in its middle. Also returns the vector and its length. Without a
 * length the axes are those of the world.
 */
void phSegment_MakeCapsuleFrame(const phVec4* start, const phVec4* end, phMat44* outFrame, phVec4* outDelta,
                                float* outLength) {
    outFrame->row[3] = phScale(*end + *start, kHalves);
    *outDelta = *end - *start;
    float length = phDot3(*outDelta, *outDelta);
    *outLength = length;
    phVec4& side = outFrame->row[0];
    phVec4& along = outFrame->row[1];
    phVec4& front = outFrame->row[2];
    if (!(length > 0.0f)) {
        // The w lanes keep their old values.
        side.x = 1.0f;
        side.y = side.z = 0.0f;
        along.y = 1.0f;
        along.x = along.z = 0.0f;
        front.z = 1.0f;
        front.x = front.y = 0.0f;
        return;
    }
    length = sqrtf(length);
    *outLength = length;
    along = phDivide3(*outDelta, length);
    // The part of the x axis that is perpendicular to the segment, or of the y axis if that is too short.
    if (fabsf(along.x) < 0.9f) {
        side.x = 1.0f - along.x * along.x;
        side.y = -(along.y * along.x);
        side.z = -(along.z * along.x);
    } else {
        side.y = 1.0f - along.y * along.y;
        side.x = -(along.y * along.x);
        side.z = -(along.z * along.y);
    }
    side = phNormalize3(side);
    front = phCross3(side, along);
}
