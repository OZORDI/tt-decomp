/**
 * ph_bound_sphere.cpp — rage::phBoundSphere.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_bound_load.hpp"
#include "ph_impact_list.hpp"
#include "ph_segment_tests.hpp"

/**
 * phIntersectSegmentSphere @ 0x8223DF98 | size: 0x180
 *
 * Intersects a segment with a sphere at the origin. `start` is the segment
 * start relative to the center. Returns the number of crossings stored:
 *   - start inside, end outside: 1, with the exit in `outNear`
 *   - start outside: 1 for the entry, or 2 with the exit in `outFar` when
 *     `nearOnly` is false and the exit also lies on the segment
 * Either output may be null.
 */
int phIntersectSegmentSphere(const phVec4* start, const phVec4* delta, float radiusSq, float* outNear, float* outFar,
                             bool nearOnly) {
    const float startSq = phDot3(*start, *start);
    const float along = phDot3(*start, *delta);
    const float lengthSq = phDot3(*delta, *delta);
    const float discriminant = fmaf(radiusSq - startSq, lengthSq, along * along);
    if (discriminant < 0.0f) {
        return 0;
    }

    if (startSq <= radiusSq) {
        const phVec4 end = *start + *delta;
        if (phDot3(end, end) <= radiusSq || lengthSq < 1e-12f) {  // @ 0x82079C58
            return 0;
        }
        if (outNear != nullptr) {
            *outNear = (sqrtf(discriminant) - along) / lengthSq;
        }
        return 1;
    }

    const float inverse = 1.0f / lengthSq;
    const float entry = -((sqrtf(discriminant) + along) * inverse);
    if (entry < 0.0f || entry > 1.0f) {
        return 0;
    }
    if (outNear != nullptr) {
        *outNear = entry;
    }
    if (nearOnly) {
        return 1;
    }
    const float exit = (sqrtf(discriminant) - along) * inverse;
    if (!(exit <= 1.0f)) {
        return 1;
    }
    if (outFar != nullptr) {
        *outFar = exit;
    }
    return 2;
}

/** Slot 37 @ 0x82295598 | size: 0xA8. Rebuilds the box and outer radius from m_radiusAboutCentroid. */
void phBoundSphere::CalculateExtents() {
    const float radius = m_radiusAboutCentroid;
    m_radiusAboutOrigin = radius;
    m_boxMax = phSplat(radius);
    m_boxMin = phSplat(-radius);
    if (m_hasCentroidOffset) {
        const phVec4 offset = m_centroidOffset;
        m_boxMax = m_boxMax + offset;
        m_boxMin = m_boxMin + offset;
        m_radiusAboutOrigin += phLengthFromSquare(phDot3(offset, offset));
    }
}

/** @ 0x822954C8 | size: 0x7C. The factory passes 1.0 in f1, which is not read. */
phBoundSphere::phBoundSphere() : m_radius(phSplat(1.0f)), m_materialId(0), m_reservedAfterMaterial() {
    m_type = PH_BOUND_SPHERE;
    m_radiusAboutCentroid = 1.0f;
    m_centroidOffset = {0.0f, 0.0f, 0.0f, 0.0f};
    phBoundSphere::CalculateExtents();
}

/** Slot 9 @ 0x82295678 | size: 0x30. Solid sphere, 2/5 m r^2 in every lane. */
phVec4 phBoundSphere::GetInertia(float mass) const {
    return phSplat(m_radiusAboutCentroid * m_radiusAboutCentroid * mass * 0.4f);  // @ 0x825C9A40
}

/** Slot 7 @ 0x82295548 | size: 0x50. The other shapes go through slot 6. */
void phBoundSphere::AddCentroidOffset(const phVec4* offset) {
    m_centroidOffset = *offset + m_centroidOffset;
    m_hasCentroidOffset = phAnyNonZero3(m_centroidOffset);
    CalculateExtents();
}

/**
 * Slot 18 @ 0x82295C70 | size: 0x158
 *
 * Tests a local-space point. If it is inside and `hit` is given, records how
 * to push it out: the surface point, the normal and the depth. At the exact
 * center the normal is +y and the depth the full radius.
 */
