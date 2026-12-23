/**
 * ph_bound_ribbon_tests.cpp — points, segments and spheres against
 * rage::phBoundRibbon (vtable 0x820589BC).
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * All of them first look for the segment of a point, then evaluate both curves
 * at that place. A point beyond the first or last section is never on the strip.
 */

#include "ph_bound_ribbon.hpp"

#include <cmath>

namespace {

bool IsOnStrip(const phBoundRibbonLayout* ribbon, int segment) {
    return segment != -1 && segment != ribbon->m_segmentCount;
}

/** Whether the point is not between the two edges, seen across the strip. */
bool IsBesideStrip(const phVec4& point, const phVec4& left, const phVec4& right) {
    return phDot3(point - left, point - right) > 0.0f;
}

/** Height of a point over the middle of the slab of a segment. */
float HeightOverSlab(const phBoundRibbonLayout* ribbon, const phVec4& point, int segment) {
    return phDot3(point - phGuestPtr<const phVec4>(ribbon->m_pSectionPoints)[segment],
                  phGuestPtr<const phVec4>(ribbon->m_pSegmentNormals)[segment]) -
           phGuestPtr<const float>(ribbon->m_pSegmentOffsets)[segment];
}

bool IsOutsideSlab(const phBoundRibbonLayout* ribbon, float height, int segment) {
    const float halfHeight = phGuestPtr<const float>(ribbon->m_pSegmentHalfHeights)[segment];
    return halfHeight * halfHeight < height * height;
}

}  // namespace

// ── Points ──────────────────────────────────────────────────────────────────

/** @ 0x822A2200 | size: 0x70. -1 before the first section, m_segmentCount past the last one. */
int phBoundRibbon_FindSegment(const void* self, const phVec4* point) {
    const phBoundRibbonLayout* ribbon = phLayout<phBoundRibbonLayout>(self);
    const phVec4* points = phGuestPtr<const phVec4>(ribbon->m_pSectionPoints);
    const phVec4* normals = phGuestPtr<const phVec4>(ribbon->m_pSectionNormals);
    int first = -1;
    int last = ribbon->m_segmentCount;
    do {
        const int middle = (first + last + 1) >> 1;
        if (phDot3(*point - points[middle], normals[middle]) >= 0.0f) {
            first = middle;
        } else {
            last = middle - 1;
        }
    } while (first != last);
    return first;
}

/** @ 0x822A2270 | size: 0x8C. t on the curves, from the distances to the sections on both sides. */
float phBoundRibbon_FindCurveT(const void* self, const phVec4* point, int segment) {
    const phBoundRibbonLayout* ribbon = phLayout<phBoundRibbonLayout>(self);
    const float* sectionT = phGuestPtr<const float>(ribbon->m_pSectionT) + segment;
    const phVec4* points = phGuestPtr<const phVec4>(ribbon->m_pSectionPoints) + segment;
    const phVec4* normals = phGuestPtr<const phVec4>(ribbon->m_pSectionNormals) + segment;
    const float fromStart = phDot3(*point - points[0], normals[0]);
    const float fromEnd = phDot3(*point - points[1], normals[1]);
    const float share = fromStart / (fromStart - fromEnd);
    return (1.0f - share) * sectionT[0] + sectionT[1] * share;
}

/** @ 0x822A2370 | size: 0xAC. Depth below the plane of `left`, `right` and the tangent. `outNormal` may be null. */
float phBoundRibbon_DepthBelow(const void* /* unused */, const phVec4* point, const phVec4* left, const phVec4* right,
                               const phVec4* tangent, phVec4* outNormal) {
    const phVec4 normal = phNormalize3(phCross3(*right - *left, *tangent));
    if (outNormal != nullptr) {
        *outNormal = normal;
    }
    return -phDot3(*point - *right, normal);
}

/** @ 0x822A00C8 | size: 0x80. `outEdges` gets the points of both curves. */
float phBoundRibbon_DepthAt(const void* self, float t, const phVec4* point, phVec4* outTangent, phVec4* outNormal,
                            float* outDepth, phVec4* outEdges) {
    const phBoundRibbonLayout* ribbon = phLayout<phBoundRibbonLayout>(self);
    const uint32_t tangents[2] = {phGuestAddress(outTangent), 0};
    phCurves_Evaluate(phRibbon_Curves(ribbon), 2, outEdges, t, tangents);
    const float depth = phBoundRibbon_DepthBelow(self, point, &outEdges[0], &outEdges[1], outTangent, outNormal);
    *outDepth = depth;
    return depth;
}

