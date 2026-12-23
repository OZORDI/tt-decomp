/**
 * ph_bound_capsule.cpp — rage::phBoundCapsule (vtable 0x82058AAC): a capsule
 * on the local y axis.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * m_length is the distance between the cap centres, so the capsule is
 * m_length + 2 * m_radius tall. Its parts are numbered 0 for the cap at -y, 1
 * for the cap at +y and 2 for the side. Functions that carried the phBoundCapsule
 * name but are not about bounds are in ph_bound_misnamed.cpp.
 */

#include "ph_bound_load.hpp"
#include "ph_capsule_impacts.hpp"
#include "ph_impact_list.hpp"
#include "ph_segment_tests.hpp"
#include "ph_physics.hpp"
#include <string.h>

int phBoundCapsule_ClipSegment(const phBoundCapsuleLayout* capsule, const phVec4* start, const phVec4* end,
                               float* outNear, float* outFar, float* outAlongNear, float* outAlongFar,
                               int* outPartNear, int* outPartFar);
void phBoundCapsule_NormalAt(phVec4* out, const phBoundCapsuleLayout* capsule, const phVec4* local, int part);

template <>
struct phCapsuleTraits<phBoundCapsuleLayout> {
    static constexpr bool kMeasuresTravelOfA = true;

    static float& Radius(phBoundCapsuleLayout* capsule) { return capsule->m_radius.x; }
    static float Radius(const phBoundCapsuleLayout* capsule) { return capsule->m_radius.x; }
    static uint32_t HitMaterial(const phBoundCapsuleLayout* capsule) { return capsule->m_materialId; }
    static bool Contains(const phBoundCapsuleLayout* capsule, const phVec4& local) {
        rage::phBoundCapsule* bound =
            reinterpret_cast<rage::phBoundCapsule*>(const_cast<phBoundCapsuleLayout*>(capsule));
        return (bound->TestPointContainment(&local.x) & 0xFF) != 0;
    }
    static int ClipSegment(const phBoundCapsuleLayout* capsule, const phVec4* start, const phVec4* end, float* outNear,
                           float* outFar, float* outAlongNear, float* outAlongFar, int* outPartNear, int* outPartFar) {
        return phBoundCapsule_ClipSegment(capsule, start, end, outNear, outFar, outAlongNear, outAlongFar, outPartNear,
                                          outPartFar);
    }
    static void NormalAt(phVec4* out, const phBoundCapsuleLayout* capsule, const phVec4* local, int part) {
        phBoundCapsule_NormalAt(out, capsule, local, part);
    }
};

/** Slot 37 @ 0x822A2FE8 | size: 0xDC. Rebuilds the box and both radii. */
void phBoundCapsule_RecalcBounds(void* thisPtr) {
    phBoundCapsuleLayout* capsule = phLayout<phBoundCapsuleLayout>(thisPtr);
    const phVec4 zero = {0.0f, 0.0f, 0.0f, 0.0f};
    const float radius = capsule->m_radius.x;
    const float halfLength = capsule->m_length.x * 0.5f;

    capsule->m_radiusAboutCentroid = halfLength + radius;
    capsule->m_radiusAboutOrigin = capsule->m_radiusAboutCentroid;
    capsule->m_boxMax.x = radius;
    capsule->m_boxMax.y = capsule->m_radiusAboutCentroid;
    capsule->m_boxMax.z = radius;  // w keeps its old value
    capsule->m_boxMin = zero - capsule->m_boxMax;

    if (capsule->m_hasCentroidOffset) {
        const phVec4 offset = capsule->m_centroidOffset;
        capsule->m_boxMax = capsule->m_boxMax + offset;
        capsule->m_boxMin = capsule->m_boxMin + offset;
        const float y = halfLength + fabsf(offset.y);
        capsule->m_radiusAboutOrigin = sqrtf(y * y + offset.z * offset.z + offset.x * offset.x) + radius;
    }
}

/** Constructor @ 0x822A2E08 | size: 0x94. Unit radius and length, at the origin. */
void phBoundCapsule_Constructor(void* thisPtr) {
    phBound_Constructor(thisPtr);
    phBoundCapsuleLayout* capsule = phLayout<phBoundCapsuleLayout>(thisPtr);
    capsule->m_pVtable = 0x82058AAC;
    capsule->m_radius = {1.0f, 1.0f, 1.0f, 0.0f};  // @ 0x825CB7C0
    capsule->m_length = {1.0f, 1.0f, 1.0f, 0.0f};
    capsule->m_materialId = 0;
    capsule->m_type = PH_BOUND_CAPSULE;
    capsule->m_centroidOffset = {0.0f, 0.0f, 0.0f, 0.0f};
    phBoundCapsule_RecalcBounds(thisPtr);
    for (uint32_t& value : capsule->m_unkC4) {
        value = 0;
    }
}