bool phBoundSphere::ContainsPoint(const phVec4* point, phSegmentHit* hit) {
    phVec4 local = *point;
    if (m_hasCentroidOffset) {
        local = local - m_centroidOffset;
    }
    const float radius = m_radiusAboutCentroid;
    const float distanceSq = phDot3(local, local);
    if (distanceSq > radius * radius) {
        return false;
    }
    if (hit == nullptr) {
        return true;
    }

    phVec4 normal = {0.0f, 1.0f, 0.0f, 0.0f};  // @ 0x825CB7A0
    float distance = 0.0f;
    if (distanceSq > 1e-6f) {  // @ 0x82079B10
        distance = sqrtf(distanceSq);
        normal = phDivide3(local, distance);
    }
    const float depth = radius - distance;
    hit->m_position = phAddScaled(*point, normal, depth);
    hit->m_normal = normal;
    hit->m_t = 0.0f;
    hit->m_depth = depth;
    hit->m_materialId = m_materialId;
    hit->m_reservedAfterMaterial = -1;
    hit->m_part = 0;
    hit->m_feature = 2;
    hit->m_startsOutside = 0;
    hit->m_compositePart = 0;
    return true;
}

/**
 * Slot 19 @ 0x82295DC8 | size: 0x1D4
 *
 * First entry of a local-space segment into the sphere. A segment that starts
 * inside does not hit, nor does one that enters at or beyond `maxT`. `hit` may
 * be null.
 */
bool phBoundSphere::TestSegment(const phSegment* segment, phSegmentHit* hit, float maxT) {
    phVec4 start = segment->start;
    if (m_hasCentroidOffset) {
        start = start - m_centroidOffset;
    }
    const float radiusSq = m_radiusAboutCentroid * m_radiusAboutCentroid;
    if (phDot3(start, start) < radiusSq) {
        return false;
    }

    const phVec4 delta = segment->end - segment->start;
    float t;
    if (phIntersectSegmentSphere(&start, &delta, radiusSq, &t, nullptr, true) <= 0 || !(t < maxT)) {
        return false;
    }
    if (hit != nullptr) {
        const phVec4 travelled = phRoundedScale(delta, t);
        hit->m_t = t;
        hit->m_part = 0;
        hit->m_feature = 2;
        hit->m_startsOutside = 1;
        hit->m_compositePart = 0;
        hit->m_materialId = m_materialId;
        hit->m_reservedAfterMaterial = -1;
        hit->m_position = segment->start + travelled;
        hit->m_normal = phNormalize3(start + travelled);
        const float behind = -phDot3(segment->end - hit->m_position, hit->m_normal);
        hit->m_depth = phSelect(behind, behind, 0.0f);
    }
    return true;
}

/** One crossing of a segment with the sphere. `start` is relative to the center. */
static void WriteCrossing(const phBoundSphere* sphere, const phSegment* segment, const phVec4& start,
                          const phVec4& delta, float t, uint8_t startsOutside, phSegmentHit* hit) {
    const phVec4 travelled = phRoundedScale(delta, t);
    phSegmentHit_SetCommon(hit, t, 0.0f, 0, sphere->m_materialId, startsOutside);
    hit->m_position = segment->start + travelled;
    hit->m_normal = phNormalize3(start + travelled);
}

/**
 * Slot 20 @ 0x82295FA0 | size: 0x360
 *
 * Both crossings of a local-space segment: `first` for one before `maxT`,
 * `last` for one after `minT`. Either may be null. With a single crossing both
 * are tried, but only `first` counts towards the result.
 */
