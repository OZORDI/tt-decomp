/**
 * ph_bound_tapered_capsule.cpp — rage::phBoundTaperedCapsule: two balls of
 * different radius on the local y axis, joined by a cone.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_bound_load.hpp"
#include "ph_capsule_impacts.hpp"

/** @ 0x8233A910 | size: 0xF0 */
void phBoundTaperedCapsule::SetDimensions(float radiusA, float radiusB, float length) {
    const float sine = (radiusA - radiusB) / length;
    m_radiusA = phSplat(radiusA);
    m_radiusB = phSplat(radiusB);
    m_length = phSplat(length);
    m_radiusAboutCentroid = length * 0.5f + LargerRadius();
    m_taperSine = phSplat(sine);
    m_taperCosine = phSplat(sqrtf(1.0f - sine * sine));
    m_centroidOffset = {0.0f, 0.0f, 0.0f, 0.0f};
    CalculateExtents();
}

/**
 * Slot 3 @ 0x8233AB98 | size: 0x19C
 *
 * World-space centroid, end centers and axis. A zero length gives a NaN axis.
 */
void phBoundTaperedCapsule::UpdateWorldSpace(const phMat44* matrix) {
    if (!m_updatesWorldSpace) {
        return;
    }
    phBound::UpdateWorldSpace(matrix);

    phVec4 endA = m_centroidOffset;
    phVec4 endB = m_centroidOffset;
    endA.y -= m_length.x * 0.5f;
    endB.y += m_length.x * 0.5f;
    m_worldEndA = phTransformPoint(*matrix, endA);
    m_worldEndB = phTransformPoint(*matrix, endB);
    const phVec4 axis = m_worldEndB - m_worldEndA;
    m_worldAxis = axis * phEstimateReciprocalRoot(phDot3(axis, axis));
}

/** Slot 9 @ 0x8233AD38 | size: 0x10 */
phVec4 phBoundTaperedCapsule::GetInertia(float mass) const {
    phVec4 inertia;
    phBound_CapsuleInertia(mass, m_radiusA.x, m_length.x, &inertia);
    return inertia;
}

/** Slot 33 @ 0x8233AD48 | size: 0x5C. Reach along `direction`; `fromCentroid` leaves the offset out. */
float phBoundTaperedCapsule::GetReach(const phVec4* direction, bool fromCentroid) const {
    const float reach = m_length.x * fabsf(direction->y) * 0.5f + LargerRadius();
    return fromCentroid ? reach : phDot3(m_centroidOffset, *direction) + reach;
}

// ── Local-space tests, as for the plain capsule ─────────────────────────────

/**
 * @ 0x8233C0F8 | size: 0xC8
 *
 * Tests a point in the capsule's own frame. On the side the original's radius
 * changes the wrong way: it grows from the tangent circle of end A towards end B
 * if end A is the larger one.
 */
bool phBoundTaperedCapsule::ContainsPointInFrame(const phVec4* point) const {
    const float radiusA = m_radiusA.x;
    const float radiusB = m_radiusB.x;
    const float sine = m_taperSine.x;
    const float halfLength = m_length.x * 0.5f;
    const float sideStart = fmaf(sine, radiusA, -halfLength);
    const float sideEnd = fmaf(sine, radiusB, m_length.x) - halfLength;
    if (point->y < sideStart) {
        const float y = point->y + halfLength;
        return fmaf(y, y, fmaf(point->x, point->x, point->z * point->z)) <= radiusA * radiusA;
    }
    if (point->y > sideEnd) {
        const float y = point->y - halfLength;
        return fmaf(y, y, fmaf(point->z, point->z, point->x * point->x)) <= radiusB * radiusB;
    }
    const float radius = fmaf(point->y - sideStart, sine, m_taperCosine.x * radiusA);
    return fmaf(point->z, point->z, point->x * point->x) <= radius * radius;
}

template <>
struct phCapsuleTraits<phBoundTaperedCapsule> {
    static constexpr bool kMeasuresTravelOfA = false;

    static float& Radius(phBoundTaperedCapsule* capsule) { return capsule->m_radiusA.x; }
    static float Radius(const phBoundTaperedCapsule* capsule) { return capsule->m_radiusA.x; }
    static uint32_t HitMaterial(const phBoundTaperedCapsule*) { return 0; }  // not m_materialId
};