/**
 * @ 0x822A0030 | size: 0x98
 *
 * Segment of a mesh vertex, kept in the state word of the vertex: the segment
 * with kSegmentKnown, or kNotOnStrip.
 */
bool phBoundRibbon_FindVertexSegment(const void* self, int vertex, const phVec4* points, uint32_t* states,
                                     int32_t* outSegment) {
    const uint32_t kSegmentKnown = 0x400;
    const uint32_t kNotOnStrip = 0xC00;
    const uint32_t state = states[vertex];
    if ((state & 0xC00) != 0) {
        *outSegment = static_cast<int32_t>(state & 0x3FF);
        return true;
    }
    const int segment = phBoundRibbon_FindSegment(self, &points[vertex]);
    *outSegment = segment;
    if (!IsOnStrip(phLayout<phBoundRibbonLayout>(self), segment)) {
        states[vertex] = kNotOnStrip;
        return false;
    }
    states[vertex] = state | static_cast<uint32_t>(segment) | kSegmentKnown;
    return true;
}

/**
 * @ 0x822A0148 | size: 0x120
 *
 * False if both points are on the same side of the slabs of their segments, so
 * that the line between them cannot reach the surface. With `withInside`
 * points below the slabs count as touching.
 */
bool phBoundRibbon_MayTouchSlabs(const void* self, const phVec4* start, const phVec4* end, int startSegment,
                                 int endSegment, uint8_t withInside) {
    const phBoundRibbonLayout* ribbon = phLayout<phBoundRibbonLayout>(self);
    const float startHeight = HeightOverSlab(ribbon, *start, startSegment);
    if (!IsOutsideSlab(ribbon, startHeight, startSegment)) {
        return true;
    }
    const float endHeight = HeightOverSlab(ribbon, *end, endSegment);
    if (std::signbit(startHeight) != std::signbit(endHeight) || !IsOutsideSlab(ribbon, endHeight, endSegment)) {
        return true;
    }
    return withInside != 0 && startHeight <= 0.0f;
}

/** @ 0x8229F160 | size: 0x70. 0 before the start of the edge, 1 past its end, 2 beside it. */
int phLine_SideOfEdge(const phVec4* point, const phVec4* edgeStart, const phVec4* edgeEnd, float* outAlong,
                      float* outLengthSq) {
    const phVec4 edge = *edgeEnd - *edgeStart;
    *outLengthSq = phDot3(edge, edge);
    *outAlong = phDot3(*point - *edgeStart, edge);
    if (*outAlong < 0.0f) {
        return 0;
    }
    return *outAlong > *outLengthSq ? 1 : 2;
}

// ── Segments ────────────────────────────────────────────────────────────────

/**
 * Slot 20 @ 0x822A1E48 | size: 0x3B8
 *
 * Only looks at the two ends: a segment that starts and ends beside the strip
 * or on the same side of it is not found. There is at most one hit; the last
 * three parameters are not used.
 */
int phBoundRibbon_TestSegmentBothWays(void* self, const phSegment* segment, phSegmentHit* hit,
                                      phSegmentHit* /* last */, float /* firstT */, float /* lastT */) {
    const phBoundRibbonLayout* ribbon = phLayout<phBoundRibbonLayout>(self);
    const int startSegment = phBoundRibbon_FindSegment(self, &segment->start);
    if (!IsOnStrip(ribbon, startSegment)) {
        return 0;
    }
    const int endSegment = phBoundRibbon_FindSegment(self, &segment->end);
    if (!IsOnStrip(ribbon, endSegment) ||
        !phBoundRibbon_MayTouchSlabs(self, &segment->start, &segment->end, startSegment, endSegment, 0)) {
        return 0;
    }

    phVec4 startEdges[2];
    phVec4 startTangent;
    const uint32_t startTangents[2] = {phGuestAddress(&startTangent), 0};
    phCurves_Evaluate(phRibbon_Curves(ribbon), 2, startEdges,
                      phBoundRibbon_FindCurveT(self, &segment->start, startSegment), startTangents);
    if (IsBesideStrip(segment->start, startEdges[0], startEdges[1])) {
        return 0;
    }
    phVec4 endEdges[2];
    phVec4 endTangent;
    const uint32_t endTangents[2] = {phGuestAddress(&endTangent), 0};
    phCurves_Evaluate(phRibbon_Curves(ribbon), 2, endEdges, phBoundRibbon_FindCurveT(self, &segment->end, endSegment),
                      endTangents);
    if (IsBesideStrip(segment->end, endEdges[0], endEdges[1])) {
        return 0;
    }

    phVec4 startNormal;
    phVec4 endNormal;
    const float startDepth =
        phBoundRibbon_DepthBelow(self, &segment->start, &startEdges[0], &startEdges[1], &startTangent, &startNormal);
    const float endDepth =
        phBoundRibbon_DepthBelow(self, &segment->end, &endEdges[0], &endEdges[1], &endTangent, &endNormal);
    if (!(endDepth * startDepth < 0.0f)) {
        return 0;
    }
    if (hit != nullptr) {
        const float t = 1.0f - endDepth / (endDepth - startDepth);
        phSegmentHit_SetCommon(hit, t, phSelect(startDepth - endDepth, startDepth, endDepth), 0, ribbon->m_materialId,
                               startDepth < 0.0f);
        hit->m_position = segment->end * t + segment->start * (1.0f - t);
        hit->m_normal = phNormalize3(endNormal * t + startNormal * (1.0f - t));
    }
    return 1;
}

