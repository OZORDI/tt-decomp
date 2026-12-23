/**
 * ph_bound_sphere.cpp — rage::phBoundSphere [vtable @ 0x82058584].
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_bound_load.hpp"
#include "ph_segment_tests.hpp"
#include "ph_impact_list.hpp"
#include "ph_physics.hpp"

/**
 * phIntersectSegmentSphere @ 0x8223DF98 | size: 0x180
 *
 * Intersects a segment with a sphere at the origin. `start` is the segment
 * start relative to the centre. Returns the number of crossings stored:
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
    const float discriminant = (radiusSq - startSq) * lengthSq + along * along;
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
void phBoundSphere_vfn_37(void* thisPtr) {
    phBoundSphereLayout* sphere = phLayout<phBoundSphereLayout>(thisPtr);
    const float radius = sphere->m_radiusAboutCentroid;
    sphere->m_radiusAboutOrigin = radius;
    sphere->m_boxMax = phSplat(radius);
    sphere->m_boxMin = phSplat(-radius);
    if (sphere->m_hasCentroidOffset) {
        const phVec4 offset = sphere->m_centroidOffset;
        sphere->m_boxMax = sphere->m_boxMax + offset;
        sphere->m_boxMin = sphere->m_boxMin + offset;
        sphere->m_radiusAboutOrigin += sqrtf(phDot3(offset, offset));
    }
}

/**
 * Constructor @ 0x822954C8 | size: 0x7C
 *
 * Unit sphere at the origin. The factory passes 1.0 in f1, which is not read.
 */
void phBoundSphere_Constructor(void* thisPtr) {
    phBound_Constructor(thisPtr);
    phBoundSphereLayout* sphere = phLayout<phBoundSphereLayout>(thisPtr);
    sphere->m_pVtable = 0x82058584;
    sphere->m_type = PH_BOUND_SPHERE;
    sphere->m_radiusAboutCentroid = 1.0f;
    sphere->m_radius = phSplat(1.0f);
    sphere->m_materialId = 0;
    sphere->m_centroidOffset = {0.0f, 0.0f, 0.0f, 0.0f};
    phBoundSphere_vfn_37(thisPtr);
    for (uint32_t& value : sphere->m_unk84) {
        value = 0;
    }
}

/**
 * Slot 9 @ 0x82295678 | size: 0x30
 *
 * Solid sphere, 2/5 m r^2 in every lane. The original returns the vector by
 * value (r3 result, r4 bound, f1 mass).
 */
void phBoundSphere_GetInertia(phVec4* outInertia, const void* thisPtr, float mass) {
    const float radius = phLayout<phBoundSphereLayout>(thisPtr)->m_radiusAboutCentroid;
    *outInertia = phSplat(radius * radius * mass * 0.4f);  // @ 0x825C9A40
}

/** Slot 7 @ 0x82295548 | size: 0x50. Unlike the shared slot 7, bypasses slot 6. */
void phBoundSphere_AddCentroidOffset(void* thisPtr, const phVec4* offset) {
    phBoundLayout* bound = phLayout<phBoundLayout>(thisPtr);
    bound->m_centroidOffset = *offset + bound->m_centroidOffset;
    bound->m_hasCentroidOffset = phAnyNonZero3(bound->m_centroidOffset);
    phGuestVCall<37>(thisPtr);
}

/**
 * Slot 18 @ 0x82295C70 | size: 0x158
 *
 * Tests a local-space point. If it is inside and `hit` is given, records how
 * to push it out: the surface point, the normal and the depth. At the exact
 * centre the normal is +y and the depth the full radius.
 */
