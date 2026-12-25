/**
 * ph_bound_capsule.cpp — rage::phBoundCapsule: a capsule on the local y axis.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_bound_load.hpp"
#include "ph_capsule_impacts.hpp"

template <>
struct phCapsuleTraits<phBoundCapsule> {
    static constexpr bool kMeasuresTravelOfA = true;

    static float& Radius(phBoundCapsule* capsule) { return capsule->m_radius.x; }
    static float Radius(const phBoundCapsule* capsule) { return capsule->m_radius.x; }
    static uint32_t HitMaterial(const phBoundCapsule* capsule) { return capsule->m_materialId; }
};

/** Slot 37 @ 0x822A2FE8 | size: 0xDC. Rebuilds the box and both radii. */
void phBoundCapsule::CalculateExtents() {
    const phVec4 zero = {0.0f, 0.0f, 0.0f, 0.0f};
    const float radius = m_radius.x;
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

/** @ 0x822A2E08 | size: 0x94 */
phBoundCapsule::phBoundCapsule()
    : m_radius({1.0f, 1.0f, 1.0f, 0.0f}), m_length({1.0f, 1.0f, 1.0f, 0.0f}), m_materialId(0),
      m_reservedAfterMaterial() {
    m_type = PH_BOUND_CAPSULE;
    m_centroidOffset = {0.0f, 0.0f, 0.0f, 0.0f};
    phBoundCapsule::CalculateExtents();
}

/**
 * Slot 3 @ 0x822A30C8 | size: 0x18C
 *
 * World-space centroid, cap centers and axis. A zero length gives a NaN axis.
 */
void phBoundCapsule::UpdateWorldSpace(const phMat44* matrix) {
    if (!m_updatesWorldSpace) {
        return;
    }
    phBound::UpdateWorldSpace(matrix);

    phVec4 endA = m_centroidOffset;
    phVec4 endB = m_centroidOffset;
    endA.y += m_length.x * 0.5f;
    endB.y -= m_length.x * 0.5f;
    m_worldEndA = phTransformPoint(*matrix, endA);
    m_worldEndB = phTransformPoint(*matrix, endB);
    const phVec4 axis = m_worldEndB - m_worldEndA;
    m_worldAxis = axis * phEstimateReciprocalRoot(phDot3(axis, axis));
}

/** Slot 18 @ 0x822A32B8 | size: 0x1D4 */
bool phBoundCapsule::ContainsPoint(const phVec4* point, phSegmentHit* hit) {
    return phCapsule_ContainsPoint(this, point, hit);
}

// ── Segment tests ───────────────────────────────────────────────────────────

/** @ 0x822A4808 | size: 0xD0 */
phVec4 phBoundCapsule::GetNormalAt(const phVec4* point, int part) const {
    return phCapsule_NormalAt(this, point, part);
}

/** @ 0x822A4338 | size: 0x4D0 */
int phBoundCapsule::ClipSegment(const phVec4* start, const phVec4* end, float* outNear, float* outFar,
                                float* outAlongNear, float* outAlongFar, int* outPartNear, int* outPartFar) const {
    return phCapsule_ClipSegment(this, start, end, outNear, outFar, outAlongNear, outAlongFar, outPartNear,
                                 outPartFar);
}

/**
 * Slot 19 @ 0x822A3490 | size: 0x1B4
 *
 * First entry of a local-space segment, not beyond `maxT`. A segment that
 * starts inside does not hit. `hit` may be null.
 */
bool phBoundCapsule::TestSegment(const phSegment* segment, phSegmentHit* hit, float maxT) {
    const phVec4 start = ToCapsuleFrame(this, segment->start);
    if (ContainsPointInFrame(&start)) {
        return false;
    }
    const phVec4 end = ToCapsuleFrame(this, segment->end);
    float t, tFar, along, alongFar;
    int part, partFar;
    if (ClipSegment(&start, &end, &t, &tFar, &along, &alongFar, &part, &partFar) == 0 ||
        t > maxT) {
        return false;
    }
    if (hit != nullptr) {
        const phVec4 travelled = phRoundedScale(segment->end - segment->start, t);
        const phVec4 local = start + travelled;
        const phVec4 normal = phCapsule_NormalAt(this, &local, part, end.w);
        hit->m_position = segment->start + travelled;
        hit->m_normal = normal;
        const float behind = phDot3(hit->m_position - segment->end, normal);
        phSegmentHit_SetCommon(hit, t, phSelect(-behind, 0.0f, behind), static_cast<uint16_t>(part),
                               m_materialId, 1);
    }
    return true;
}

/**
 * One crossing of a segment, for slot 20. `from` is the end of the segment that m_startsOutside is about. Returns the
 * crossing in the capsule's frame.
 */
static phVec4 WriteCrossing(const phBoundCapsule* capsule, const phSegment* segment, const phVec4& start,
                          const phVec4& from, float t, int part, float sideW, phSegmentHit* hit) {
    const phVec4 travelled = phRoundedScale(segment->end - segment->start, t);
    const phVec4 local = start + travelled;
    const phVec4 normal = phCapsule_NormalAt(capsule, &local, part, sideW);
    phSegmentHit_SetCommon(hit, t, 0.0f, static_cast<uint16_t>(part), capsule->m_materialId,
                           capsule->ContainsPointInFrame(&from));
    hit->m_position = segment->start + travelled;
    hit->m_normal = normal;
    return local;
}

/**
 * Slot 20 @ 0x822A3648 | size: 0x300
 *
 * Both crossings of a local-space segment: `first` for one before `maxT`,
 * `last` for one after `minT`. Either may be null. A single crossing can fill
 * both but counts once, as `first`. Unlike the sphere, this sets m_startsOutside if the
 * start (or for a second crossing the end) of the segment is inside.
 */
int phBoundCapsule::TestSegmentBothWays(const phSegment* segment, phSegmentHit* first, phSegmentHit* last,
                                        float maxT, float minT) {
    const phVec4 start = ToCapsuleFrame(this, segment->start);
    const phVec4 end = ToCapsuleFrame(this, segment->end);
    float tNear, tFar, alongNear, alongFar;
    int partNear, partFar;
    const int crossings = ClipSegment(&start, &end, &tNear, &tFar, &alongNear, &alongFar, &partNear,
                                      &partFar);
    if (crossings <= 0) {
        return 0;
    }

    int hits = 0;
    float sideW = 0.0f;  // the normal of the second crossing gets the w of the first one
    if (tNear < maxT) {
        hits = 1;
        if (first != nullptr) {
            sideW = WriteCrossing(this, segment, start, start, tNear, partNear, sideW, first).w;
        }
    }
    if (crossings == 2) {
        if (tFar > minT) {
            hits++;
            if (last != nullptr) {
                WriteCrossing(this, segment, start, end, tFar, partFar, sideW, last);
            }
        }
    } else if (crossings == 1 && tNear > minT && last != nullptr) {
        WriteCrossing(this, segment, start, start, tNear, partNear, sideW, last);
    }
    return hits;
}

// ── Sphere tests ────────────────────────────────────────────────────────────

/** Slot 21 @ 0x822A3948 | size: 0x1C8. Tests a sphere given in local space. */
bool phBoundCapsule::TestSphere(const phVec4* center, float radius, phSegmentHit* hit) {
    return phCapsule_TestSphere(this, center, radius, hit);
}

/** Slot 24 @ 0x822A3B10 | size: 0x160. Tests a sphere given in world space. The part is not set. */
bool phBoundCapsule::TestWorldSphere(const phVec4* center, float radius, phSegmentHit* hit) {
    float along = phDot3(*center - m_worldEndA, m_worldAxis);
    along = phSelect(along, phSelect(along - m_length.x, m_length.x, along), 0.0f);
    const phVec4 nearest = phAddScaled(m_worldEndA, m_worldAxis, along);
    const float distanceSq = phDot3(nearest - *center, nearest - *center);
    const float reach = m_radius.x + radius;
    if (!(reach * reach - distanceSq >= 0.0f)) {
        return false;
    }
    if (hit != nullptr) {
        const float distance = sqrtf(distanceSq);
        const float depth = reach - distance;
        const phVec4 normal = phDivide3(*center - nearest, distance);
        phSegmentHit_SetCommon(hit, 0.0f, depth, 0xFFFF, m_materialId, depth < radius);
        hit->m_position = phSubtractScaled(*center, normal, radius - depth);
        hit->m_normal = normal;
    }
    return true;
}

/**
 * Slot 23 @ 0x822A3C70 | size: 0x140
 *
 * The world-space sphere test for vector registers: `center` and `radius` (a
 * splat) come in v1 and v2, and the depth goes out as a splat.
 */
bool phBoundCapsule::TestWorldSphereVec(const phVec4* center, phVec4* outPosition, phVec4* outNormal,
                                        phVec4* outDepth, const phVec4* radius) {
    const float length = m_length.x;
    float along = phDot3(m_worldAxis, *center - m_worldEndA);
    if (0.0f > along) {
        along = 0.0f;
    } else if (along > length) {
        along = length;
    }
    const phVec4 nearest = phAddScaled(m_worldEndA, m_worldAxis, along);
    const float distanceSq = phDot3(nearest - *center, nearest - *center);
    const phVec4 reach = *radius + m_radius;
    if (!(reach.x * reach.x >= distanceSq && reach.y * reach.y >= distanceSq && reach.z * reach.z >= distanceSq)) {
        return false;
    }
    const phVec4 distance = phLengthsFromSquare(distanceSq);
    const phVec4 normal = phDivide3(*center - nearest, distance.x);
    const phVec4 depth = reach - distance;
    const phVec4 inside = *radius - depth;
    *outPosition = phSubtractScaled(*center, normal, inside.x);
    *outNormal = normal;
    *outDepth = depth;
    return true;
}

/**
 * Slot 22 @ 0x822A3DB0 | size: 0x4D8
 *
 * A sphere of `radius` that moves by `travel` (of length `travelLength`) from
 * `start`, in local space. With `firstContact` the hit is where the surfaces
 * first meet; otherwise it is the point of the path nearest to the axis.
 */
bool phBoundCapsule::TestMovingSphere(const phVec4* start, const phVec4* travel, float radius, float travelLength,
                                      phSegmentHit* hit, bool firstContact) {
    return phCapsule_TestMovingSphere(this, start, travel, radius, travelLength, hit, firstContact);
}

/**
 * Slot 28 @ 0x822A48D8 | size: 0x4EC
 *
 * Contact between this capsule (object A) and a sphere (object B). First looks
 * for the moment of contact during the step, then for an overlap at its end.
 */
bool phBoundCapsule::FindImpactsToSphere(phImpactListLayout* impacts) {
    return phCapsule_FindImpactsToSphere(this, impacts);
}

/**
 * Slot 29 @ 0x822A4DC8 | size: 0x1A60
 *
 * Contacts between this capsule (object A) and another one (object B). If the
 * bounds moved, first looks for contacts during the step. Without any, tests for
 * an overlap at the end of the step; parallel capsules can get two contacts.
 */
bool phBoundCapsule::FindImpactsToCapsule(phImpactListLayout* impacts) {
    return phCapsule_FindImpactsToCapsule(this, impacts);
}

/** Slot 36, Load_v110 @ 0x822A6828 | size: 0x1B8. The length comes first, then the radius. */
bool phBoundCapsule::Load_v110(void* tokenizer) {
    const float length = phBoundLoad_NamedFloat(tokenizer);
    const float radius = phBoundLoad_NamedFloat(tokenizer);
    SetDimensions(radius, length);
    phBoundLoad_Centroids(this, tokenizer);
    if (phBoundLoad_MaterialCount(tokenizer) == 1) {
        m_materialId = phBound_LoadMaterial(tokenizer);
    }
    return true;
}

/** Slot 13 @ 0x822A2E00 | size: 0x8 */
void phBoundCapsule::SetMaterial(uint32_t materialId) {
    m_materialId = materialId;
}

/** Slot 12 @ 0x8256FBD0 | size: 0x8 */
uint32_t phBoundCapsule::GetMaterialId(int /*index*/) const {
    return m_materialId;
}

/** Slot 8 @ 0x822A2DB0 | size: 0x2C. (4/3 r + L) r^2 pi. */
float phBoundCapsule::GetVolume() const {
    const float radius = m_radius.x;
    return (radius * 1.3333334f + m_length.x) * radius * radius * 3.1415927f;
}

/** Slot 11 @ 0x822A2DE0 | size: 0x20 */
const rage::phMaterial* phBoundCapsule::GetMaterial(int /*index*/) const {
    return phBound_GetMaterial(m_materialId);
}

/** @ 0x822A4288 | size: 0xAC. A NaN coordinate counts as inside. */
bool phBoundCapsule::ContainsPointInFrame(const phVec4* point) const {
    const float radius = m_radius.x;
    const float halfLength = m_length.x * 0.5f;
    const float x = point->x;
    const float y = point->y;
    const float z = point->z;
    const float radiusSq = radius * radius;

    if (y > radius + halfLength || y < -(radius + halfLength) ||
        fmaf(z, z, x * x) > radiusSq) {
        return false;
    }
    if (y > halfLength) {
        const float above = y - halfLength;
        return !(fmaf(z, z, above * above) + x * x > radiusSq);
    }
    if (y < -halfLength) {
        const float below = y + halfLength;
        return !(fmaf(z, z, below * below) + x * x > radiusSq);
    }
    return true;
}

/** @ 0x822A2EA0 | size: 0x84 */
void phBoundCapsule::SetDimensions(float radius, float length) {
    m_radius = phSplat(radius);
    m_length = phSplat(length);
    m_radiusAboutCentroid = length * 0.5f + radius;
    m_centroidOffset = {0.0f, 0.0f, 0.0f, 0.0f};
    CalculateExtents();
}

/** Slot 33 @ 0x822A3268 | size: 0x50 */
float phBoundCapsule::GetReach(const phVec4* direction, bool fromCentroid) const {
    const float reach = m_length.x * fabsf(direction->y) * 0.5f + m_radius.x;
    return fromCentroid ? reach : phDot3(m_centroidOffset, *direction) + reach;
}

/** Slot 34 @ 0x822A2F28 | size: 0xBC */
void phBoundCapsule::Copy(const phBound* source) {
    *this = *static_cast<const phBoundCapsule*>(source);
    m_refCount = 1;
}

/** Slot 9 @ 0x822A3258 | size: 0x10 */
phVec4 phBoundCapsule::GetInertia(float mass) const {
    phVec4 inertia;
    phBound_CapsuleInertia(mass, m_radius.x, m_length.x, &inertia);
    return inertia;
}