/**
 * Slot 3 @ 0x822A30C8 | size: 0x18C
 *
 * World-space centroid, cap centres and axis. A zero length gives a NaN axis.
 */
void phBoundCapsule_CalcAABB(void* thisPtr, const phMat44* matrix) {
    phBoundCapsuleLayout* capsule = phLayout<phBoundCapsuleLayout>(thisPtr);
    if (capsule->m_unk07 == 0) {
        return;
    }
    phBound_CalcAABB(thisPtr, matrix);

    phVec4 endA = capsule->m_centroidOffset;
    phVec4 endB = capsule->m_centroidOffset;
    endA.y += capsule->m_length.x * 0.5f;
    endB.y -= capsule->m_length.x * 0.5f;
    capsule->m_worldEndA = phTransformPoint(*matrix, endA);
    capsule->m_worldEndB = phTransformPoint(*matrix, endB);
    const phVec4 axis = capsule->m_worldEndB - capsule->m_worldEndA;
    capsule->m_worldAxis = axis * (1.0f / sqrtf(phDot3(axis, axis)));
}

/**
 * Slot 18 @ 0x822A32B8 | size: 0x1D4
 *
 * Tests a local-space point. If it is inside and `hit` is given, records how
 * to push it out: the surface point, the normal and the depth.
 */
uint8_t phBoundCapsule_ContainsPoint(void* thisPtr, const phVec4* point, phSegmentHit* hit) {
    return phCapsule_ContainsPoint<phBoundCapsuleLayout>(thisPtr, point, hit);
}

// ── Segment tests ───────────────────────────────────────────────────────────

/** @ 0x822A4808 | size: 0xD0. Unit normal at a point on the surface of the given part. */
void phBoundCapsule_NormalAt(phVec4* out, const phBoundCapsuleLayout* capsule, const phVec4* local, int part) {
    phCapsule_NormalAt(out, capsule, local, part);
}

/**
 * @ 0x822A4338 | size: 0x4D0
 *
 * Crossings of a segment with the surface, in the capsule's own frame. Returns
 * how many of them lie on the segment; a single one is always stored as the
 * near one. For each it gives the parameter, the place along the axis (0 at the
 * -y cap centre, 1 at the +y one; taken from the infinite cylinder) and the part.
 */
int phBoundCapsule_ClipSegment(const phBoundCapsuleLayout* capsule, const phVec4* start, const phVec4* end,
                               float* outNear, float* outFar, float* outAlongNear, float* outAlongFar,
                               int* outPartNear, int* outPartFar) {
    return phCapsule_ClipSegment(capsule, start, end, outNear, outFar, outAlongNear, outAlongFar, outPartNear,
                                 outPartFar);
}

/**
 * Slot 19 @ 0x822A3490 | size: 0x1B4
 *
 * First entry of a local-space segment, not beyond `maxT`. A segment that
 * starts inside does not hit. `hit` may be null.
 */
uint8_t phBoundCapsule_TestSegment(const void* thisPtr, const phSegment* segment, phSegmentHit* hit, float maxT) {
    const phBoundCapsuleLayout* capsule = phLayout<phBoundCapsuleLayout>(thisPtr);
    const phVec4 start = ToCapsuleFrame(capsule, segment->start);
    if (phCapsuleTraits<phBoundCapsuleLayout>::Contains(capsule, start)) {
        return 0;
    }
    const phVec4 end = ToCapsuleFrame(capsule, segment->end);
    float t, tFar, along, alongFar;
    int part, partFar;
    if (phBoundCapsule_ClipSegment(capsule, &start, &end, &t, &tFar, &along, &alongFar, &part, &partFar) == 0 ||
        t > maxT) {
        return 0;
    }
    if (hit != nullptr) {
        const phVec4 travelled = (segment->end - segment->start) * t;
        const phVec4 local = start + travelled;
        phVec4 normal = {0.0f, 0.0f, 0.0f, 0.0f};
        phBoundCapsule_NormalAt(&normal, capsule, &local, part);
        hit->m_position = segment->start + travelled;
        hit->m_normal = normal;
        const float behind = phDot3(hit->m_position - segment->end, normal);
        phSegmentHit_SetCommon(hit, t, phSelect(-behind, 0.0f, behind), static_cast<uint16_t>(part),
                               capsule->m_materialId, 1);
    }
    return 1;
}

