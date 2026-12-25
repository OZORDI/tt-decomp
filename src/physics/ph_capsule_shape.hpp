/**
 * ph_capsule_shape.hpp — tests of a capsule on the local y axis.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The original has these functions twice, for rage::phBoundCapsule and
 * rage::phBoundTaperedCapsule. The code is the same: the tapered capsule uses
 * the radius of end A for the whole shape, although end B can have another one.
 * phCapsuleTraits holds what differs.
 */

#pragma once

#include "ph_bound_layout.hpp"
#include "ph_impact_list.hpp"
#include "ph_segment_tests.hpp"

/**
 * To specialise for each class:
 *   Radius(capsule)       the radius, as a reference
 *   HitMaterial(capsule)  the material id to put in a hit
 *   kMeasuresTravelOfA    how slot 29 gets the motion of A: from the matrices, or
 *                         by turning the motion of B around
 */
template <class Capsule>
struct phCapsuleTraits;

/** The point in the capsule's own frame, where it is centered at the origin. */
template <class Capsule>
inline phVec4 ToCapsuleFrame(const Capsule* capsule, const phVec4& point) {
    return capsule->m_hasCentroidOffset ? point - capsule->m_centroidOffset : point;
}

/**
 * Unit normal at a point on the surface of the given part. On the side the original does not set the fourth lane: it
 * is `sideW`, what the caller had in the place of the result, scaled with the others.
 */
template <class Capsule>
inline phVec4 phCapsule_NormalAt(const Capsule* capsule, const phVec4* local, int part, float sideW = 0.0f) {
    phVec4 away = *local;
    if (part == 2) {
        away.y = 0.0f;
        away.w = sideW;
    } else if (part == 1) {
        away.y -= capsule->m_length.x * 0.5f;
    } else {
        away.y += capsule->m_length.x * 0.5f;
    }
    return phNormalize3(away);
}

inline bool IsInRange01(float t) {
    return t >= 0.0f && t <= 1.0f;
}

/** Where `y` lies between the cap centers, from 0 at -y to 1 at +y. Not limited. */
template <class Capsule>
inline float AlongAxis(const Capsule* capsule, float y, float halfLength) {
    return capsule->m_length.x > 1e-6f ? (y + halfLength) / capsule->m_length.x : 0.5f;
}

template <typename T>
inline void Swap(T* a, T* b) {
    const T old = *a;
    *a = *b;
    *b = old;
}