/** @ 0x8233C1C0 | size: 0x4D0. As for a plain capsule. */
int phBoundTaperedCapsule::ClipSegment(const phVec4* start, const phVec4* end, float* outNear, float* outFar,
                                       float* outAlongNear, float* outAlongFar, int* outPartNear,
                                       int* outPartFar) const {
    return phCapsule_ClipSegment(this, start, end, outNear, outFar, outAlongNear, outAlongFar, outPartNear,
                                 outPartFar);
}

/** @ 0x8233C690 | size: 0xD0 */
phVec4 phBoundTaperedCapsule::GetNormalAt(const phVec4* point, int part) const {
    return phCapsule_NormalAt(this, point, part);
}

/** Slot 18 @ 0x8233B020 | size: 0x1D8. Tests a local-space point; `hit` gets how to push it out. */
bool phBoundTaperedCapsule::ContainsPoint(const phVec4* point, phSegmentHit* hit) {
    return phCapsule_ContainsPoint(this, point, hit);
}

/** Where a path first meets the endless double cone around the y axis. The caller checks the height. */
static bool ClipToCone(const phVec4& start, const phVec4& delta, float apexY, float slope, float* outT) {
    const float squash = phProduct(slope, slope) + 1.0f;
    const phVec4 fromApex = {start.x, start.y - apexY, start.z, 0.0f};
    const float steepness = squash * delta.y;
    const float a = -fmaf(delta.y, steepness, -phDot3(delta, delta));
    const float halfB = -fmaf(fromApex.y, steepness, -phDot3(fromApex, delta));
    const float c = -fmaf(squash * fromApex.y, fromApex.y, -phDot3(fromApex, fromApex));
    const float b = halfB * 2.0f;
    const float discriminant = phProduct(b, b) - phProduct(c, a) * 4.0f;
    if (discriminant < 0.0f) {
        return false;
    }
    const float root = sqrtf(discriminant);
    const float first = (root - b) / (a * 2.0f);
    const float second = (-b - root) / (a * 2.0f);
    // The smaller one that is not negative.
    const float high = phSelect(first, first, second);
    const float low = phSelect(second, second, high);
    *outT = phSelect(high - low, low, high);
    return true;
}

/**
 * Slot 19 @ 0x8233B1F8 | size: 0x500
 *
 * First entry of a local-space segment, before `maxT`. Tests the ball at end A,
 * the ball at end B and then the cone between them; without a taper the plain
 * capsule. `hit` may be null. For the normal the original uses the point before
 * the centroid offset is subtracted.
 */
bool phBoundTaperedCapsule::TestSegment(const phSegment* segment, phSegmentHit* hit, float maxT) {
    const phVec4 start = ToCapsuleFrame(this, segment->start);
    const phVec4 end = ToCapsuleFrame(this, segment->end);
    const phVec4 delta = end - start;
    const float halfLength = m_length.x * 0.5f;
    const phVec4& taper = m_taperSine;

    float t = maxT;
    float far;
    int part = -1;
    float slope = 0.0f;  // of the normal of the side
    if (taper.x == 0.0f && taper.y == 0.0f && taper.z == 0.0f) {
        float along, alongFar;
        int partFar;
        if (ClipSegment(&start, &end, &t, &far, &along, &alongFar, &part, &partFar) ==
            0) {
            return false;
        }
    } else {
        // The side runs between the circles where the cone touches the balls.
        const float sine = taper.x;
        const float cosine = m_taperCosine.x;
        const float radiusA = m_radiusA.x;
        const float radiusB = m_radiusB.x;
        const float sideStart = fmaf(sine, radiusA, -halfLength);
        const float sideEnd = fmaf(sine, radiusB, m_length.x) - halfLength;

        const phVec4 fromA = {start.x, start.y + halfLength, start.z, 0.0f};
        const phVec4 fromB = {start.x, start.y - halfLength, start.z, 0.0f};
        if (phIntersectSegmentSphere(&fromA, &delta, radiusA * radiusA, &t, &far, false) > 0 && t <= maxT &&
            fmaf(1.0f - t, start.y, end.y * t) < sideStart) {
            part = 0;
        } else if (phIntersectSegmentSphere(&fromB, &delta, radiusB * radiusB, &t, &far, false) > 0 && t <= maxT &&
                   fmaf(1.0f - t, start.y, end.y * t) > sideEnd) {
            part = 1;
        } else {
            part = 2;
            slope = sine / cosine;
            const float apexY = fmaf(cosine / sine, cosine * (sine >= 0.0f ? radiusB : radiusA),
                                     sine >= 0.0f ? sideEnd : sideStart);
            if (!ClipToCone(start, delta, apexY, slope, &t)) {
                return false;
            }
            const float y = fmaf(delta.y, t, start.y);
            if (y < sideStart || y > sideEnd) {
                return false;
            }
        }
    }
    if (!(t >= 0.0f && t <= 1.0f) || !(t < maxT)) {
        return false;
    }

    if (hit != nullptr) {
        const phVec4 travelled = (segment->end - segment->start) * t;
        const phVec4 position = segment->start + travelled;
        phVec4 normal = position;
        if (part == 2) {
            normal.y = sqrtf(fmaf(position.x, position.x, position.z * position.z)) * slope;
            normal.w = start.w;
        } else if (part == 1) {
            normal.y -= halfLength;
        } else {
            normal.y += halfLength;
        }
        if (phDot3(normal, travelled) > 0.0f) {
            return false;  // on the way out
        }
        normal = normal * phEstimateReciprocalRoot(phDot3(normal, normal));
        const float behind = phDot3(position - segment->end, normal);
        phSegmentHit_SetCommon(hit, t, phSelect(-behind, 0.0f, behind), static_cast<uint16_t>(part), 0, 1);
        hit->m_position = position;
        hit->m_normal = normal;
    }
    return true;
}