/** One crossing of a segment, for slot 20. `from` is the end of the segment that `unk44` is about. */
static void WriteCrossing(const phBoundCapsuleLayout* capsule, const phSegment* segment, const phVec4& start,
                          const phVec4& from, float t, int part, phSegmentHit* hit) {
    const phVec4 travelled = (segment->end - segment->start) * t;
    const phVec4 local = start + travelled;
    phVec4 normal = {0.0f, 0.0f, 0.0f, 0.0f};
    phBoundCapsule_NormalAt(&normal, capsule, &local, part);
    phSegmentHit_SetCommon(hit, t, 0.0f, static_cast<uint16_t>(part), capsule->m_materialId,
                           phCapsuleTraits<phBoundCapsuleLayout>::Contains(capsule, from));
    hit->m_position = segment->start + travelled;
    hit->m_normal = normal;
}

/**
 * Slot 20 @ 0x822A3648 | size: 0x300
 *
 * Both crossings of a local-space segment: `first` for one before `maxT`,
 * `last` for one after `minT`. Either may be null. A single crossing can fill
 * both but counts once, as `first`. Unlike the sphere, this sets m_startsOutside if the
 * start (or for a second crossing the end) of the segment is inside.
 */
int phBoundCapsule_TestSegmentBothWays(const void* thisPtr, const phSegment* segment, phSegmentHit* first,
                                       phSegmentHit* last, float maxT, float minT) {
    const phBoundCapsuleLayout* capsule = phLayout<phBoundCapsuleLayout>(thisPtr);
    const phVec4 start = ToCapsuleFrame(capsule, segment->start);
    const phVec4 end = ToCapsuleFrame(capsule, segment->end);
    float tNear, tFar, alongNear, alongFar;
    int partNear, partFar;
    const int crossings = phBoundCapsule_ClipSegment(capsule, &start, &end, &tNear, &tFar, &alongNear, &alongFar,
                                                     &partNear, &partFar);
    if (crossings <= 0) {
        return 0;
    }

    int hits = 0;
    if (tNear < maxT) {
        hits = 1;
        if (first != nullptr) {
            WriteCrossing(capsule, segment, start, start, tNear, partNear, first);
        }
    }
    if (crossings == 2) {
        if (tFar > minT) {
            hits++;
            if (last != nullptr) {
                WriteCrossing(capsule, segment, start, end, tFar, partFar, last);
            }
        }
    } else if (crossings == 1 && tNear > minT && last != nullptr) {
        WriteCrossing(capsule, segment, start, start, tNear, partNear, last);
    }
    return hits;
}

// ── Sphere tests ────────────────────────────────────────────────────────────

/** Slot 21 @ 0x822A3948 | size: 0x1C8. Tests a sphere given in local space. */
uint8_t phBoundCapsule_TestSphere(const void* thisPtr, const phVec4* centre, float radius, phSegmentHit* hit) {
    return phCapsule_TestSphere<phBoundCapsuleLayout>(thisPtr, centre, radius, hit);
}

/** Slot 24 @ 0x822A3B10 | size: 0x160. Tests a sphere given in world space. The part is not set. */
uint8_t phBoundCapsule_TestWorldSphere(const void* thisPtr, const phVec4* centre, float radius, phSegmentHit* hit) {
    const phBoundCapsuleLayout* capsule = phLayout<phBoundCapsuleLayout>(thisPtr);
    float along = phDot3(*centre - capsule->m_worldEndA, capsule->m_worldAxis);
    along = phSelect(along, phSelect(along - capsule->m_length.x, capsule->m_length.x, along), 0.0f);
    const phVec4 nearest = capsule->m_worldAxis * along + capsule->m_worldEndA;
    const float distanceSq = phDot3(nearest - *centre, nearest - *centre);
    const float reach = capsule->m_radius.x + radius;
    if (!(reach * reach - distanceSq >= 0.0f)) {
        return 0;
    }
    if (hit != nullptr) {
        const float distance = sqrtf(distanceSq);
        const float depth = reach - distance;
        const phVec4 normal = phScale3(*centre - nearest, 1.0f / distance);
        phSegmentHit_SetCommon(hit, 0.0f, depth, 0xFFFF, capsule->m_materialId, depth < radius);
        hit->m_position = *centre - normal * (radius - depth);
        hit->m_normal = normal;
    }
    return 1;
}

