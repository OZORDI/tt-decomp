/**
 * ph_bound_capsule.cpp — rage::phBoundCapsule (vtable 0x82058AAC): a capsule
 * on the local y axis.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * m_length is the distance between the cap centres, so the capsule is
 * m_length + 2 * m_radius tall. Its parts are numbered 0 for the cap at -y, 1
 * for the cap at +y and 2 for the side. TODO: the test against a mesh (slot 29,
 * 0x822A4DC8). Functions that carried the phBoundCapsule name but are not about
 * bounds are in ph_bound_misnamed.cpp.
 */

#include "ph_bound_load.hpp"
#include "ph_impact_list.hpp"
#include "ph_segment_tests.hpp"
#include "ph_physics.hpp"
#include <string.h>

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
    const phBoundCapsuleLayout* capsule = phLayout<phBoundCapsuleLayout>(thisPtr);
    phVec4 local = *point;
    if (capsule->m_hasCentroidOffset) {
        local = local - capsule->m_centroidOffset;
    }
    if ((static_cast<rage::phBoundCapsule*>(thisPtr)->TestPointContainment(&local.x) & 0xFF) == 0) {
        return 0;
    }
    if (hit == nullptr) {
        return 1;
    }

    // From the nearest point on the core segment to the tested point.
    const float halfLength = capsule->m_length.x * 0.5f;
    phVec4 outward = local;
    uint16_t part;
    if (local.y < -halfLength) {
        part = 0;
        outward.y += halfLength;
    } else if (local.y > halfLength) {
        part = 1;
        outward.y -= halfLength;
    } else {
        part = 2;
        outward.y = 0.0f;
    }

    phVec4 normal = {1.0f, 0.0f, 0.0f, 0.0f};  // on the axis; @ 0x825CB790
    float depth = capsule->m_radius.x;
    const float distanceSq = phDot3(outward, outward);
    if (distanceSq > 1e-12f) {  // @ 0x82079C58
        const float distance = sqrtf(distanceSq);
        normal = outward * (1.0f / distance);
        normal.w = 0.0f;
        depth = capsule->m_radius.x - distance;
    }

    hit->m_position = *point + normal * depth;
    hit->m_normal = normal;
    hit->m_t = 0.0f;
    hit->m_depth = depth;
    hit->m_materialId = capsule->m_materialId;
    hit->m_unk3C = -1;
    hit->m_unk40 = part;
    hit->m_unk42 = 2;
    hit->m_unk44 = 0;
    hit->m_unk46 = 0;
    return 1;
}

// ── Segment tests ───────────────────────────────────────────────────────────

/** The point in the capsule's own frame, where it is centred at the origin. */
static phVec4 ToCapsuleFrame(const phBoundCapsuleLayout* capsule, const phVec4& point) {
    return capsule->m_hasCentroidOffset ? point - capsule->m_centroidOffset : point;
}

static bool IsInsideCapsule(const phBoundCapsuleLayout* capsule, const phVec4& local) {
    rage::phBoundCapsule* bound = reinterpret_cast<rage::phBoundCapsule*>(const_cast<phBoundCapsuleLayout*>(capsule));
    return (bound->TestPointContainment(&local.x) & 0xFF) != 0;
}

/** @ 0x822A4808 | size: 0xD0. Unit normal at a point on the surface of the given part. */
void phBoundCapsule_NormalAt(phVec4* out, const phBoundCapsuleLayout* capsule, const phVec4* local, int part) {
    if (part == 2) {
        out->x = local->x;
        out->z = local->z;
        out->y = 0.0f;
    } else if (part == 1) {
        *out = *local;
        out->y -= capsule->m_length.x * 0.5f;
    } else {
        *out = *local;
        out->y += capsule->m_length.x * 0.5f;
    }
    *out = phNormalize3(*out);
}

static bool IsInRange01(float t) {
    return t >= 0.0f && t <= 1.0f;
}

/** Where `y` lies between the cap centres, from 0 at -y to 1 at +y. Not limited. */
static float AlongAxis(const phBoundCapsuleLayout* capsule, float y, float halfLength) {
    return capsule->m_length.x > 1e-6f ? (y + halfLength) / capsule->m_length.x : 0.5f;
}

