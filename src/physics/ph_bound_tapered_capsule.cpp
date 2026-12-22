/**
 * ph_bound_tapered_capsule.cpp — rage::phBoundTaperedCapsule
 * [vtable @ 0x82064FBC]: two spheres of different radius on the local y axis,
 * end A at -y and end B at +y, joined by a cone.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * ContainsPoint (0x8233B020), TestSegment (0x8233B1F8), TestMovingSphere
 * (0x8233ADA8) and the other collision slots are not decompiled.
 */

#include "ph_bound_layout.hpp"
#include "ph_physics.hpp"

static float phLargerRadius(const phBoundTaperedCapsuleLayout* capsule) {
    const float a = capsule->m_radiusA.x;
    const float b = capsule->m_radiusB.x;
    return phSelect(a - b, a, b);
}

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