int phBoundSphere::TestSegmentBothWays(const phSegment* segment, phSegmentHit* first, phSegmentHit* last,
                                       float maxT, float minT) {
    phVec4 start = segment->start;
    if (m_hasCentroidOffset) {
        start = start - m_centroidOffset;
    }
    const float radiusSq = m_radiusAboutCentroid * m_radiusAboutCentroid;
    const phVec4 delta = segment->end - segment->start;
    float tNear;
    float tFar;
    const int crossings = phIntersectSegmentSphere(&start, &delta, radiusSq, &tNear, &tFar, false);
    if (crossings <= 0) {
        return 0;
    }

    const uint8_t startsOutside = phDot3(start, start) > radiusSq;
    int hits = 0;
    if (tNear < maxT) {
        hits = 1;
        if (first != nullptr) {
            WriteCrossing(this, segment, start, delta, tNear, startsOutside, first);
        }
    }
    if (crossings == 2) {
        if (tFar > minT) {
            hits++;
            if (last != nullptr) {
                WriteCrossing(this, segment, start, delta, tFar, startsOutside, last);
            }
        }
    } else if (crossings == 1 && tNear > minT && last != nullptr) {
        WriteCrossing(this, segment, start, delta, tNear, startsOutside, last);
    }
    return hits;
}

/** Slots 21 and 24: a sphere of `radius` at `center` against the bound centered at `boundCenter`. */
static bool TestSphereAt(const phBoundSphere* sphere, const phVec4& center, const phVec4& relative, float radius,
                         phSegmentHit* hit) {
    const float distanceSq = phDot3(relative, relative);
    const float reach = sphere->m_radiusAboutCentroid + radius;
    if (!(reach * reach > distanceSq)) {
        return false;
    }
    if (hit != nullptr) {
        phVec4 normal = {0.0f, 1.0f, 0.0f, 0.0f};  // @ 0x825CB7A0
        float distance = 0.0f;
        if (distanceSq > 1e-12f) {  // @ 0x82079C58
            distance = sqrtf(distanceSq);
            normal = phDivide3(relative, distance);
        }
        const float depth = reach - distance;
        phSegmentHit_SetCommon(hit, 0.0f, depth, 0, sphere->m_materialId, depth < radius);
        hit->m_position = phSubtractScaled(center, normal, distance - sphere->m_radiusAboutCentroid);
        hit->m_normal = normal;
    }
    return true;
}

/** Slot 21 @ 0x82296300 | size: 0x134. Tests a sphere given in local space. */
bool phBoundSphere::TestSphere(const phVec4* center, float radius, phSegmentHit* hit) {
    phVec4 relative = *center;
    if (m_hasCentroidOffset) {
        relative = relative - m_centroidOffset;
    }
    return TestSphereAt(this, *center, relative, radius, hit);
}

/** Slot 24 @ 0x82296A10 | size: 0x124. Tests a sphere given in world space. */
bool phBoundSphere::TestWorldSphere(const phVec4* center, float radius, phSegmentHit* hit) {
    return TestSphereAt(this, *center, *center - m_worldCentroid, radius, hit);
}

/**
 * Slot 23 @ 0x82296B38 | size: 0x16C
 *
 * The world-space sphere test for vector registers: `center` and `radius` (a
 * splat) come in v1 and v2, and the depth goes out as a splat.
 */
bool phBoundSphere::TestWorldSphereVec(const phVec4* center, phVec4* outPosition, phVec4* outNormal,
                                       phVec4* outDepth, const phVec4* radius) {
    const phVec4 relative = *center - m_worldCentroid;
    const phVec4 reach = m_radius + *radius;
    const float distanceSq = phDot3(relative, relative);
    if (!(reach.x * reach.x > distanceSq && reach.y * reach.y > distanceSq && reach.z * reach.z > distanceSq)) {
        return false;
    }

    phVec4 normal = {0.0f, 1.0f, 0.0f, 0.0f};  // @ 0x825CB7A0
    phVec4 distance = phSplat(0.0f);
    if (distanceSq > 1e-12f) {
        distance = phLengthsFromSquare(distanceSq);
        normal = phDivide3(relative, distance.x);
    }
    *outDepth = reach - distance;
    *outNormal = normal;
    const phVec4 above = distance - m_radius;
    *outPosition = {-fmaf(normal.x, above.x, -center->x), -fmaf(normal.y, above.y, -center->y),
                    -fmaf(normal.z, above.z, -center->z), -fmaf(normal.w, above.w, -center->w)};
    return true;
}

