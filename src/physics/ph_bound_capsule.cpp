/**
 * ph_bound_capsule.cpp — rage::phBoundCapsule [vtable @ 0x82058AAC]: a capsule
 * on the local y axis.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * m_length is the distance between the cap centres, so the capsule is
 * m_length + 2 * m_radius tall. The segment, sphere and pair tests (slots 19
 * to 24, 28 and 29) are not decompiled. Functions that carried the
 * phBoundCapsule name but are not about bounds are in ph_bound_misnamed.cpp.
 */

#include "ph_bound_layout.hpp"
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
