/**
 * ph_bound_polygon.cpp — polygons of the polyhedral bounds, and the smallest
 * enclosing sphere of a vertex list.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_bound_layout.hpp"
#include "ph_bound_load.hpp"
#include "ph_segment_tests.hpp"
#include "rage/debug_log.h"

/**
 * phPolygon::Reset @ 0x8221FD78 | size: 0x58
 *
 * Polygon constructor: zero normal, area and vertices, and no neighbors. Does
 * nothing while the global byte is set (resources loaded in place keep their
 * contents).
 */
void phPolygon::Reset() {
    if (g_physicsDisabled != 0) {
        return;
    }

    for (int i = 0; i < 4; i++) {
        m_vertex[i] = 0;
        m_neighbor[i] = 0xFFFF;
    }
    m_normal[0] = 0.0f;
    m_normal[1] = 0.0f;
    m_normal[2] = 0.0f;
    m_area = 0.0f;
}

/** phPolygon::SetQuad @ 0x8221FDF0 | size: 0x1C — makes a quad and computes its normal */
void phPolygon::SetQuad(uint16_t v0, uint16_t v1, uint16_t v2, uint16_t v3, const phVec4* vertices) {
    m_vertex[0] = v0;
    m_vertex[1] = v1;
    m_vertex[2] = v2;
    m_vertex[3] = v3;
    ComputeNormalAndArea(vertices);
}

/** phPolygon::SetTriangle @ 0x8221FDD0 | size: 0x20 — makes a triangle and computes its normal */
void phPolygon::SetTriangle(uint16_t v0, uint16_t v1, uint16_t v2, const phVec4* vertices) {
    SetQuad(v0, v1, v2, 0, vertices);
}

/** phPolygon::CopyFrom @ 0x8221FE10 | size: 0x34 — copies a polygon */
void phPolygon::CopyFrom(const phPolygon* source) {
    memcpy(this, source, sizeof(phPolygon));
}

/**
 * phPolygon::ComputeNormalAndArea @ 0x8221FE48 | size: 0x278
 *
 * Fills the normal and the area from the vertex indices already in place. The
 * material index is preserved. A fourth index of 0 means a triangle.
 */
void phPolygon::ComputeNormalAndArea(const phVec4* vertices) {
    const uint8_t material = GetMaterialIndex();
    const phVec4& v0 = vertices[m_vertex[0]];
    const phVec4& v1 = vertices[m_vertex[1]];
    const phVec4& v2 = vertices[m_vertex[2]];

    phVec4 normal = phCross3(v2 - v1, v0 - v1);
    const float crossSq = phDot3(normal, normal);

    // Very small polygons are scaled up before the length is taken.
    if (crossSq < 1e-5f) {                                    // @ 0x8202D18C
        normal = normal * (crossSq > 1e-7f ? 10.0f : 1000.0f);  // @ 0x82079FAC, 0x825C8A50, 0x8202D16C
    }
    normal = phNormalize3(normal);
    m_normal[0] = normal.x;
    m_normal[1] = normal.y;
    m_normal[2] = normal.z;

    const float normalSq = phDot3(normal, normal);
    if (normalSq < 0.999f * 0.999f || normalSq > 1.001f * 1.001f) {  // @ 0x82079FA8, 0x82079FA4
        rage_DebugLog("Normal calculation failed!  Polygon AreaSq: %f, Normal: <%f, %f, %f>",
                      static_cast<double>(crossSq), static_cast<double>(normal.x), static_cast<double>(normal.y),
                      static_cast<double>(normal.z));
    }

    float area = 0.5f * sqrtf(crossSq);
    if (m_vertex[3] != 0) {
        const phVec4& v3 = vertices[m_vertex[3]];
        const phVec4 cross = phCross3(v0 - v3, v2 - v3);
        area = fmaf(phLengthFromSquare(phDot3(cross, cross)), 0.5f, area);
    }
    m_area = area;
    SetMaterialIndex(material);
}

// ── Smallest enclosing sphere ───────────────────────────────────────────────
//
// Welzl's algorithm with move-to-front. Radii are slightly enlarged so that a
// supporting point does not fail its own containment test.

static const float kPairRadiusScale = 0.5001f;    // @ 0x82079F80
static const float kSphereRadiusScale = 1.0002f;  // @ 0x8202CE48
static const float kDegenerate = 1e-12f;          // @ 0x82079C58