/** A vector perpendicular to `axis`, from its smallest component. Not normalised. */
static phVec4 PerpendicularTo(const phVec4& axis) {
    if (axis.x <= axis.y && axis.x <= axis.z) {
        return {-fmaf(axis.z, axis.z, axis.y * axis.y), axis.x * axis.y, axis.z * axis.x, 0.0f};
    }
    if (axis.y <= axis.z) {
        return {axis.y * axis.x, -fmaf(axis.z, axis.z, axis.x * axis.x), axis.y * axis.z, 0.0f};
    }
    return {axis.z * axis.x, axis.z * axis.y, -fmaf(axis.y, axis.y, axis.x * axis.x), 0.0f};
}

/**
 * Slot 22 @ 0x82296438 | size: 0x5D4
 *
 * A sphere of `radius` that moves by `travel` (of length `travelLength`) from
 * `start`, in local space. With `firstContact` the hit is where the surfaces
 * first meet; otherwise it is the point of the path nearest to the center.
 */
bool phBoundSphere::TestMovingSphere(const phVec4* start, const phVec4* travel, float radius, float travelLength,
                                     phSegmentHit* hit, bool firstContact) {
    phVec4 from = *start;
    if (m_hasCentroidOffset) {
        from = from - m_centroidOffset;
    }
    float t = phSegment_NearestToOrigin(&from, travel);
    phVec4 nearest = phAddScaled(from, *travel, t);
    float distanceSq = phDot3(nearest, nearest);
    const float reach = m_radiusAboutCentroid + radius;
    if (distanceSq > reach * reach) {
        return false;
    }

    phVec4 normal;
    phVec4 position;
    float depth;
    if (distanceSq > 0.0f) {
        if (!firstContact) {
            if (hit == nullptr) {
                return true;
            }
            const float distance = sqrtf(distanceSq);
            depth = reach - distance;
            normal = phDivide3(nearest, distance);
            position = phSubtractScaled(nearest, normal, radius - depth);
        } else {
            if (!(travelLength > 1e-6f) || t <= 0.0f) {  // @ 0x82079B10
                return false;
            }
            const float inverse = 1.0f / travelLength;
            const phVec4 direction = *travel * inverse;
            if (t >= 1.0f) {
                // Nearest point of the whole line, not of the segment.
                t = -phDot3(from, direction) * inverse;
                nearest = phAddScaled(from, *travel, t);
                distanceSq = phDot3(nearest, nearest);
            }
            const float halfChordSq = phProduct(reach, reach) - distanceSq;
            const float halfChord = halfChordSq > 1e-6f ? sqrtf(halfChordSq) : 0.0f;
            depth = halfChord - fmaf(t, travelLength, -travelLength);
            if (depth > travelLength || depth < 0.0f) {
                return false;
            }
            if (hit == nullptr) {
                return true;
            }
            const phVec4 contact = phSubtractScaled(nearest, direction, halfChord);
            t = -fmaf(halfChord, inverse, -t);
            normal = phNormalize3(contact);
            position = phSubtractScaled(contact, normal, radius);
        }
    } else {
        // The path runs through the center.
        if (!firstContact) {
            if (hit == nullptr) {
                return true;
            }
            normal = {0.0f, 1.0f, 0.0f, 0.0f};
            phVec4 side = PerpendicularTo(*travel);
            side.w = nearest.w;
            if (phDot3(side, side) > 1e-6f) {
                // The original scales by the old value of hit->m_depth, not by the length of `side`.
                normal = side * (hit->m_depth == 0.0f ? 0.0f : 1.0f / sqrtf(hit->m_depth));
            }
            depth = reach;
        } else {
            if (!(travelLength > 1e-6f)) {
                return false;
            }
            depth = fmaf(1.0f - t, travelLength, m_radiusAboutCentroid) + radius;
            if (depth > travelLength) {
                return false;
            }
            if (hit == nullptr) {
                return true;
            }
            normal = phDivide3(*travel, -travelLength);
        }
        position = phAddScaled(nearest, normal, m_radiusAboutCentroid);
    }

    if (m_hasCentroidOffset) {
        position = position + m_centroidOffset;
    }
    phSegmentHit_SetCommon(hit, t, depth, 0, m_materialId, 0);
    hit->m_position = position;
    hit->m_normal = normal;
    return true;
}