template <typename T>
static void Swap(T* a, T* b) {
    const T old = *a;
    *a = *b;
    *b = old;
}

/** Replaces the crossings with the infinite cylinder that lie beyond one end by those with the cap there. */
static void ClipToCap(const phBoundCapsuleLayout* capsule, const phVec4* start, const phVec4& delta, float capCentreY,
                      int part, bool replaceNear, bool replaceFar, float* outNear, float* outFar, int* outPartNear,
                      int* outPartFar) {
    if (!replaceNear && !replaceFar) {
        return;
    }
    const phVec4 offset = {start->x, start->y - capCentreY, start->z, 0.0f};
    const float along = phDot3(offset, delta);
    const float lengthSq = phDot3(delta, delta);
    const float discriminant =
        along * along - (phDot3(offset, offset) - capsule->m_radius.x * capsule->m_radius.x) * lengthSq;
    if (!(discriminant > 0.0f)) {
        return;
    }
    const float root = sqrtf(discriminant);
    const float inverse = 1.0f / lengthSq;
    if (replaceNear) {
        *outPartNear = part;
        *outNear = (-along - root) * inverse;
    }
    if (replaceFar) {
        *outPartFar = part;
        *outFar = (root - along) * inverse;
    }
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
    *outNear = -1.0f;
    *outFar = -1.0f;
    *outPartNear = -1;
    *outPartFar = -1;

    const phVec4 delta = *end - *start;
    const float horizontalSq = delta.x * delta.x + delta.z * delta.z;
    const float radiusSq = capsule->m_radius.x * capsule->m_radius.x;
    const float startSq = start->z * start->z + start->x * start->x;
    const float halfLength = capsule->m_length.x * 0.5f;
    float nearY;
    float farY;
    if (horizontalSq > 1e-6f) {
        const float cross = start->z * delta.x - start->x * delta.z;
        if (cross * cross > radiusSq * horizontalSq) {
            return 0;
        }
        const float along = start->z * delta.z + start->x * delta.x;
        const float discriminant = along * along - (startSq - radiusSq) * horizontalSq;
        const float root = discriminant > 0.0f ? sqrtf(discriminant) : 0.0f;
        const float inverse = 1.0f / horizontalSq;
        *outFar = (root - along) * inverse;
        *outNear = (-along - root) * inverse;
        nearY = *outNear * delta.y + start->y;
        farY = *outFar * delta.y + start->y;
        if (nearY >= -halfLength && nearY <= halfLength) {
            *outPartNear = 2;
        }
        if (farY >= -halfLength && farY <= halfLength) {
            *outPartFar = 2;
        }
        if (*outPartNear != 2 || *outPartFar != 2) {
            ClipToCap(capsule, start, delta, -halfLength, 0, nearY < -halfLength, farY < -halfLength, outNear, outFar,
                      outPartNear, outPartFar);
            ClipToCap(capsule, start, delta, halfLength, 1, nearY > halfLength, farY > halfLength, outNear, outFar,
                      outPartNear, outPartFar);
        }
    } else {
        // Along the axis, through both caps.
        const float heightSq = radiusSq - startSq;
        if (!(fabsf(delta.y) > 1e-6f) || heightSq <= 0.0f) {
            return 0;
        }
        *outPartNear = 0;
        *outPartFar = 1;
        const float height = sqrtf(heightSq);
        nearY = height - halfLength;  // the original's sign: the inner side of the lower cap sphere
        farY = height + halfLength;
        const float inverse = 1.0f / delta.y;
        *outNear = (nearY - start->y) * inverse;
        *outFar = (farY - start->y) * inverse;
    }

    const bool farHits = *outPartFar != -1 && IsInRange01(*outFar);
    if (*outPartNear != -1 && IsInRange01(*outNear)) {
        *outAlongNear = AlongAxis(capsule, nearY, halfLength);
        if (!farHits) {
            return 1;
        }
        *outAlongFar = AlongAxis(capsule, farY, halfLength);
        if (*outNear > *outFar) {
            Swap(outNear, outFar);
            Swap(outPartNear, outPartFar);
            Swap(outAlongNear, outAlongFar);
        }
        return 2;
    }
    if (farHits) {
        *outNear = *outFar;
        *outAlongNear = AlongAxis(capsule, farY, halfLength);
        *outPartNear = *outPartFar;
        return 1;
    }
    return 0;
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
    if (IsInsideCapsule(capsule, start)) {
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
                           IsInsideCapsule(capsule, from));
    hit->m_position = segment->start + travelled;
    hit->m_normal = normal;
}