/**
 * One crossing of a segment, for slot 20. `travelled` leads there from `from`, an end in the capsule's frame,
 * and `fromEnd` from the end of the segment.
 * Returns how far the end of the segment is behind the crossing, along the normal and negative.
 */
static float WriteCrossing(const phBoundTaperedCapsule* capsule, const phVec4& from, const phVec4& position,
                          const phVec4& travelled, const phVec4& fromEnd, float t, int part, uint8_t startsOutside,
                          float sideW, phSegmentHit* hit) {
    const phVec4 local = from + travelled;
    const phVec4 normal = phCapsule_NormalAt(capsule, &local, part, sideW);
    const float depth = phDot3(fromEnd, normal);
    phSegmentHit_SetCommon(hit, t, fabsf(depth), static_cast<uint16_t>(part), 0, startsOutside);
    hit->m_position = position;
    hit->m_normal = normal;
    return depth;
}

/**
 * Slot 20 @ 0x8233ADA8 | size: 0x278
 *
 * Both crossings of a local-space segment with the plain capsule: the first in
 * `first`, a second one in `last`. Without `first`, `last` is not written and the
 * result is at most 1. The limits of the other bounds are ignored. Nothing is
 * found if both ends are inside.
 */
int phBoundTaperedCapsule::TestSegmentBothWays(const phSegment* segment, phSegmentHit* first, phSegmentHit* last,
                                               float /*maxT*/, float /*minT*/) {
    const phVec4 start = ToCapsuleFrame(this, segment->start);
    const phVec4 end = ToCapsuleFrame(this, segment->end);
    if (ContainsPointInFrame(&start) &&
        ContainsPointInFrame(&end)) {
        return 0;
    }
    float tNear, tFar, alongNear, alongFar;
    int partNear, partFar;
    const int crossings = ClipSegment(&start, &end, &tNear, &tFar, &alongNear, &alongFar, &partNear,
                                      &partFar);
    if (crossings == 0) {
        return 0;
    }
    if (first == nullptr) {
        return 1;
    }
    const phVec4 travelled = (segment->end - segment->start) * tNear;
    const phVec4 position = segment->start + travelled;
    // The normal of the second crossing gets what this returns as its w, before it is scaled.
    const float sideW = WriteCrossing(this, start, position, travelled, position - segment->end, tNear, partNear, 1,
                                      0.0f, first);
    if (crossings == 1 || last == nullptr) {
        return 1;
    }
    const phVec4 back = (segment->start - segment->end) * (1.0f - tFar);
    WriteCrossing(this, end, back + segment->end, back, back, tFar, partFar, 0, sideW, last);
    return 2;
}

/** Slot 21 @ 0x8233B6F8 | size: 0x1C0. Tests a sphere given in local space. */
bool phBoundTaperedCapsule::TestSphere(const phVec4* center, float radius, phSegmentHit* hit) {
    return phCapsule_TestSphere(this, center, radius, hit);
}

/** Slot 22 @ 0x8233BC28 | size: 0x4D0. Tests a moving sphere. */
bool phBoundTaperedCapsule::TestMovingSphere(const phVec4* start, const phVec4* travel, float radius,
                                             float travelLength, phSegmentHit* hit, bool firstContact) {
    return phCapsule_TestMovingSphere(this, start, travel, radius, travelLength, hit, firstContact);
}