/** Slot 19 @ 0x822A2300 | size: 0x70. Only segments that come from above. Needs a hit. */
bool phBoundRibbon_TestSegment(void* self, const phSegment* segment, phSegmentHit* hit, float /* maxT */) {
    const int count = phGuestVCall<20, int>(self, segment, hit, static_cast<phSegmentHit*>(nullptr), 2.0f, -1.0f);
    return count == 1 && hit->m_startsOutside != 0;
}

// ── Spheres ─────────────────────────────────────────────────────────────────

/** Slot 21 @ 0x822A2420 | size: 0x190. Sets only the depth, position, normal and material of the hit. */
bool phBoundRibbon_TestSphere(void* self, const phVec4* centre, float radius, phSegmentHit* hit) {
    const phBoundRibbonLayout* ribbon = phLayout<phBoundRibbonLayout>(self);
    const int segment = phBoundRibbon_FindSegment(self, centre);
    if (!IsOnStrip(ribbon, segment)) {
        return false;
    }
    const float t = phBoundRibbon_FindCurveT(self, centre, segment);
    phVec4 left;
    phVec4 right;
    phVec4 tangent;
    phCurve_Evaluate(phRibbon_Curves(ribbon)[0], &left, -1, t, &tangent);
    phCurve_Evaluate(phRibbon_Curves(ribbon)[1], &right, -1, t);
    if (IsBesideStrip(*centre, left, right)) {
        return false;
    }
    phVec4 normal;
    const float depth = phBoundRibbon_DepthBelow(self, centre, &left, &right, &tangent, &normal);
    if (!(depth * depth <= radius * radius)) {
        return false;
    }
    if (hit != nullptr) {
        hit->m_depth = depth + radius;
        hit->m_position = *centre - normal * radius;
        hit->m_normal = -normal;
        hit->m_materialId = ribbon->m_materialId;
    }
    return true;
}

/**
 * @ 0x8229FD50 | size: 0x2E0
 *
 * Contact of a sphere that moves from `lastCentre` to `centre`: it touches the
 * surface at the end, or its centre went through it from above. `outZero`
 * only gets three zeros. The other results are left alone without a contact.
 */
bool phBoundRibbon_FindSphereContact(const void* self, const phVec4* lastCentre, const phVec4* centre, float radius,
                                     phVec4* outZero, phVec4* outOnSphere, float* outDepth, phVec4* outNormal,
                                     int32_t* outSegment) {
    const phBoundRibbonLayout* ribbon = phLayout<phBoundRibbonLayout>(self);
    outZero->x = 0.0f;
    outZero->y = 0.0f;
    outZero->z = 0.0f;

    const int segment = phBoundRibbon_FindSegment(self, centre);
    if (!IsOnStrip(ribbon, segment)) {
        return false;
    }
    const float t = phBoundRibbon_FindCurveT(self, centre, segment);
    phVec4 left;
    phVec4 right;
    phVec4 tangent;
    phCurve_Evaluate(phRibbon_Curves(ribbon)[0], &left, 0, t, &tangent);
    phCurve_Evaluate(phRibbon_Curves(ribbon)[1], &right, 0, t);
    if (IsBesideStrip(*centre, left, right)) {
        return false;
    }
    phVec4 normal;
    const float depth = phBoundRibbon_DepthBelow(self, centre, &left, &right, &tangent, &normal);
    if (!(depth * depth <= radius * radius)) {
        if (depth < 0.0f) {
            return false;
        }
        const int lastSegment = phBoundRibbon_FindSegment(self, lastCentre);
        if (!IsOnStrip(ribbon, lastSegment)) {
            return false;
        }
        const float lastT = phBoundRibbon_FindCurveT(self, lastCentre, lastSegment);
        phVec4 lastTangent;
        phVec4 lastNormal;
        phCurve_Evaluate(phRibbon_Curves(ribbon)[0], &left, 0, lastT, &lastTangent);
        phCurve_Evaluate(phRibbon_Curves(ribbon)[1], &right, 0, lastT);
        if (IsBesideStrip(*lastCentre, left, right) ||
            !(phBoundRibbon_DepthBelow(self, lastCentre, &left, &right, &lastTangent, &lastNormal) < 0.0f)) {
            return false;
        }
    }
    *outDepth = depth + radius;
    *outSegment = segment;
    *outOnSphere = *centre - normal * radius;
    *outNormal = -normal;
    return true;
}

