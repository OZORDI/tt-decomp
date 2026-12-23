/**
 * ph_bound_tapered_capsule.cpp — rage::phBoundTaperedCapsule
 * (vtable 0x82064FBC): two spheres of different radius on the local y axis,
 * end A at -y and end B at +y, joined by a cone.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Only slots 19, 23 and 24 treat it as tapered. Everything else uses the code of
 * the plain capsule with the radius of end A. Parts are numbered 0 for the ball
 * at end A, 1 for the one at end B and 2 for the side.
 */

#include "ph_bound_load.hpp"
#include "ph_capsule_impacts.hpp"
#include "ph_physics.hpp"

/** SetDimensions @ 0x8233A910 | size: 0xF0. Recentres the bound and calls slot 37. */
void phBoundTaperedCapsule_SetDimensions(void* thisPtr, float radiusA, float radiusB, float length) {
    phBoundTaperedCapsuleLayout* capsule = phLayout<phBoundTaperedCapsuleLayout>(thisPtr);
    const float sine = (radiusA - radiusB) / length;
    capsule->m_radiusA = phSplat(radiusA);
    capsule->m_radiusB = phSplat(radiusB);
    capsule->m_length = phSplat(length);
    capsule->m_radiusAboutCentroid = length * 0.5f + phLargerRadius(capsule);
    capsule->m_taperSine = phSplat(sine);
    capsule->m_taperCosine = phSplat(sqrtf(1.0f - sine * sine));
    capsule->m_centroidOffset = {0.0f, 0.0f, 0.0f, 0.0f};
    phGuestVCall<37>(thisPtr);
}

/**
 * Slot 3 @ 0x8233AB98 | size: 0x19C
 *
 * World-space centroid, end centres and axis. A zero length gives a NaN axis.
 */
void phBoundTaperedCapsule_CalcAABB(void* thisPtr, const phMat44* matrix) {
    phBoundTaperedCapsuleLayout* capsule = phLayout<phBoundTaperedCapsuleLayout>(thisPtr);
    if (capsule->m_unk07 == 0) {
        return;
    }
    phBound_CalcAABB(thisPtr, matrix);

    phVec4 endA = capsule->m_centroidOffset;
    phVec4 endB = capsule->m_centroidOffset;
    endA.y -= capsule->m_length.x * 0.5f;
    endB.y += capsule->m_length.x * 0.5f;
    capsule->m_worldEndA = phTransformPoint(*matrix, endA);
    capsule->m_worldEndB = phTransformPoint(*matrix, endB);
    const phVec4 axis = capsule->m_worldEndB - capsule->m_worldEndA;
    capsule->m_worldAxis = axis * (1.0f / sqrtf(phDot3(axis, axis)));
}

/**
 * Slot 9 @ 0x8233AD38 | size: 0x10
 *
 * Inertia of a plain capsule with end A's radius. The original returns the
 * vector by value (r3 result, r4 bound, f1 mass).
 */
void phBoundTaperedCapsule_GetInertia(float* outInertia, const void* thisPtr, float mass) {
    const phBoundTaperedCapsuleLayout* capsule = phLayout<phBoundTaperedCapsuleLayout>(thisPtr);
    phBound_CapsuleInertia(mass, capsule->m_radiusA.x, capsule->m_length.x, outInertia);
}

/** Slot 33 @ 0x8233AD48 | size: 0x5C. Reach along `direction`; `aboutCentroid` leaves the offset out. */
float phBoundTaperedCapsule_GetReach(const void* thisPtr, const phVec4* direction, uint8_t aboutCentroid) {
    const phBoundTaperedCapsuleLayout* capsule = phLayout<phBoundTaperedCapsuleLayout>(thisPtr);
    const float reach = capsule->m_length.x * fabsf(direction->y) * 0.5f + phLargerRadius(capsule);
    return aboutCentroid ? reach : phDot3(capsule->m_centroidOffset, *direction) + reach;
}

// ── Local-space tests, as for the plain capsule ─────────────────────────────