uint8_t phBoundSphere_ContainsPoint(const void* thisPtr, const phVec4* point, phSegmentHit* hit) {
    const phBoundSphereLayout* sphere = phLayout<phBoundSphereLayout>(thisPtr);
    phVec4 local = *point;
    if (sphere->m_hasCentroidOffset) {
        local = local - sphere->m_centroidOffset;
    }
    const float radius = sphere->m_radiusAboutCentroid;
    const float distanceSq = phDot3(local, local);
    if (distanceSq > radius * radius) {
        return 0;
    }
    if (hit == nullptr) {
        return 1;
    }

    phVec4 normal = {0.0f, 1.0f, 0.0f, 0.0f};  // @ 0x825CB7A0
    float distance = 0.0f;
    if (distanceSq > 1e-6f) {  // @ 0x82079B10
        distance = sqrtf(distanceSq);
        normal = local * (1.0f / distance);
        normal.w = 0.0f;
    }
    const float depth = radius - distance;
    hit->m_position = *point + normal * depth;
    hit->m_normal = normal;
    hit->m_t = 0.0f;
    hit->m_depth = depth;
    hit->m_materialId = sphere->m_materialId;
    hit->m_unk3C = -1;
    hit->m_part = 0;
    hit->m_feature = 2;
    hit->m_startsOutside = 0;
    hit->m_compositePart = 0;
    return 1;
}

/**
 * Slot 19 @ 0x82295DC8 | size: 0x1D4
 *
 * First entry of a local-space segment into the sphere. A segment that starts
 * inside does not hit, nor does one that enters at or beyond `maxT`. `hit` may
 * be null.
 */
uint8_t phBoundSphere_TestSegment(const void* thisPtr, const phSegment* segment, phSegmentHit* hit, float maxT) {
    const phBoundSphereLayout* sphere = phLayout<phBoundSphereLayout>(thisPtr);
    phVec4 start = segment->start;
    if (sphere->m_hasCentroidOffset) {
        start = start - sphere->m_centroidOffset;
    }
    const float radiusSq = sphere->m_radiusAboutCentroid * sphere->m_radiusAboutCentroid;
    if (phDot3(start, start) < radiusSq) {
        return 0;
    }

    const phVec4 delta = segment->end - segment->start;
    float t;
    if (phIntersectSegmentSphere(&start, &delta, radiusSq, &t, nullptr, true) <= 0 || !(t < maxT)) {
        return 0;
    }
    if (hit != nullptr) {
        const phVec4 travelled = delta * t;
        hit->m_t = t;
        hit->m_part = 0;
        hit->m_feature = 2;
        hit->m_startsOutside = 1;
        hit->m_compositePart = 0;
        hit->m_materialId = sphere->m_materialId;
        hit->m_unk3C = -1;
        hit->m_position = segment->start + travelled;
        hit->m_normal = phNormalize3(start + travelled);
        const float behind = -phDot3(segment->end - hit->m_position, hit->m_normal);
        hit->m_depth = phSelect(behind, behind, 0.0f);
    }
    return 1;
}

/** One crossing of a segment with the sphere. `start` is relative to the centre. */
static void WriteCrossing(const phBoundSphereLayout* sphere, const phSegment* segment, const phVec4& start,
                          const phVec4& delta, float t, uint8_t startsOutside, phSegmentHit* hit) {
    const phVec4 travelled = delta * t;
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
int phBoundSphere_TestSegmentBothWays(const void* thisPtr, const phSegment* segment, phSegmentHit* first,
                                      phSegmentHit* last, float maxT, float minT) {
    const phBoundSphereLayout* sphere = phLayout<phBoundSphereLayout>(thisPtr);
    phVec4 start = segment->start;
    if (sphere->m_hasCentroidOffset) {
        start = start - sphere->m_centroidOffset;
    }
    const float radiusSq = sphere->m_radiusAboutCentroid * sphere->m_radiusAboutCentroid;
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
            WriteCrossing(sphere, segment, start, delta, tNear, startsOutside, first);
        }
    }
    if (crossings == 2) {
        if (tFar > minT) {
            hits++;
            if (last != nullptr) {
                WriteCrossing(sphere, segment, start, delta, tFar, startsOutside, last);
            }
        }
    } else if (crossings == 1 && tNear > minT && last != nullptr) {
        WriteCrossing(sphere, segment, start, delta, tNear, startsOutside, last);
    }
    return hits;
}