/**
 * Slot 20 @ 0x822A3648 | size: 0x300
 *
 * Both crossings of a local-space segment: `first` for one before `maxT`,
 * `last` for one after `minT`. Either may be null. A single crossing can fill
 * both but counts once, as `first`. Unlike the sphere, this sets m_unk44 if the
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
    const phBoundCapsuleLayout* capsule = phLayout<phBoundCapsuleLayout>(thisPtr);
    // From the nearest point of the axis to the sphere. m_centroidOffset is zero if it is not used.
    phVec4 relative = *centre - capsule->m_centroidOffset;
    const float halfLength = capsule->m_length.x * 0.5f;
    uint16_t part = 2;
    if (relative.y - halfLength >= 0.0f) {
        part = 1;
        relative.y -= halfLength;
    } else if (-halfLength - relative.y >= 0.0f) {
        part = 0;
        relative.y += halfLength;
    } else {
        relative.y = 0.0f;
    }
    if (halfLength == 0.0f) {
        relative.y = 0.0f;  // the original loses the height for a capsule without length
    }

    const float distanceSq = phDot3(relative, relative);
    const float reach = capsule->m_radius.x + radius;
    if (distanceSq > reach * reach) {
        return 0;
    }
    if (hit != nullptr) {
        phVec4 normal = {1.0f, 0.0f, 0.0f, 0.0f};
        float distance = 0.0f;
        if (distanceSq > 1e-12f) {
            distance = sqrtf(distanceSq);
            normal = phScale3(relative, 1.0f / distance);
        }
        const float depth = reach - distance;
        phSegmentHit_SetCommon(hit, 0.0f, depth, part, capsule->m_materialId, depth < radius);
        hit->m_position = *centre - normal * (radius - depth);
        hit->m_normal = normal;
    }
    return 1;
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
    phBoundCapsuleLayout* capsule = phLayout<phBoundCapsuleLayout>(thisPtr);
    const phVec4 from = ToCapsuleFrame(capsule, *start);

    float t;
    float depth;
    uint16_t part;
    phVec4 normal = {0.0f, 0.0f, 0.0f, 0.0f};
    phVec4 position;
    if (!firstContact) {
        const float halfLength = capsule->m_length.x * 0.5f;
        float onAxis;
        phSegment_NearestToYAxis(&from, travel, -halfLength, halfLength, &t, &onAxis);
        t = phSelect(t, t, 0.0f);
        t = phSelect(t - 1.0f, 1.0f, t);
        const phVec4 nearest = *travel * t + from;
        const float reach = capsule->m_radius.x + radius;
        float distanceSq = nearest.x * nearest.x + nearest.z * nearest.z;
        if (distanceSq > reach * reach) {
            return 0;
        }

        phVec4 relative = nearest;
        const float along = nearest.y + halfLength;
        if (along >= capsule->m_length.x) {
            part = 1;
            relative.y = nearest.y - halfLength;
        } else if (along <= 0.0f) {
            part = 0;
            relative.y = along;
        } else {
            part = 2;
            relative.y = 0.0f;
        }
        distanceSq = relative.y * relative.y + distanceSq;
        if (distanceSq > reach * reach) {
            return 0;
        }
        if (hit == nullptr) {
            return 1;
        }
        if (distanceSq > 1e-12f) {
            const float distance = sqrtf(distanceSq);
            depth = reach - distance;
            normal = phScale3(relative, 1.0f / distance);
            position = nearest - normal * (radius - depth);
        } else {
            // The path crosses the axis: push sideways, at a right angle to it.
            normal = {1.0f, 0.0f, 0.0f, 0.0f};
            const float horizontalSq = travel->x * travel->x + travel->z * travel->z;
            if (horizontalSq > 1e-12f) {
                const float inverse = 1.0f / sqrtf(horizontalSq);
                normal = {travel->z * inverse, 0.0f, -travel->x * inverse, 0.0f};  // w is not set in the original
            }
            depth = reach;
            position = nearest - normal * capsule->m_radius.x;
        }
    } else {
        // The path of the centre against a capsule that is larger by `radius`.
        const float ownRadius = capsule->m_radius.x;
        capsule->m_radius.x = ownRadius + radius;
        if (IsInsideCapsule(capsule, from)) {
            capsule->m_radius.x = ownRadius;
            return 0;
        }
        const phVec4 to = from + *travel;
        float tFar, along, alongFar;
        int crossedPart, partFar;
        const int crossings = phBoundCapsule_ClipSegment(capsule, &from, &to, &t, &tFar, &along, &alongFar,
                                                         &crossedPart, &partFar);
        capsule->m_radius.x = ownRadius;
        if (crossings == 0) {
            return 0;
        }
        const phVec4 contact = *travel * t + from;
        phBoundCapsule_NormalAt(&normal, capsule, &contact, crossedPart);
        if (!(phDot3(normal, *travel) <= 0.0f)) {
            return 0;
        }
        if (hit == nullptr) {
            return 1;
        }
        part = along >= 1.0f ? 1 : along <= 0.0f ? 0 : 2;
        depth = (1.0f - t) * travelLength;
        position = contact - normal * radius;
    }

    if (capsule->m_hasCentroidOffset) {
        position = position + capsule->m_centroidOffset;
    }
    phSegmentHit_SetCommon(hit, t, depth, part, capsule->m_materialId, 1);
    hit->m_position = position;
    hit->m_normal = normal;
    return 1;
}

/**
 * Slot 28 @ 0x822A48D8 | size: 0x4EC
 *
 * Contact between this capsule (object A) and a sphere (object B). First looks
 * for the moment of contact during the step, then for an overlap at its end.
 */