int phBoundTaperedCapsule_ClipSegment(const phBoundTaperedCapsuleLayout* capsule, const phVec4* start,
                                      const phVec4* end, float* outNear, float* outFar, float* outAlongNear,
                                      float* outAlongFar, int* outPartNear, int* outPartFar);
void phBoundTaperedCapsule_NormalAt(phVec4* out, const phBoundTaperedCapsuleLayout* capsule, const phVec4* local,
                                    int part);

/**
 * @ 0x8233C0F8 | size: 0xC8
 *
 * Tests a point in the capsule's own frame. On the side the original's radius
 * changes the wrong way: it grows from the tangent circle of end A towards end B
 * if end A is the larger one.
 */
bool phBoundTaperedCapsule_ContainsPointInFrame(const phBoundTaperedCapsuleLayout* capsule, const phVec4* local) {
    const float radiusA = capsule->m_radiusA.x;
    const float radiusB = capsule->m_radiusB.x;
    const float sine = capsule->m_taperSine.x;
    const float halfLength = capsule->m_length.x * 0.5f;
    const float sideStart = sine * radiusA - halfLength;
    const float sideEnd = sine * radiusB + capsule->m_length.x - halfLength;
    if (local->y < sideStart) {
        const float y = local->y + halfLength;
        return y * y + (local->x * local->x + local->z * local->z) <= radiusA * radiusA;
    }
    if (local->y > sideEnd) {
        const float y = local->y - halfLength;
        return y * y + (local->z * local->z + local->x * local->x) <= radiusB * radiusB;
    }
    const float radius = (local->y - sideStart) * sine + capsule->m_taperCosine.x * radiusA;
    return local->z * local->z + local->x * local->x <= radius * radius;
}

template <>
struct phCapsuleTraits<phBoundTaperedCapsuleLayout> {
    static constexpr bool kMeasuresTravelOfA = false;

    static float& Radius(phBoundTaperedCapsuleLayout* capsule) { return capsule->m_radiusA.x; }
    static float Radius(const phBoundTaperedCapsuleLayout* capsule) { return capsule->m_radiusA.x; }
    static uint32_t HitMaterial(const phBoundTaperedCapsuleLayout*) { return 0; }  // not m_materialId
    static bool Contains(const phBoundTaperedCapsuleLayout* capsule, const phVec4& local) {
        return phBoundTaperedCapsule_ContainsPointInFrame(capsule, &local);
    }
    static int ClipSegment(const phBoundTaperedCapsuleLayout* capsule, const phVec4* start, const phVec4* end,
                           float* outNear, float* outFar, float* outAlongNear, float* outAlongFar, int* outPartNear,
                           int* outPartFar) {
        return phBoundTaperedCapsule_ClipSegment(capsule, start, end, outNear, outFar, outAlongNear, outAlongFar,
                                                 outPartNear, outPartFar);
    }
    static void NormalAt(phVec4* out, const phBoundTaperedCapsuleLayout* capsule, const phVec4* local, int part) {
        phBoundTaperedCapsule_NormalAt(out, capsule, local, part);
    }
};

/** @ 0x8233C1C0 | size: 0x4D0. Crossings with a plain capsule, see phCapsule_ClipSegment. */
int phBoundTaperedCapsule_ClipSegment(const phBoundTaperedCapsuleLayout* capsule, const phVec4* start,
                                      const phVec4* end, float* outNear, float* outFar, float* outAlongNear,
                                      float* outAlongFar, int* outPartNear, int* outPartFar) {
    return phCapsule_ClipSegment(capsule, start, end, outNear, outFar, outAlongNear, outAlongFar, outPartNear,
                                 outPartFar);
}

/** @ 0x8233C690 | size: 0xD0. Unit normal at a point on the surface of the given part. */
void phBoundTaperedCapsule_NormalAt(phVec4* out, const phBoundTaperedCapsuleLayout* capsule, const phVec4* local,
                                    int part) {
    phCapsule_NormalAt(out, capsule, local, part);
}