/**
 * Slot 28 @ 0x82295898 | size: 0x3D4
 *
 * Contact between this sphere (object A) and a sphere (object B). First looks
 * for the moment of contact during the step, then for an overlap at its end.
 */
bool phBoundSphere::FindImpactsToSphere(phImpactListLayout* impacts) {
    const phMat44* matrixA = phGuestPtr<phMat44>(impacts->m_pMatrix[0]);
    const phMat44* matrixB = phGuestPtr<phMat44>(impacts->m_pMatrix[1]);
    const phBound* other = phGuestPtr<phBound>(impacts->m_pBound[1]);
    const float otherRadius = other->m_radiusAboutCentroid;

    const phVec4 separation = matrixB->row[3] - matrixA->row[3];
    phVec4 travel;
    phImpactList_RelativeTravel(matrixA, &impacts->m_lastMatrix[0], &impacts->m_lastMatrix[1].row[3], &separation,
                                &travel);
    phVec4 center = separation;
    if (other->m_hasCentroidOffset) {
        center = center + other->m_centroidOffset;
    }
    const phVec4 localCenter = phUnrotate(*matrixA, center);

    phSegmentHit hit;
    phSegmentHit_Reset(&hit);
    phVec4 positionB = {0.0f, 0.0f, 0.0f, 0.0f};
    bool found = false;
    const float travelSq = phDot3(travel, travel);
    if (travelSq > 1e-6f) {
        // `travel` is still in world axes here, although the test takes local ones.
        const phVec4 start = localCenter - travel;
        if (TestMovingSphere(&start, &travel, otherRadius, sqrtf(travelSq), &hit, true)) {
            const phVec4 direction = phNormalize3(travel);
            positionB = phAddScaled(hit.m_position, direction, hit.m_depth);
            hit.m_depth = -(phDot3(direction, hit.m_normal) * hit.m_depth);
            found = true;
        }
    }
    if (!found && TestSphere(&localCenter, otherRadius, &hit)) {
        positionB = phSubtractScaled(hit.m_position, hit.m_normal, hit.m_depth);
        found = true;
    }
    if (!found) {
        return false;
    }

    hit.m_normal = phVec4{0.0f, 0.0f, 0.0f, 0.0f} - hit.m_normal;
    phSegmentHit_ToWorld(&hit, matrixA);
    positionB = phTransformPoint(*matrixA, positionB);
    phImpactList_Add(impacts, &hit.m_position, &positionB, &hit.m_normal, hit.m_depth, PH_IMPACT_GENERAL, 0, 0, nullptr,
                     0);
    return true;
}

/** Slot 36, Load_v110 @ 0x822956A8 | size: 0x1B4 */
bool phBoundSphere::Load_v110(void* tokenizer) {
    const float radius = phBoundLoad_NamedFloat(tokenizer);
    m_radiusAboutCentroid = radius;
    m_radius = phSplat(radius);
    CalculateExtents();
    phBoundLoad_Centroids(this, tokenizer);
    if (phBoundLoad_MaterialCount(tokenizer) > 0) {
        m_materialId = phBound_LoadMaterial(tokenizer);
    }
    return true;
}

/** Slot 11 @ 0x82295478 | size: 0x20 */
const rage::phMaterial* phBoundSphere::GetMaterial(int /*index*/) const {
    return phBound_GetMaterial(m_materialId);
}

/** Slot 12 @ 0x82295498 | size: 0x8 */
uint32_t phBoundSphere::GetMaterialId(int /*index*/) const {
    return m_materialId;
}

/** Slot 13 @ 0x822954A0 | size: 0x8 */
void phBoundSphere::SetMaterial(uint32_t materialId) {
    m_materialId = materialId;
}

/** Slot 8 @ 0x822954A8 | size: 0x1C */
float phBoundSphere::GetVolume() const {
    const float radius = m_radiusAboutCentroid;
    return radius * radius * radius * 4.1887903f;  // 4/3 pi @ 0x82079C30
}

/** Slot 33 @ 0x82295860 | size: 0x34 */
float phBoundSphere::GetReach(const phVec4* direction, bool fromCentroid) const {
    return fromCentroid ? m_radiusAboutCentroid : phDot3(m_centroidOffset, *direction) + m_radiusAboutCentroid;
}