/** Slots 21 and 24: a sphere of `radius` at `centre` against the bound centred at `boundCentre`. */
static uint8_t TestSphereAt(const phBoundSphereLayout* sphere, const phVec4& centre, const phVec4& relative, float radius,
                            phSegmentHit* hit) {
    const float distanceSq = phDot3(relative, relative);
    const float reach = sphere->m_radiusAboutCentroid + radius;
    if (!(reach * reach > distanceSq)) {
        return 0;
    }
    if (hit != nullptr) {
        phVec4 normal = {0.0f, 1.0f, 0.0f, 0.0f};  // @ 0x825CB7A0
        float distance = 0.0f;
        if (distanceSq > 1e-12f) {  // @ 0x82079C58
            distance = sqrtf(distanceSq);
            normal = phScale3(relative, 1.0f / distance);
        }
        const float depth = reach - distance;
        phSegmentHit_SetCommon(hit, 0.0f, depth, 0, sphere->m_materialId, depth < radius);
        hit->m_position = centre - normal * (distance - sphere->m_radiusAboutCentroid);
        hit->m_normal = normal;
    }
    return 1;
}

/** Slot 21 @ 0x82296300 | size: 0x134. Tests a sphere given in local space. */
uint8_t phBoundSphere_TestSphere(const void* thisPtr, const phVec4* centre, float radius, phSegmentHit* hit) {
    const phBoundSphereLayout* sphere = phLayout<phBoundSphereLayout>(thisPtr);
    phVec4 relative = *centre;
    if (sphere->m_hasCentroidOffset) {
        relative = relative - sphere->m_centroidOffset;
    }
    return TestSphereAt(sphere, *centre, relative, radius, hit);
}

/** Slot 24 @ 0x82296A10 | size: 0x124. Tests a sphere given in world space. */
uint8_t phBoundSphere_TestWorldSphere(const void* thisPtr, const phVec4* centre, float radius, phSegmentHit* hit) {
    const phBoundSphereLayout* sphere = phLayout<phBoundSphereLayout>(thisPtr);
    return TestSphereAt(sphere, *centre, *centre - sphere->m_worldCentroid, radius, hit);
}

/**
 * Slot 23 @ 0x82296B38 | size: 0x16C
 *
 * The world-space sphere test for vector registers: `centre` and `radius` (a
 * splat) come in v1 and v2, and the depth goes out as a splat.
 */
uint8_t phBoundSphere_TestWorldSphereVec(const void* thisPtr, const phVec4* centre, phVec4* outPosition,
                                         phVec4* outNormal, phVec4* outDepth, const phVec4* radius) {
    const phBoundSphereLayout* sphere = phLayout<phBoundSphereLayout>(thisPtr);
    const phVec4 relative = *centre - sphere->m_worldCentroid;
    const phVec4 reach = sphere->m_radius + *radius;
    const float distanceSq = phDot3(relative, relative);
    if (!(reach.x * reach.x > distanceSq && reach.y * reach.y > distanceSq && reach.z * reach.z > distanceSq)) {
        return 0;
    }

    phVec4 normal = {0.0f, 1.0f, 0.0f, 0.0f};  // @ 0x825CB7A0
    float distance = 0.0f;
    if (distanceSq > 1e-12f) {
        distance = sqrtf(distanceSq);
        normal = phScale3(relative, 1.0f / distance);
    }
    *outDepth = reach - phSplat(distance);
    *outNormal = normal;
    const phVec4 above = phSplat(distance) - sphere->m_radius;
    *outPosition = {centre->x - normal.x * above.x, centre->y - normal.y * above.y, centre->z - normal.z * above.z,
                    centre->w - normal.w * above.w};
    return 1;
}

/** A vector perpendicular to `axis`, from its smallest component. Not normalised. */
static phVec4 PerpendicularTo(const phVec4& axis) {
    if (axis.x <= axis.y && axis.x <= axis.z) {
        return {-(axis.y * axis.y) - axis.z * axis.z, axis.x * axis.y, axis.z * axis.x, 0.0f};
    }
    if (axis.y <= axis.z) {
        return {axis.y * axis.x, -(axis.x * axis.x) - axis.z * axis.z, axis.y * axis.z, 0.0f};
    }
    return {axis.z * axis.x, axis.z * axis.y, -(axis.x * axis.x) - axis.y * axis.y, 0.0f};
}