/** Slot 18 @ 0x8233B020 | size: 0x1D8. Tests a local-space point; `hit` gets how to push it out. */
uint8_t phBoundTaperedCapsule_ContainsPoint(void* thisPtr, const phVec4* point, phSegmentHit* hit) {
    return phCapsule_ContainsPoint<phBoundTaperedCapsuleLayout>(thisPtr, point, hit);
}

/** Where a path first meets the endless double cone around the y axis. The caller checks the height. */
static bool ClipToCone(const phVec4& start, const phVec4& delta, float apexY, float slope, float* outT) {
    const float squash = slope * slope + 1.0f;
    const phVec4 fromApex = {start.x, start.y - apexY, start.z, 0.0f};
    const float a = phDot3(delta, delta) - delta.y * (squash * delta.y);
    const float halfB = phDot3(fromApex, delta) - fromApex.y * (squash * delta.y);
    const float c = phDot3(fromApex, fromApex) - squash * fromApex.y * fromApex.y;
    const float b = halfB * 2.0f;
    const float discriminant = b * b - c * a * 4.0f;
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
uint8_t phBoundTaperedCapsule_TestSegment(const void* thisPtr, const phSegment* segment, phSegmentHit* hit,
                                          float maxT) {
    const phBoundTaperedCapsuleLayout* capsule = phLayout<phBoundTaperedCapsuleLayout>(thisPtr);
    const phVec4 start = ToCapsuleFrame(capsule, segment->start);
    const phVec4 end = ToCapsuleFrame(capsule, segment->end);
    const phVec4 delta = end - start;
    const float halfLength = capsule->m_length.x * 0.5f;
    const phVec4& taper = capsule->m_taperSine;

    float t = maxT;
    float far;
    int part = -1;
    float slope = 0.0f;  // of the normal of the side
    if (taper.x == 0.0f && taper.y == 0.0f && taper.z == 0.0f) {
        float along, alongFar;
        int partFar;
        if (phBoundTaperedCapsule_ClipSegment(capsule, &start, &end, &t, &far, &along, &alongFar, &part, &partFar) ==
            0) {
            return 0;
        }
    } else {
        // The side runs between the circles where the cone touches the balls.
        const float sine = taper.x;
        const float cosine = capsule->m_taperCosine.x;
        const float radiusA = capsule->m_radiusA.x;
        const float radiusB = capsule->m_radiusB.x;
        const float sideStart = sine * radiusA - halfLength;
        const float sideEnd = sine * radiusB + capsule->m_length.x - halfLength;

        const phVec4 fromA = {start.x, start.y + halfLength, start.z, 0.0f};
        const phVec4 fromB = {start.x, start.y - halfLength, start.z, 0.0f};
        if (phIntersectSegmentSphere(&fromA, &delta, radiusA * radiusA, &t, &far, false) > 0 && t <= maxT &&
            (1.0f - t) * start.y + end.y * t < sideStart) {
            part = 0;
        } else if (phIntersectSegmentSphere(&fromB, &delta, radiusB * radiusB, &t, &far, false) > 0 && t <= maxT &&
                   (1.0f - t) * start.y + end.y * t > sideEnd) {
            part = 1;
        } else {
            part = 2;
            slope = sine / cosine;
            const float apexY = cosine / sine * (cosine * (sine >= 0.0f ? radiusB : radiusA)) +
                                (sine >= 0.0f ? sideEnd : sideStart);
            if (!ClipToCone(start, delta, apexY, slope, &t)) {
                return 0;
            }
            const float y = delta.y * t + start.y;
            if (y < sideStart || y > sideEnd) {
                return 0;
            }
        }
    }
    if (!(t >= 0.0f && t <= 1.0f) || !(t < maxT)) {
        return 0;
    }

    if (hit != nullptr) {
        const phVec4 travelled = (segment->end - segment->start) * t;
        const phVec4 position = segment->start + travelled;
        phVec4 normal = position;
        if (part == 2) {
            normal.y = sqrtf(position.x * position.x + position.z * position.z) * slope;
            normal.w = start.w;
        } else if (part == 1) {
            normal.y -= halfLength;
        } else {
            normal.y += halfLength;
        }
        if (phDot3(normal, travelled) > 0.0f) {
            return 0;  // on the way out
        }
        normal = normal * (1.0f / sqrtf(phDot3(normal, normal)));
        const float behind = phDot3(position - segment->end, normal);
        phSegmentHit_SetCommon(hit, t, phSelect(-behind, 0.0f, behind), static_cast<uint16_t>(part), 0, 1);
        hit->m_position = position;
        hit->m_normal = normal;
    }
    return 1;
}

/** One crossing of a segment, for slot 20. `travelled` leads there from `from`, an end in the capsule's frame. */
static void WriteCrossing(const phBoundTaperedCapsuleLayout* capsule, const phSegment* segment, const phVec4& from,
                          const phVec4& position, const phVec4& travelled, float t, int part, uint8_t startsOutside,
                          phSegmentHit* hit) {
    const phVec4 local = from + travelled;
    phVec4 normal = {0.0f, 0.0f, 0.0f, 0.0f};
    phBoundTaperedCapsule_NormalAt(&normal, capsule, &local, part);
    phSegmentHit_SetCommon(hit, t, fabsf(phDot3(position - segment->end, normal)), static_cast<uint16_t>(part), 0,
                           startsOutside);
    hit->m_position = position;
    hit->m_normal = normal;
}

/**
 * Slot 20 @ 0x8233ADA8 | size: 0x278
 *
 * Both crossings of a local-space segment with the plain capsule: the first in
 * `first`, a second one in `last`. Without `first`, `last` is not written and the
 * result is at most 1. The limits of the other bounds are ignored. Nothing is
 * found if both ends are inside.
 */
int phBoundTaperedCapsule_TestSegmentBothWays(const void* thisPtr, const phSegment* segment, phSegmentHit* first,
                                              phSegmentHit* last, float /*maxT*/, float /*minT*/) {
    const phBoundTaperedCapsuleLayout* capsule = phLayout<phBoundTaperedCapsuleLayout>(thisPtr);
    const phVec4 start = ToCapsuleFrame(capsule, segment->start);
    const phVec4 end = ToCapsuleFrame(capsule, segment->end);
    if (phBoundTaperedCapsule_ContainsPointInFrame(capsule, &start) &&
        phBoundTaperedCapsule_ContainsPointInFrame(capsule, &end)) {
        return 0;
    }
    float tNear, tFar, alongNear, alongFar;
    int partNear, partFar;
    const int crossings = phBoundTaperedCapsule_ClipSegment(capsule, &start, &end, &tNear, &tFar, &alongNear,
                                                            &alongFar, &partNear, &partFar);
    if (crossings == 0) {
        return 0;
    }
    if (first == nullptr) {
        return 1;
    }
    const phVec4 travelled = (segment->end - segment->start) * tNear;
    WriteCrossing(capsule, segment, start, segment->start + travelled, travelled, tNear, partNear, 1, first);
    if (crossings == 1 || last == nullptr) {
        return 1;
    }
    const phVec4 back = (segment->start - segment->end) * (1.0f - tFar);
    WriteCrossing(capsule, segment, end, back + segment->end, back, tFar, partFar, 0, last);
    return 2;
}

/** Slot 21 @ 0x8233B6F8 | size: 0x1C0. Tests a sphere given in local space. */
uint8_t phBoundTaperedCapsule_TestSphere(const void* thisPtr, const phVec4* centre, float radius, phSegmentHit* hit) {
    return phCapsule_TestSphere<phBoundTaperedCapsuleLayout>(thisPtr, centre, radius, hit);
}

/** Slot 22 @ 0x8233BC28 | size: 0x4D0. Tests a moving sphere, see phBoundCapsule_TestMovingSphere. */
uint8_t phBoundTaperedCapsule_TestMovingSphere(void* thisPtr, const phVec4* start, const phVec4* travel, float radius,
                                               float travelLength, phSegmentHit* hit, uint8_t firstContact) {
    return phCapsule_TestMovingSphere<phBoundTaperedCapsuleLayout>(thisPtr, start, travel, radius, travelLength, hit,
                                                                   firstContact);
}

// ── World-space sphere tests ────────────────────────────────────────────────

/** The part of the shape that is nearest to a sphere, for slots 23 and 24. */
struct TaperedCapsuleReach {
    float along;         // place on the axis, from end A
    float reach;         // largest distance from the axis at which the sphere touches
    bool  beforeSide;    // the sphere is at the ball of end A
};

/**
 * `along` is where the centre of the sphere is along the axis. For the two balls
 * the original forgets to add the radius of the sphere to `reach`.
 */
static TaperedCapsuleReach ReachAt(const phBoundTaperedCapsuleLayout* capsule, float along, float radius) {
    const float sine = capsule->m_taperSine.x;
    const float length = capsule->m_length.x;
    const float radiusA = capsule->m_radiusA.x + radius;
    const float sideStart = sine * radiusA;
    const float sideEnd = (capsule->m_radiusB.x + radius) * sine + length;
    if (along - sideStart < 0.0f) {
        return {0.0f, capsule->m_radiusA.x, true};
    }
    if (along - sideEnd < 0.0f) {
        return {along, radiusA * capsule->m_taperCosine.x - (along - sideStart) * sine, false};
    }
    return {length, capsule->m_radiusB.x, false};
}

/** Slot 24 @ 0x8233B8B8 | size: 0x190. Tests a sphere given in world space. The part is not set. */
uint8_t phBoundTaperedCapsule_TestWorldSphere(const void* thisPtr, const phVec4* centre, float radius,
                                              phSegmentHit* hit) {
    const phBoundTaperedCapsuleLayout* capsule = phLayout<phBoundTaperedCapsuleLayout>(thisPtr);
    const TaperedCapsuleReach part =
        ReachAt(capsule, phDot3(*centre - capsule->m_worldEndA, capsule->m_worldAxis), radius);
    const phVec4 onAxis = capsule->m_worldAxis * part.along + capsule->m_worldEndA;
    const float distanceSq = phDot3(onAxis - *centre, onAxis - *centre);
    if (!(part.reach * part.reach - distanceSq >= 0.0f)) {
        return 0;
    }
    if (hit != nullptr) {
        // At the side, and also at the ball of end B, the normal leans by the taper.
        const float distance = sqrtf(distanceSq);
        const float lean = part.beforeSide ? 0.0f : capsule->m_taperSine.x;
        const float depth = part.reach - distance * (part.beforeSide ? 1.0f : capsule->m_taperCosine.x);
        phVec4 normal = capsule->m_worldAxis * (distance * lean) + (*centre - onAxis);
        normal = normal * (1.0f / sqrtf(phDot3(normal, normal)));
        phSegmentHit_SetCommon(hit, 0.0f, depth, 0xFFFF, 0, depth < radius);
        hit->m_position = *centre - normal * (radius - depth);
        hit->m_normal = normal;
    }
    return 1;
}

/**
 * Slot 23 @ 0x8233BA48 | size: 0x1E0
 *
 * The world-space sphere test for vector registers: `centre` and `radius` (a
 * splat) come in v1 and v2, and the depth goes out as a splat.
 */
uint8_t phBoundTaperedCapsule_TestWorldSphereVec(const void* thisPtr, const phVec4* centre, phVec4* outPosition,
                                                 phVec4* outNormal, phVec4* outDepth, const phVec4* radius) {
    const phBoundTaperedCapsuleLayout* capsule = phLayout<phBoundTaperedCapsuleLayout>(thisPtr);
    const TaperedCapsuleReach part =
        ReachAt(capsule, phDot3(capsule->m_worldAxis, *centre - capsule->m_worldEndA), radius->x);
    const phVec4 onAxis = capsule->m_worldAxis * part.along + capsule->m_worldEndA;
    const float distanceSq = phDot3(onAxis - *centre, onAxis - *centre);
    if (!(part.reach * part.reach >= distanceSq)) {
        return 0;
    }
    const float distance = sqrtf(distanceSq);
    const float lean = part.beforeSide ? 0.0f : capsule->m_taperSine.x;
    const float depth = part.reach - distance * (part.beforeSide ? 1.0f : capsule->m_taperCosine.x);
    phVec4 normal = capsule->m_worldAxis * (lean * distance) + (*centre - onAxis);
    normal = normal * (1.0f / sqrtf(phDot3(normal, normal)));
    *outPosition = *centre - normal * (radius->x - depth);
    *outNormal = normal;
    *outDepth = {depth, depth, depth, capsule->m_radiusA.w};
    return 1;
}

// ── Contacts ────────────────────────────────────────────────────────────────

/** Slot 28 @ 0x8233C760 | size: 0x4F0. Contact between this capsule (object A) and a sphere (object B). */
bool phBoundTaperedCapsule_FindImpactsToSphere(void* thisPtr, phImpactListLayout* impacts) {
    return phCapsule_FindImpactsToSphere(thisPtr, impacts);
}

/** Slot 29 @ 0x8233CC50 | size: 0x1A38. Contacts between this capsule (object A) and a plain one (object B). */
bool phBoundTaperedCapsule_FindImpactsToCapsule(void* thisPtr, phImpactListLayout* impacts) {
    return phCapsule_FindImpactsToCapsule<phBoundTaperedCapsuleLayout>(thisPtr, impacts);
}

/** Slot 36, Load_v110 @ 0x8233E688 | size: 0x1BC. The file has one radius, for both ends. */
bool phBoundTaperedCapsule_Load(void* thisPtr, void* tokenizer) {
    const float length = phBoundLoad_NamedFloat(tokenizer);
    const float radius = phBoundLoad_NamedFloat(tokenizer);
    phBoundTaperedCapsule_SetDimensions(thisPtr, radius, radius, length);
    phBoundLoad_Centroids(thisPtr, tokenizer);
    if (phBoundLoad_MaterialCount(tokenizer) == 1) {
        phLayout<phBoundTaperedCapsuleLayout>(thisPtr)->m_materialId = phBound_LoadMaterial(tokenizer);
    }
    return true;
}

namespace rage {

/** Slot 12 @ 0x8233A8E8 | size: 0x8 */
uint32_t phBoundTaperedCapsule::GetMaterialIndex() {
    return phLayout<phBoundTaperedCapsuleLayout>(this)->m_materialId;
}

/** Slot 13 @ 0x8233A8F0 | size: 0x8 */
void phBoundTaperedCapsule::SetMaterialIndex(uint32_t idx) {
    phLayout<phBoundTaperedCapsuleLayout>(this)->m_materialId = idx;
}

/** Slot 8 @ 0x8233A898 | size: 0x2C. Volume of a plain capsule with end A's radius. */
float phBoundTaperedCapsule::GetVolume() {
    const phBoundTaperedCapsuleLayout* capsule = phLayout<phBoundTaperedCapsuleLayout>(this);
    const float radius = capsule->m_radiusA.x;
    return (radius * 1.3333334f + capsule->m_length.x) * radius * radius * 3.1415927f;
}

/** Slot 11 @ 0x8233A8C8 | size: 0x20. Selects the bound's material. */
void phBoundTaperedCapsule::UpdateBound() {
    phBound_SelectMaterial(phLayout<phBoundTaperedCapsuleLayout>(this)->m_materialId);
}

/** Slot 37 @ 0x8233AA00 | size: 0x104. Rebuilds the box and both radii. */
void phBoundTaperedCapsule::RecalcBounds() {
    phBoundTaperedCapsuleLayout* capsule = phLayout<phBoundTaperedCapsuleLayout>(this);
    const phVec4 zero = {0.0f, 0.0f, 0.0f, 0.0f};
    const float radius = phLargerRadius(capsule);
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

} // namespace rage