bool phBoundCapsule_FindImpactsToSphere(void* thisPtr, phImpactListLayout* impacts) {
    const phMat44* matrixA = phGuestPtr<phMat44>(impacts->m_pMatrix[0]);
    const phMat44* matrixB = phGuestPtr<phMat44>(impacts->m_pMatrix[1]);
    const phBoundLayout* other = phGuestPtr<phBoundLayout>(impacts->m_pBound[1]);
    const float otherRadius = other->m_radiusAboutCentroid;

    const phVec4 separation = matrixB->row[3] - matrixA->row[3];
    phVec4 travel;
    phImpactList_RelativeTravel(matrixA, &impacts->m_lastMatrix[0], &impacts->m_lastMatrix[1].row[3], &separation,
                                &travel);
    const phVec4 localTravel = phUnrotate(*matrixA, travel);
    const phVec4 centre = other->m_hasCentroidOffset ? separation + other->m_centroidOffset : separation;
    const phVec4 localCentre = phUnrotate(*matrixA, centre);

    phSegmentHit hit;
    phSegmentHit_Reset(&hit);
    phVec4 positionB = {0.0f, 0.0f, 0.0f, 0.0f};
    bool found = false;
    const float travelSq = phDot3(localTravel, localTravel);
    if (travelSq > 1e-6f) {
        const phVec4 start = localCentre - localTravel;
        if (phGuestVCall<22, uint8_t>(thisPtr, static_cast<const phVec4*>(&start),
                                      static_cast<const phVec4*>(&localTravel), otherRadius, sqrtf(travelSq), &hit,
                                      static_cast<uint8_t>(1))) {
            positionB = phNormalize3(localTravel) * hit.m_depth + hit.m_position;
            found = true;
        }
    }
    if (!found && phGuestVCall<21, uint8_t>(thisPtr, static_cast<const phVec4*>(&localCentre), otherRadius, &hit)) {
        positionB = hit.m_position - hit.m_normal * hit.m_depth;
        found = true;
    }
    if (!found) {
        return false;
    }

    const int part = hit.m_normal.y > 1e-12f ? 1 : hit.m_normal.y < -1e-12f ? 0 : 2;
    const phVec4 position = phTransformPoint(*matrixA, hit.m_position);
    positionB = phTransformPoint(*matrixA, positionB);
    const phVec4 normal = phRotate(*matrixA, -hit.m_normal);
    phImpactList_Add(impacts, &position, &positionB, &normal, hit.m_depth, PH_IMPACT_GENERAL, part, 0, nullptr, 0);
    return true;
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