/** Replaces the crossings with the infinite cylinder that lie beyond one end by those with the cap there. */
template <class Capsule>
inline void ClipToCap(const Capsule* capsule, const phVec4* start, const phVec4& delta, float lengthSq,
                      float capCenterY, int part, bool replaceNear, bool replaceFar, float* outNear, float* outFar,
                      int* outPartNear, int* outPartFar) {
    if (!replaceNear && !replaceFar) {
        return;
    }
    const phVec4 offset = {start->x, start->y - capCenterY, start->z, 0.0f};
    const float along = phDot3(offset, delta);
    const float radius = phCapsuleTraits<Capsule>::Radius(capsule);
    const float outsideSq = -fmaf(radius, radius, -phDot3(offset, offset));
    const float discriminant = fmaf(along, along, -(outsideSq * lengthSq));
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
 * Crossings of a segment with the surface, in the capsule's own frame. Returns
 * how many of them lie on the segment; a single one is always stored as the
 * near one. For each it gives the parameter, the place along the axis (0 at the
 * -y cap center, 1 at the +y one; taken from the infinite cylinder) and the part.
 */
template <class Capsule>
inline int phCapsule_ClipSegment(const Capsule* capsule, const phVec4* start, const phVec4* end,
                                 float* outNear, float* outFar, float* outAlongNear, float* outAlongFar,
                                 int* outPartNear, int* outPartFar) {
    const phVec4 delta = *end - *start;
    *outNear = -1.0f;
    *outFar = -1.0f;
    *outPartNear = -1;
    *outPartFar = -1;

    const float horizontalSq = fmaf(delta.x, delta.x, delta.z * delta.z);
    const float radius = phCapsuleTraits<Capsule>::Radius(capsule);
    const float startSq = fmaf(start->z, start->z, start->x * start->x);
    const float halfLength = capsule->m_length.x * 0.5f;
    float nearY;
    float farY;
    if (horizontalSq > 1e-6f) {
        const float radiusSq = phProduct(radius, radius);
        const float cross = fmaf(start->z, delta.x, -(start->x * delta.z));
        if (cross * cross > radiusSq * horizontalSq) {
            return 0;
        }
        const float along = fmaf(start->z, delta.z, start->x * delta.x);
        const float discriminant = fmaf(along, along, -((startSq - radiusSq) * horizontalSq));
        const float root = discriminant > 0.0f ? sqrtf(discriminant) : 0.0f;
        const float inverse = 1.0f / horizontalSq;
        *outFar = (root - along) * inverse;
        *outNear = (-along - root) * inverse;
        nearY = fmaf(*outNear, delta.y, start->y);
        farY = fmaf(*outFar, delta.y, start->y);
        if (nearY >= -halfLength && nearY <= halfLength) {
            *outPartNear = 2;
        }
        if (farY >= -halfLength && farY <= halfLength) {
            *outPartFar = 2;
        }
        if (*outPartNear != 2 || *outPartFar != 2) {
            const float lengthSq = fmaf(delta.y, delta.y, horizontalSq);
            ClipToCap(capsule, start, delta, lengthSq, -halfLength, 0, nearY < -halfLength, farY < -halfLength,
                      outNear, outFar, outPartNear, outPartFar);
            ClipToCap(capsule, start, delta, lengthSq, halfLength, 1, nearY > halfLength, farY > halfLength, outNear,
                      outFar, outPartNear, outPartFar);
        }
    } else {
        // Along the axis, through both caps.
        const float heightSq = fmaf(radius, radius, -startSq);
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

/** Slot 18. Tests a local-space point; `hit` gets how to push it out. */
template <class Capsule>
inline bool phCapsule_ContainsPoint(Capsule* capsule, const phVec4* point, phSegmentHit* hit) {
    phVec4 local = *point;
    if (capsule->m_hasCentroidOffset) {
        local = local - capsule->m_centroidOffset;
    }
    if (!capsule->ContainsPointInFrame(&local)) {
        return false;
    }
    if (hit == nullptr) {
        return true;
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
    float depth = phCapsuleTraits<Capsule>::Radius(capsule);
    const float distanceSq = phDot3(outward, outward);
    if (distanceSq > 1e-12f) {  // @ 0x82079C58
        const float distance = sqrtf(distanceSq);
        normal = outward * (1.0f / distance);
        normal.w = 0.0f;
        depth = phCapsuleTraits<Capsule>::Radius(capsule) - distance;
    }

    hit->m_position = phAddScaled(*point, normal, depth);
    hit->m_normal = normal;
    hit->m_t = 0.0f;
    hit->m_depth = depth;
    hit->m_materialId = phCapsuleTraits<Capsule>::HitMaterial(capsule);
    hit->m_reservedAfterMaterial = -1;
    hit->m_part = part;
    hit->m_feature = 2;
    hit->m_startsOutside = 0;
    hit->m_compositePart = 0;
    return true;
}

/** Slot 21. Tests a sphere given in local space. */
template <class Capsule>
inline bool phCapsule_TestSphere(const Capsule* capsule, const phVec4* center, float radius, phSegmentHit* hit) {
    // From the nearest point of the axis to the sphere. m_centroidOffset is zero if it is not used.
    phVec4 relative = *center - capsule->m_centroidOffset;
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

    const float distanceSq =
        fmaf(relative.y, relative.y, fmaf(relative.x, relative.x, relative.z * relative.z));
    const float reach = phCapsuleTraits<Capsule>::Radius(capsule) + radius;
    if (distanceSq > reach * reach) {
        return false;
    }
    if (hit != nullptr) {
        phVec4 normal = {1.0f, 0.0f, 0.0f, 0.0f};
        float distance = 0.0f;
        if (distanceSq > 1e-12f) {
            distance = sqrtf(distanceSq);
            normal = phDivide3(relative, distance);
        }
        const float depth = reach - distance;
        phSegmentHit_SetCommon(hit, 0.0f, depth, part, phCapsuleTraits<Capsule>::HitMaterial(capsule), depth < radius);
        hit->m_position = phSubtractScaled(*center, normal, radius - depth);
        hit->m_normal = normal;
    }
    return true;
}

/** Slot 22. Tests a moving sphere. */
template <class Capsule>
inline bool phCapsule_TestMovingSphere(Capsule* capsule, const phVec4* start, const phVec4* travel, float radius,
                                       float travelLength, phSegmentHit* hit, bool firstContact) {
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
        const phVec4 nearest = phAddScaled(from, *travel, t);
        const float reach = phCapsuleTraits<Capsule>::Radius(capsule) + radius;
        float distanceSq = fmaf(nearest.x, nearest.x, nearest.z * nearest.z);
        if (distanceSq > reach * reach) {
            return false;
        }

        phVec4 relative = nearest;
        const float along = nearest.y + halfLength;
        if (along >= capsule->m_length.x) {
            part = 1;
            relative.y = nearest.y - halfLength;
            distanceSq = fmaf(relative.y, relative.y, distanceSq);
        } else if (along <= 0.0f) {
            part = 0;
            relative.y = along;
            distanceSq = fmaf(relative.y, relative.y, distanceSq);
        } else {
            part = 2;
            relative.y = nearest.y - (along - halfLength);  // zero but for rounding
        }
        if (distanceSq > reach * reach) {
            return false;
        }
        if (hit == nullptr) {
            return true;
        }
        if (distanceSq > 1e-12f) {
            const float distance = sqrtf(distanceSq);
            depth = reach - distance;
            normal = phDivide3(relative, distance);
            position = phSubtractScaled(nearest, normal, radius - depth);
        } else {
            // The path crosses the axis: push sideways, at a right angle to it.
            normal = {1.0f, 0.0f, 0.0f, 0.0f};
            const float horizontalSq = fmaf(travel->x, travel->x, travel->z * travel->z);
            if (horizontalSq > 1e-12f) {
                const float inverse = 1.0f / sqrtf(horizontalSq);
                normal = {travel->z * inverse, 0.0f, -travel->x * inverse, 0.0f};  // w is not set in the original
            }
            depth = reach;
            position = phSubtractScaled(nearest, normal, phCapsuleTraits<Capsule>::Radius(capsule));
        }
    } else {
        // The path of the center against a capsule that is larger by `radius`.
        const float ownRadius = phCapsuleTraits<Capsule>::Radius(capsule);
        phCapsuleTraits<Capsule>::Radius(capsule) = ownRadius + radius;
        if (capsule->ContainsPointInFrame(&from)) {
            phCapsuleTraits<Capsule>::Radius(capsule) = ownRadius;
            return false;
        }
        const phVec4 to = from + *travel;
        float tFar, along, alongFar;
        int crossedPart, partFar;
        const int crossings =
            capsule->ClipSegment(&from, &to, &t, &tFar, &along, &alongFar, &crossedPart, &partFar);
        phCapsuleTraits<Capsule>::Radius(capsule) = ownRadius;
        if (crossings == 0) {
            return false;
        }
        const phVec4 contact = phAddScaled(from, *travel, t);
        normal = phCapsule_NormalAt(capsule, &contact, crossedPart, to.w);
        if (!(phDot3(normal, *travel) <= 0.0f)) {
            return false;
        }
        if (hit == nullptr) {
            return true;
        }
        part = along >= 1.0f ? 1 : along <= 0.0f ? 0 : 2;
        depth = (1.0f - t) * travelLength;
        position = phSubtractScaled(contact, normal, radius);
    }

    if (capsule->m_hasCentroidOffset) {
        position = position + capsule->m_centroidOffset;
    }
    phSegmentHit_SetCommon(hit, t, depth, part, phCapsuleTraits<Capsule>::HitMaterial(capsule), 1);
    hit->m_position = position;
    hit->m_normal = normal;
    return true;
}