// ── World-space sphere tests ────────────────────────────────────────────────

/** The part of the shape that is nearest to a sphere, for slots 23 and 24. */
struct TaperedCapsuleReach {
    float along;         // place on the axis, from end A
    float reach;         // largest distance from the axis at which the sphere touches
    bool  beforeSide;    // the sphere is at the ball of end A
};

static inline float RoundTwice(float a, float b, float c) {
    return phProduct(a, b) + c;
}

/**
 * `along` is where the center of the sphere is along the axis. For the two balls
 * the original forgets to add the radius of the sphere to `reach`. The two callers
 * round differently: `MultiplyAdd` is a * b + c with one rounding or with two.
 */
template <float MultiplyAdd(float, float, float)>
static TaperedCapsuleReach ReachAt(const phBoundTaperedCapsule* capsule, float along, float radius) {
    const float sine = capsule->m_taperSine.x;
    const float length = capsule->m_length.x;
    const float radiusA = capsule->m_radiusA.x + radius;
    const float sideStart = phProduct(sine, radiusA);
    const float sideEnd = MultiplyAdd(capsule->m_radiusB.x + radius, sine, length);
    if (along - sideStart < 0.0f) {
        return {0.0f, capsule->m_radiusA.x, true};
    }
    if (along - sideEnd < 0.0f) {
        return {along, -MultiplyAdd(along - sideStart, sine, -phProduct(radiusA, capsule->m_taperCosine.x)), false};
    }
    return {length, capsule->m_radiusB.x, false};
}

/** Slot 24 @ 0x8233B8B8 | size: 0x190. Tests a sphere given in world space. The part is not set. */
bool phBoundTaperedCapsule::TestWorldSphere(const phVec4* center, float radius, phSegmentHit* hit) {
    const TaperedCapsuleReach part =
        ReachAt<fmaf>(this, phDot3(*center - m_worldEndA, m_worldAxis), radius);
    const phVec4 onAxis = phAddScaled(m_worldEndA, m_worldAxis, part.along);
    const float distanceSq = phDot3(onAxis - *center, onAxis - *center);
    if (!(part.reach * part.reach - distanceSq >= 0.0f)) {
        return false;
    }
    if (hit != nullptr) {
        // At the side, and also at the ball of end B, the normal leans by the taper.
        const float distance = sqrtf(distanceSq);
        const float lean = part.beforeSide ? 0.0f : m_taperSine.x;
        const float depth = part.reach - phProduct(distance, part.beforeSide ? 1.0f : m_taperCosine.x);
        phVec4 normal = phAddScaled(*center - onAxis, m_worldAxis, phProduct(distance, lean));
        normal = normal * phEstimateReciprocalRoot(phDot3(normal, normal));
        phSegmentHit_SetCommon(hit, 0.0f, depth, 0xFFFF, 0, depth < radius);
        hit->m_position = phSubtractScaled(*center, normal, radius - depth);
        hit->m_normal = normal;
    }
    return true;
}

/**
 * Slot 23 @ 0x8233BA48 | size: 0x1E0
 *
 * The world-space sphere test for vector registers: `center` and `radius` (a
 * splat) come in v1 and v2, and the depth goes out as a splat.
 */
bool phBoundTaperedCapsule::TestWorldSphereVec(const phVec4* center, phVec4* outPosition, phVec4* outNormal,
                                               phVec4* outDepth, const phVec4* radius) {
    const TaperedCapsuleReach part =
        ReachAt<RoundTwice>(this, phDot3(m_worldAxis, *center - m_worldEndA), radius->x);
    const phVec4 onAxis = phAddScaled(m_worldEndA, m_worldAxis, part.along);
    const float distanceSq = phDot3(onAxis - *center, onAxis - *center);
    if (!(part.reach * part.reach >= distanceSq)) {
        return false;
    }
    const float distance = phLengthFromSquare(distanceSq);
    const float lean = part.beforeSide ? 0.0f : m_taperSine.x;
    const float depth = part.reach - phProduct(distance, part.beforeSide ? 1.0f : m_taperCosine.x);
    phVec4 normal = phAddScaled(*center - onAxis, m_worldAxis, phProduct(lean, distance));
    const float recip = phEstimateReciprocalRoot(phDot3(normal, normal));
    normal = normal * recip;
    // The fourth lane always takes the way of end A, without lean and distance.
    normal.w = (center->w - m_worldEndA.w) * recip;
    *outDepth = {depth, depth, depth, m_radiusA.w};
    *outPosition = phSubtractScaled(*center, normal, radius->x - depth);
    outPosition->w = phSubtractScaled(*center, normal, radius->w - m_radiusA.w).w;
    *outNormal = normal;
    return true;
}