/**
 * Slot 22 @ 0x82296438 | size: 0x5D4
 *
 * A sphere of `radius` that moves by `travel` (of length `travelLength`) from
 * `start`, in local space. With `firstContact` the hit is where the surfaces
 * first meet; otherwise it is the point of the path nearest to the centre.
 */
uint8_t phBoundSphere_TestMovingSphere(const void* thisPtr, const phVec4* start, const phVec4* travel, float radius,
                                       float travelLength, phSegmentHit* hit, uint8_t firstContact) {
    const phBoundSphereLayout* sphere = phLayout<phBoundSphereLayout>(thisPtr);
    phVec4 from = *start;
    if (sphere->m_hasCentroidOffset) {
        from = from - sphere->m_centroidOffset;
    }
    float t = phSegment_NearestToOrigin(&from, travel);
    phVec4 nearest = *travel * t + from;
    float distanceSq = phDot3(nearest, nearest);
    const float reach = sphere->m_radiusAboutCentroid + radius;
    if (distanceSq > reach * reach) {
        return 0;
    }

    phVec4 normal;
    phVec4 position;
    float depth;
    if (distanceSq > 0.0f) {
        if (!firstContact) {
            if (hit == nullptr) {
                return 1;
            }
            const float distance = sqrtf(distanceSq);
            depth = reach - distance;
            normal = phScale3(nearest, 1.0f / distance);
            position = nearest - normal * (radius - depth);
        } else {
            if (!(travelLength > 1e-6f) || t <= 0.0f) {  // @ 0x82079B10
                return 0;
            }
            const float inverse = 1.0f / travelLength;
            if (t >= 1.0f) {
                // Nearest point of the whole line, not of the segment.
                t = -phDot3(from, *travel * inverse) * inverse;
                nearest = *travel * t + from;
                distanceSq = phDot3(nearest, nearest);
            }
            const float halfChordSq = reach * reach - distanceSq;
            const float halfChord = halfChordSq > 1e-6f ? sqrtf(halfChordSq) : 0.0f;
            depth = travelLength - t * travelLength + halfChord;
            if (depth > travelLength || depth < 0.0f) {
                return 0;
            }
            if (hit == nullptr) {
                return 1;
            }
            const phVec4 contact = nearest - *travel * inverse * halfChord;
            t = t - halfChord * inverse;
            normal = phNormalize3(contact);
            position = contact - normal * radius;
        }
    } else {
        // The path runs through the centre.
        if (!firstContact) {
            if (hit == nullptr) {
                return 1;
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
                return 0;
            }
            depth = (1.0f - t) * travelLength + sphere->m_radiusAboutCentroid + radius;
            if (depth > travelLength) {
                return 0;
            }
            if (hit == nullptr) {
                return 1;
            }
            normal = phScale3(*travel, 1.0f / -travelLength);
        }
        position = normal * sphere->m_radiusAboutCentroid + nearest;
    }

    if (sphere->m_hasCentroidOffset) {
        position = position + sphere->m_centroidOffset;
    }
    phSegmentHit_SetCommon(hit, t, depth, 0, sphere->m_materialId, 0);
    hit->m_position = position;
    hit->m_normal = normal;
    return 1;
}

/**
 * Slot 28 @ 0x82295898 | size: 0x3D4
 *
 * Contact between this sphere (object A) and a sphere (object B). First looks
 * for the moment of contact during the step, then for an overlap at its end.
 */