/**
 * phSphere_Through3 @ 0x822B6B20 | size: 0x27C
 *
 * Smallest sphere through three points: their circumcircle's center.
 *
 * Deviation: for collinear points the original loops, adding a random offset
 * to both edges on each pass, but it never recomputes the cross product that
 * it tests, so it cannot leave the loop. Here the points are displaced by a
 * fixed offset instead and the cross product is recomputed.
 */
void phSphere_Through3(phVec4* outCenter, float* outRadius, const phVec4* p0, const phVec4* p1, const phVec4* p2) {
    phVec4 a = *p1 - *p0;
    phVec4 b = *p2 - *p0;
    phVec4 normal = phCross3(a, b);
    float denominator = 2.0f * phDot3(normal, normal);
    if (fabsf(denominator) <= kDegenerate) {
        a = a + phVec4{0.05f, 0.0f, 0.0f, 0.0f};
        b = b + phVec4{0.0f, 0.05f, 0.05f, 0.0f};
        normal = phCross3(a, b);
        denominator = 2.0f * phDot3(normal, normal);
    }

    const phVec4 offset =
        phDivide3(phCross3(normal, a) * phDot3(b, b) + phCross3(b, normal) * phDot3(a, a),
                  denominator);
    const float radiusSq = phDot3(offset, offset);
    *outRadius = radiusSq * rage::RefinedInverseRoot(radiusSq) * kSphereRadiusScale;
    *outCenter = offset + *p0;
}

/**
 * phSphere_Through4 @ 0x822B6DA0 | size: 0x254
 *
 * Circumsphere of a tetrahedron. A flat one has its last point pushed off the
 * plane of the other three first.
 */
void phSphere_Through4(phVec4* outCenter, float* outRadius, const phVec4* p0, const phVec4* p1, const phVec4* p2,
                       const phVec4* p3) {
    const phVec4 a = *p1 - *p0;
    const phVec4 b = *p2 - *p0;
    phVec4 c = *p3 - *p0;
    const phVec4 aCrossB = phCross3(a, b);
    // The determinant a . (b x c), in the order in which the original multiplies it out.
    const auto tripleProduct = [&] {
        const float x = fmaf(c.z, b.y, -(c.y * b.z));
        const float y = fmaf(a.y, c.z, -(a.z * c.y));
        const float z = fmaf(a.y, b.z, -(a.z * b.y));
        return fmaf(z, c.x, fmaf(x, a.x, -(y * b.x)));
    };
    float denominator = 2.0f * tripleProduct();
    if (fabsf(denominator) <= kDegenerate) {
        c = c + aCrossB * 0.1f;  // @ 0x8202CFE8
        denominator = 2.0f * tripleProduct();
    }

    const phVec4 offset =
        phDivide3(aCrossB * phDot3(c, c) + phCross3(c, a) * phDot3(b, b) +
                      phCross3(b, c) * phDot3(a, a),
                  denominator);
    const float radiusSq = phDot3(offset, offset);
    *outRadius = radiusSq * rage::RefinedInverseRoot(radiusSq) * kSphereRadiusScale;
    *outCenter = offset + *p0;
}

/**
 * phSphere_EncloseRecursive @ 0x822B6FF8 | size: 0x210
 *
 * points[-1] .. points[-supportCount] lie on the sphere; the first `count`
 * entries must end up inside it. Reorders `points`.
 */
void phSphere_EncloseRecursive(phVec4* center, float* radius, const phVec4** points, uint32_t count,
                               uint32_t supportCount) {
    switch (supportCount) {
        case 0:
            *radius = 0.0f;
            *center = phSplat(0.0f);
            break;
        case 1:
            *radius = 0.0f;
            *center = *points[-1];
            break;
        case 2: {
            const phVec4 difference = *points[-1] - *points[-2];
            *center = (*points[-2] + *points[-1]) * 0.5f;
            center->w = 0.0f;
            const float lengthSq = phDot3(difference, difference);
            *radius = lengthSq * rage::RefinedInverseRoot(lengthSq) * kPairRadiusScale;
            break;
        }
        case 3:
            phSphere_Through3(center, radius, points[-1], points[-2], points[-3]);
            break;
        default:
            phSphere_Through4(center, radius, points[-1], points[-2], points[-3], points[-4]);
            return;
    }

    for (uint32_t i = 0; i < count; i++) {
        const phVec4* point = points[i];
        const phVec4 offset = *center - *point;
        if (phDot3(offset, offset) >= *radius * *radius) {
            for (uint32_t j = i; j > 0; j--) {
                points[j] = points[j - 1];
            }
            points[0] = point;
            phSphere_EncloseRecursive(center, radius, points + 1, i, supportCount + 1);
        }
    }
}