/**
 * Slot 23 @ 0x822A3C70 | size: 0x140
 *
 * The world-space sphere test for vector registers: `centre` and `radius` (a
 * splat) come in v1 and v2, and the depth goes out as a splat.
 */
uint8_t phBoundCapsule_TestWorldSphereVec(const void* thisPtr, const phVec4* centre, phVec4* outPosition,
                                          phVec4* outNormal, phVec4* outDepth, const phVec4* radius) {
    const phBoundCapsuleLayout* capsule = phLayout<phBoundCapsuleLayout>(thisPtr);
    const float length = capsule->m_length.x;
    float along = phDot3(capsule->m_worldAxis, *centre - capsule->m_worldEndA);
    if (0.0f > along) {
        along = 0.0f;
    } else if (along > length) {
        along = length;
    }
    const phVec4 nearest = capsule->m_worldAxis * along + capsule->m_worldEndA;
    const float distanceSq = phDot3(nearest - *centre, nearest - *centre);
    const phVec4 reach = *radius + capsule->m_radius;
    if (!(reach.x * reach.x >= distanceSq && reach.y * reach.y >= distanceSq && reach.z * reach.z >= distanceSq)) {
        return 0;
    }
    const float distance = sqrtf(distanceSq);
    const phVec4 normal = phScale3(*centre - nearest, 1.0f / distance);
    const phVec4 depth = reach - phSplat(distance);
    const phVec4 inside = *radius - depth;
    *outPosition = {centre->x - normal.x * inside.x, centre->y - normal.y * inside.y, centre->z - normal.z * inside.z,
                    centre->w};
    *outNormal = normal;
    *outDepth = depth;
    return 1;
}

/**
 * Slot 22 @ 0x822A3DB0 | size: 0x4D8
 *
 * A sphere of `radius` that moves by `travel` (of length `travelLength`) from
 * `start`, in local space. With `firstContact` the hit is where the surfaces
 * first meet; otherwise it is the point of the path nearest to the axis.
 */
uint8_t phBoundCapsule_TestMovingSphere(void* thisPtr, const phVec4* start, const phVec4* travel, float radius,
                                        float travelLength, phSegmentHit* hit, uint8_t firstContact) {
    return phCapsule_TestMovingSphere<phBoundCapsuleLayout>(thisPtr, start, travel, radius, travelLength, hit,
                                                            firstContact);
}

/**
 * Slot 28 @ 0x822A48D8 | size: 0x4EC
 *
 * Contact between this capsule (object A) and a sphere (object B). First looks
 * for the moment of contact during the step, then for an overlap at its end.
 */
bool phBoundCapsule_FindImpactsToSphere(void* thisPtr, phImpactListLayout* impacts) {
    return phCapsule_FindImpactsToSphere(thisPtr, impacts);
}

/**
 * Slot 29 @ 0x822A4DC8 | size: 0x1A60
 *
 * Contacts between this capsule (object A) and another one (object B). If the
 * bounds moved, first looks for contacts during the step. Without any, tests for
 * an overlap at the end of the step; parallel capsules can get two contacts.
 */
bool phBoundCapsule_FindImpactsToCapsule(void* thisPtr, phImpactListLayout* impacts) {
    return phCapsule_FindImpactsToCapsule<phBoundCapsuleLayout>(thisPtr, impacts);
}

/** Slot 36, Load_v110 @ 0x822A6828 | size: 0x1B8. The length comes first, then the radius. */
bool phBoundCapsule_Load(void* thisPtr, void* tokenizer) {
    const float length = phBoundLoad_NamedFloat(tokenizer);
    const float radius = phBoundLoad_NamedFloat(tokenizer);
    static_cast<rage::phBoundCapsule*>(thisPtr)->InitializeCapsule(radius, length);
    phBoundLoad_Centroids(thisPtr, tokenizer);
    if (phBoundLoad_MaterialCount(tokenizer) == 1) {
        phLayout<phBoundCapsuleLayout>(thisPtr)->m_materialId = phBound_LoadMaterial(tokenizer);
    }
    return true;
}

