/**
 * ph_bound_sphere.cpp — rage::phBoundSphere [vtable @ 0x82058584].
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_bound_layout.hpp"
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
    hit->m_unk40 = 0;
    hit->m_unk42 = 2;
    hit->m_unk44 = 0;
    hit->m_unk46 = 0;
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
        hit->m_unk40 = 0;
        hit->m_unk42 = 2;
        hit->m_unk44 = 1;
        hit->m_unk46 = 0;
        hit->m_materialId = sphere->m_materialId;
        hit->m_unk3C = -1;
        hit->m_position = segment->start + travelled;
        hit->m_normal = phNormalize3(start + travelled);
        const float behind = -phDot3(segment->end - hit->m_position, hit->m_normal);
        hit->m_depth = phSelect(behind, behind, 0.0f);
    }
    return 1;
}

namespace rage {

/** Slot 11 @ 0x82295478 | size: 0x20 */
void phBoundSphere::DispatchMaterialAlloc() {
    phBound_SelectMaterial(phLayout<phBoundSphereLayout>(this)->m_materialId);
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

/**
 * Slot 9 @ 0x82295678 | size: 0x30
 *
 * Solid sphere, 2/5 m r^2 in every lane. The original returns the vector by
 * value: r3 is `outTensor` and r4 the sphere (`source`). `density` is the mass.
 */
void phBoundSphere::ComputeInertiaTensor(float* outTensor, const void* source, float density) {
    const float radius = phLayout<phBoundSphereLayout>(source)->m_radiusAboutCentroid;
    *reinterpret_cast<phVec4*>(outTensor) = phSplat(radius * radius * density * 0.4f);  // @ 0x825C9A40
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