/** phSphere_Enclose @ 0x822B7208 | size: 0x7C */
void phSphere_Enclose(phVec4* center, float* radius, const phVec4* points, uint32_t count) {
    // The original puts this list on the stack as well.
    const phVec4** list = static_cast<const phVec4**>(__builtin_alloca(count * sizeof(const phVec4*) + 1));
    for (uint32_t i = 0; i < count; i++) {
        list[i] = &points[i];
    }
    phSphere_EncloseRecursive(center, radius, list, count, 0);
}

/** @ 0x822B7288 | size: 0x1BC */
void phBoundPolyhedron::ComputeSphereAndBox(phVec4* outCenter, float* outRadius, phVec4* outMin,
                                            phVec4* outMax) const {
    const int count = static_cast<int>(m_vertexCount);
    phVec4 low = phSplat(0.0f);
    phVec4 high = phSplat(0.0f);

    if (count > 0) {
        const phVec4* vertices = phGuestPtr<const phVec4>(m_pVertices);
        low = high = vertices[0];
        for (int i = 1; i < count; i++) {
            const phVec4& v = vertices[i];
            low.x = v.x < low.x ? v.x : low.x;
            low.y = v.y < low.y ? v.y : low.y;
            low.z = v.z < low.z ? v.z : low.z;
            high.x = v.x > high.x ? v.x : high.x;
            high.y = v.y > high.y ? v.y : high.y;
            high.z = v.z > high.z ? v.z : high.z;
        }
        phSphere_Enclose(outCenter, outRadius, vertices, static_cast<uint32_t>(count));
    } else {
        outCenter->x = outCenter->y = outCenter->z = 0.0f;
        *outRadius = 0.0f;
    }

    if (outMin != nullptr) {
        outMin->x = low.x;
        outMin->y = low.y;
        outMin->z = low.z;
    }
    if (outMax != nullptr) {
        outMax->x = high.x;
        outMax->y = high.y;
        outMax->z = high.z;
    }
}

/** Whether a line crosses a triangle: against its normal, or from either side if `twoSided`. */
static bool CrossesTriangle(const phVec4& start, const phVec4& delta, const phVec4& v0, const phVec4& v1,
                            const phVec4& v2, bool twoSided, bool* isParallel) {
    const phVec4 side1 = v1 - v0;
    const phVec4 side2 = v2 - v0;
    const phVec4 across = phCross3(delta, side2);
    float determinant = phDot3(side1, across);
    float sign = 1.0f;
    if (twoSided && !(determinant > 0.0f)) {
        determinant = -determinant;
        sign = -1.0f;
    }
    *isParallel = determinant < 7.62939453e-06f;  // 2^-17
    if (*isParallel) {
        return false;
    }
    const phVec4 fromCorner = start - v0;
    const float u = phDot3(fromCorner, across) * sign;
    if (u < 0.0f || u > determinant) {
        return false;
    }
    const float v = phDot3(delta, phCross3(fromCorner, side1)) * sign;
    return !(v < 0.0f) && !(v + u > determinant);
}

static bool CrossesPolygon(const phPolygon* polygon, const phVec4* vertices, const phVec4* start,
                           const phVec4* end, bool twoSided) {
    const phVec4& v0 = vertices[polygon->m_vertex[0]];
    const phVec4& v2 = vertices[polygon->m_vertex[2]];
    const phVec4 delta = *end - *start;
    bool isParallel;
    if (CrossesTriangle(*start, delta, v0, vertices[polygon->m_vertex[1]], v2, twoSided, &isParallel)) {
        return true;
    }
    if (isParallel || polygon->m_vertex[3] == 0) {
        return false;
    }
    return CrossesTriangle(*start, delta, v0, v2, vertices[polygon->m_vertex[3]], twoSided, &isParallel);
}

/**
 * phPolygon::LineEnters @ 0x822203C8 | size: 0x1E4
 *
 * Whether the line through two points passes through a polygon against its
 * normal. The points only give the direction; where they lie does not matter.
 */
bool phPolygon::LineEnters(const phVec4* vertices, const phVec4* start,
                                const phVec4* end) const {
    return CrossesPolygon(this, vertices, start, end, false);
}

/** phPolygon::LineCrosses @ 0x822205B0 | size: 0x238. The same from either side. */
bool phPolygon::LineCrosses(const phVec4* vertices, const phVec4* start,
                                 const phVec4* end) const {
    return CrossesPolygon(this, vertices, start, end, true);
}