namespace rage {

/** Slot 13 @ 0x822A2E00 | size: 0x8 */
void phBoundCapsule::SetMaterialIndex(uint32_t index) {
    phLayout<phBoundCapsuleLayout>(this)->m_materialId = index;
}

/** Slot 12 @ 0x8256FBD0 | size: 0x8 */
uint32_t phBoundCapsule::GetMaterialIndex() const {
    return phLayout<phBoundCapsuleLayout>(this)->m_materialId;
}

/** Slot 8 @ 0x822A2DB0 | size: 0x2C. (4/3 r + L) r^2 pi. */
float phBoundCapsule::GetVolume() const {
    const phBoundCapsuleLayout* capsule = phLayout<phBoundCapsuleLayout>(this);
    const float radius = capsule->m_radius.x;
    return (radius * 1.3333334f + capsule->m_length.x) * radius * radius * 3.1415927f;
}

/** Slot 11 @ 0x822A2DE0 | size: 0x20. Selects the bound's material. */
void phBoundCapsule::RenderDebug() {
    phBound_SelectMaterial(phLayout<phBoundCapsuleLayout>(this)->m_materialId);
}

/**
 * Point test in the capsule's own frame @ 0x822A4288 | size: 0xAC
 *
 * Returns 1 inside or on the surface. A NaN coordinate counts as inside.
 */
int32_t phBoundCapsule::TestPointContainment(const float* point) {
    const phBoundCapsuleLayout* capsule = phLayout<phBoundCapsuleLayout>(this);
    const float radius = capsule->m_radius.x;
    const float halfLength = capsule->m_length.x * 0.5f;
    const float x = point[0];
    const float y = point[1];
    const float z = point[2];
    const float radiusSq = radius * radius;

    if (y > radius + halfLength || y < -(radius + halfLength) || x * x + z * z > radiusSq) {
        return 0;
    }
    if (y > halfLength) {
        const float above = y - halfLength;
        return !(above * above + z * z + x * x > radiusSq);
    }
    if (y < -halfLength) {
        const float below = y + halfLength;
        return !(below * below + z * z + x * x > radiusSq);
    }
    return 1;
}

/**
 * Sets the dimensions @ 0x822A2EA0 | size: 0x84
 *
 * The declaration in ph_physics.hpp calls these halfHeight and radius; they are
 * the radius and the length. Recentres the bound and calls slot 37.
 */
void phBoundCapsule::InitializeCapsule(float radius, float length) {
    phBoundCapsuleLayout* capsule = phLayout<phBoundCapsuleLayout>(this);
    capsule->m_radius = phSplat(radius);
    capsule->m_length = phSplat(length);
    capsule->m_radiusAboutCentroid = length * 0.5f + radius;
    capsule->m_centroidOffset = {0.0f, 0.0f, 0.0f, 0.0f};
    phGuestVCall<37>(this);
}

/** Slot 33 @ 0x822A3268 | size: 0x50. Reach along `direction`; `aboutCentroid` leaves the offset out. */
float phBoundCapsule::GetBoundingDistance(const float* direction, uint8_t aboutCentroid) const {
    const phBoundCapsuleLayout* capsule = phLayout<phBoundCapsuleLayout>(this);
    const float reach = capsule->m_length.x * fabsf(direction[1]) * 0.5f + capsule->m_radius.x;
    if (aboutCentroid != 0) {
        return reach;
    }
    return phDot3(capsule->m_centroidOffset, *reinterpret_cast<const phVec4*>(direction)) + reach;
}

/** Slot 34 @ 0x822A2F28 | size: 0xBC. The copy starts with one reference. */
void phBoundCapsule::CopyFrom(const phBoundCapsule* source) {
    phBound_CopyBase(this, source);
    memcpy(reinterpret_cast<uint8_t*>(this) + 0x70, reinterpret_cast<const uint8_t*>(source) + 0x70,
           sizeof(phBoundCapsuleLayout) - 0x70);
    phLayout<phBoundCapsuleLayout>(this)->m_refCount = 1;
}

} // namespace rage

/**
 * Slot 9 @ 0x822A3258 | size: 0x10
 *
 * The original returns the vector by value (r3 result, r4 bound, f1 mass).
 */
void phBoundCapsule_GetInertia(float* outInertia, const void* thisPtr, float mass) {
    const phBoundCapsuleLayout* capsule = phLayout<phBoundCapsuleLayout>(thisPtr);
    phBound_CapsuleInertia(mass, capsule->m_radius.x, capsule->m_length.x, outInertia);
}