/**
 * Slot 22 @ 0x822A25B0 | size: 0xB8
 *
 * The original writes the hit without a contact too, from locals that were
 * never set; here they are zero then.
 */
bool phBoundRibbon_TestMovingSphere(void* self, const phVec4* start, const phVec4* travel, float radius,
                                    float travelLength, phSegmentHit* hit, uint8_t /* firstContact */) {
    const phVec4 end = *travel * travelLength + *start;
    phVec4 zero;
    phVec4 position = {};
    phVec4 normal = {};
    float depth = 0.0f;
    int32_t segment = 0;
    const bool touches = phBoundRibbon_FindSphereContact(self, start, &end, radius, &zero, &position, &depth, &normal,
                                                         &segment);
    if (hit != nullptr) {
        hit->m_depth = depth;
        hit->m_part = static_cast<uint16_t>(segment);
        hit->m_position = position;
        hit->m_normal = normal;
        hit->m_materialId = phLayout<phBoundRibbonLayout>(self)->m_materialId;
    }
    return touches;
}

/**
 * @ 0x8229EF38 | size: 0x228
 *
 * Whether a sphere comes near the surface below a node of the box tree. With
 * `boxCorners` (eight points) a box has to reach into the slab of the node too.
 */
bool phBoundRibbon_NodeTouchesSphere(const void* self, const phVec4* centre, float radius, int index, int level,
                                     const phVec4* boxCorners) {
    const phBoundRibbonLayout* ribbon = phLayout<phBoundRibbonLayout>(self);
    const int node = phRibbonNode_Index(level, index);
    const phVec4& nodeCentre = phGuestPtr<const phVec4>(ribbon->m_pNodeCentres)[node];
    const phVec4 away = *centre - nodeCentre;
    const float reach = phGuestPtr<const float>(ribbon->m_pNodeRadii)[node] + radius;
    if (!(phDot3(away, away) <= reach * reach)) {
        return false;
    }
    const phVec4& normal = phGuestPtr<const phVec4>(ribbon->m_pNodeNormals)[node];
    const float offset = phGuestPtr<const float>(ribbon->m_pNodeOffsets)[node];
    const float halfHeight = phGuestPtr<const float>(ribbon->m_pNodeHalfHeights)[node];
    const float heightOverCentre = phDot3(away, normal);
    const float height = heightOverCentre - offset;
    const float slabReach = halfHeight + radius;
    if (height * height > slabReach * slabReach) {
        return false;
    }

    if (boxCorners != nullptr) {
        // The original projects the height again as if it were still the vector to the centre, so this reference
        // side is wrong unless the components of the normal add up to 1.
        const float reference = phDot3(phSplat(heightOverCentre), normal) - offset;
        bool touches = reference * reference < halfHeight * halfHeight;
        for (int i = 0; i < 8 && !touches; i++) {
            const float cornerHeight = phDot3(boxCorners[i] - nodeCentre, normal) - offset;
            touches = cornerHeight * cornerHeight < halfHeight * halfHeight ||
                      std::signbit(cornerHeight) != std::signbit(reference);
        }
        if (!touches) {
            return false;
        }
    }
    return level == ribbon->m_levelCount - 1 ||
           phBoundRibbon_NodeTouchesSphere(self, centre, radius, index * 2, level + 1, boxCorners) ||
           phBoundRibbon_NodeTouchesSphere(self, centre, radius, index * 2 + 1, level + 1, boxCorners);
}