bool phBoundSphere_FindImpactsToSphere(void* thisPtr, phImpactListLayout* impacts) {
    const phMat44* matrixA = phGuestPtr<phMat44>(impacts->m_pMatrix[0]);
    const phMat44* matrixB = phGuestPtr<phMat44>(impacts->m_pMatrix[1]);
    const phBoundLayout* other = phGuestPtr<phBoundLayout>(impacts->m_pBound[1]);
    const float otherRadius = other->m_radiusAboutCentroid;

    const phVec4 separation = matrixB->row[3] - matrixA->row[3];
    phVec4 travel;
    phImpactList_RelativeTravel(matrixA, &impacts->m_lastMatrix[0], &impacts->m_lastMatrix[1].row[3], &separation,
                                &travel);
    phVec4 centre = separation;
    if (other->m_hasCentroidOffset) {
        centre = centre + other->m_centroidOffset;
    }
    const phVec4 localCentre = phUnrotate(*matrixA, centre);

    phSegmentHit hit;
    phSegmentHit_Reset(&hit);
    phVec4 positionB = {0.0f, 0.0f, 0.0f, 0.0f};
    bool found = false;
    const float travelSq = phDot3(travel, travel);
    if (travelSq > 1e-6f) {
        // `travel` is still in world axes here, although the test takes local ones.
        const phVec4 start = localCentre - travel;
        if (phGuestVCall<22, uint8_t>(thisPtr, static_cast<const phVec4*>(&start), static_cast<const phVec4*>(&travel),
                                      otherRadius, sqrtf(travelSq), &hit, static_cast<uint8_t>(1))) {
            const phVec4 direction = phNormalize3(travel);
            positionB = direction * hit.m_depth + hit.m_position;
            hit.m_depth = -(phDot3(direction, hit.m_normal) * hit.m_depth);
            found = true;
        }
    }
    if (!found && phGuestVCall<21, uint8_t>(thisPtr, &localCentre, otherRadius, &hit)) {
        positionB = hit.m_position - hit.m_normal * hit.m_depth;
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
bool phBoundSphere_Load(void* thisPtr, void* tokenizer) {
    phBoundSphereLayout* sphere = phLayout<phBoundSphereLayout>(thisPtr);
    const float radius = phBoundLoad_NamedFloat(tokenizer);
    sphere->m_radiusAboutCentroid = radius;
    sphere->m_radius = phSplat(radius);
    phGuestVCall<37>(thisPtr);
    phBoundLoad_Centroids(thisPtr, tokenizer);
    if (phBoundLoad_MaterialCount(tokenizer) > 0) {
        sphere->m_materialId = phBound_LoadMaterial(tokenizer);
    }
    return true;
}

namespace rage {

/** Slot 11 @ 0x82295478 | size: 0x20 */
const phMaterial* phBoundSphere::GetMaterial() {
    return phBound_GetMaterial(phLayout<phBoundSphereLayout>(this)->m_materialId);
}

/**
 * Slot 12 @ 0x82295498 | size: 0x8
 *
 * The original returns the material id at +0x80; the declaration in
 * ph_physics.hpp has no return value.
 */
void phBoundSphere::GetMaterialIndex() {}

/** Slot 13 @ 0x822954A0 | size: 0x8 */
void phBoundSphere::SetMaterialIndex(uint32_t index) {
    phLayout<phBoundSphereLayout>(this)->m_materialId = index;
}

/** Slot 8 @ 0x822954A8 | size: 0x1C */
float phBoundSphere::ComputeVolume() {
    const float radius = phLayout<phBoundSphereLayout>(this)->m_radiusAboutCentroid;
    return radius * radius * radius * 4.1887903f;  // 4/3 pi @ 0x82079C30
}

/** Slot 33 @ 0x82295860 | size: 0x34. Reach along `direction`, about the centroid if `flags` is set. */
float phBoundSphere::GetProjectedExtent(const float* direction, uint8_t flags) {
    const phBoundSphereLayout* sphere = phLayout<phBoundSphereLayout>(this);
    if (flags != 0) {
        return sphere->m_radiusAboutCentroid;
    }
    return phDot3(sphere->m_centroidOffset, *reinterpret_cast<const phVec4*>(direction)) +
           sphere->m_radiusAboutCentroid;
}

} // namespace rage