// ── Contacts ────────────────────────────────────────────────────────────────

/** Slot 28 @ 0x8233C760 | size: 0x4F0. Contact between this capsule (object A) and a sphere (object B). */
bool phBoundTaperedCapsule::FindImpactsToSphere(phImpactListLayout* impacts) {
    return phCapsule_FindImpactsToSphere(this, impacts);
}

/** Slot 29 @ 0x8233CC50 | size: 0x1A38. Contacts between this capsule (object A) and a plain one (object B). */
bool phBoundTaperedCapsule::FindImpactsToCapsule(phImpactListLayout* impacts) {
    return phCapsule_FindImpactsToCapsule(this, impacts);
}

/** Slot 36, Load_v110 @ 0x8233E688 | size: 0x1BC. The file has one radius, for both ends. */
bool phBoundTaperedCapsule::Load_v110(void* tokenizer) {
    const float length = phBoundLoad_NamedFloat(tokenizer);
    const float radius = phBoundLoad_NamedFloat(tokenizer);
    SetDimensions(radius, radius, length);
    phBoundLoad_Centroids(this, tokenizer);
    if (phBoundLoad_MaterialCount(tokenizer) == 1) {
        m_materialId = phBound_LoadMaterial(tokenizer);
    }
    return true;
}

/** Slot 6 @ 0x8233AB08 | size: 0x48 */
void phBoundTaperedCapsule::SetCentroidOffset(const phVec4* offset) {
    phBound::SetCentroidOffset(offset);
    CalculateExtents();
}

/** Slot 7 @ 0x8233AB50 | size: 0x48 */
void phBoundTaperedCapsule::AddCentroidOffset(const phVec4* offset) {
    const phVec4 moved = m_centroidOffset + *offset;
    SetCentroidOffset(&moved);
}

/** Slot 12 @ 0x8233A8E8 | size: 0x8 */
uint32_t phBoundTaperedCapsule::GetMaterialId(int /*index*/) const {
    return m_materialId;
}

/** Slot 13 @ 0x8233A8F0 | size: 0x8 */
void phBoundTaperedCapsule::SetMaterial(uint32_t materialId) {
    m_materialId = materialId;
}

/** Slot 8 @ 0x8233A898 | size: 0x2C. Volume of a plain capsule with end A's radius. */
float phBoundTaperedCapsule::GetVolume() const {
    const float radius = m_radiusA.x;
    return (radius * 1.3333334f + m_length.x) * radius * radius * 3.1415927f;
}

/** Slot 11 @ 0x8233A8C8 | size: 0x20 */
const rage::phMaterial* phBoundTaperedCapsule::GetMaterial(int /*index*/) const {
    return phBound_GetMaterial(m_materialId);
}

/** Slot 14 @ 0x8233A8F8 | size: 0x14 */
const rage::phMaterial* phBoundTaperedCapsule::GetMaterialFromPartIndex(int /*partIndex*/, int /*component*/) const {
    return GetMaterial(0);
}

/** Slot 15. The same code as the function above. */
const rage::phMaterial* phBoundTaperedCapsule::GetComponentMaterial(int /*component*/) const {
    return GetMaterial(0);
}

/** Slot 37 @ 0x8233AA00 | size: 0x104. Rebuilds the box and both radii. */
void phBoundTaperedCapsule::CalculateExtents() {
    const phVec4 zero = {0.0f, 0.0f, 0.0f, 0.0f};
    const float radius = LargerRadius();
    const float halfLength = m_length.x * 0.5f;

    m_radiusAboutCentroid = halfLength + radius;
    m_radiusAboutOrigin = m_radiusAboutCentroid;
    m_boxMax.x = radius;
    m_boxMax.y = m_radiusAboutCentroid;
    m_boxMax.z = radius;  // w keeps its old value
    m_boxMin = zero - m_boxMax;

    if (m_hasCentroidOffset) {
        const phVec4 offset = m_centroidOffset;
        m_boxMax = m_boxMax + offset;
        m_boxMin = m_boxMin + offset;
        const float y = halfLength + fabsf(offset.y);
        m_radiusAboutOrigin = sqrtf(fmaf(offset.z, offset.z, y * y) + offset.x * offset.x) + radius;
    }
}
