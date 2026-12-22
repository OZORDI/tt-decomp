/**
 * ph_bound_primitives.cpp — rage::phBound, the base class of every collision
 * bound: construction, reference counting, centroid handling, the segment
 * query entry point and the per-type factory.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The shapes live in ph_bound_sphere, _capsule, _tapered_capsule, _box,
 * _geometry, _octree, _composite and _surface.cpp.
 */

#include "ph_bound_layout.hpp"
#include "ph_physics.hpp"
#include <string.h>

extern "C" void nop_8240E6D0(const char* format, ...);  // @ 0x8240E6D0, empty in the retail build

extern uint8_t g_phBoundRefCounting;  // @ 0x826064E1, bounds are only released when this is set

namespace rage {
extern "C" void* rage_Alloc(uint32_t size);  // @ 0x820DEC88 (was xe_EC88), allocator
}

/** phBound constructor @ 0x8228CE50 | size: 0x90 */
void phBound_Constructor(void* thisPtr) {
    phBoundLayout* bound = phLayout<phBoundLayout>(thisPtr);
    const phVec4 zero = {0.0f, 0.0f, 0.0f, 0.0f};  // copied from 0x82606740

    bound->m_pVtable = 0x82057EF4;
    bound->m_type = PH_BOUND_UNSET;
    bound->m_radiusAboutCentroid = 0.0f;
    bound->m_radiusAboutOrigin = 0.0f;
    bound->m_hasCentroidOffset = 0;
    bound->m_hasCGOffset = 0;
    bound->m_unk07 = 0;
    bound->m_boxMax = zero;
    bound->m_boxMin = zero;
    bound->m_centroidOffset = zero;
    bound->m_cgOffset = zero;
    bound->m_refCount = 1;
    for (uint16_t& value : bound->m_unk62) {
        value = 0;
    }
    // m_worldCentroid (+0x40) is left untouched.
}

/**
 * phBound_Release @ 0x8228CEE0 | size: 0x94
 *
 * Drops one reference. The last one calls the deleting destructor (slot 0)
 * when `destroyAtZero` is set. Returns the references left, or 1 when
 * reference counting is switched off.
 */
int phBound_Release(void* thisPtr, int destroyAtZero) {
    if (g_phBoundRefCounting == 0) {
        return 1;
    }
    phBoundLayout* bound = phLayout<phBoundLayout>(thisPtr);
    if (--bound->m_refCount != 0) {
        return bound->m_refCount;
    }
    if ((destroyAtZero & 0xFF) != 0) {
        phGuestVCall<0>(thisPtr, 1);
    }
    return 0;
}

/**
 * phBound_CentreOnBox @ 0x8228CF78 | size: 0x170
 *
 * Puts the centroid at the middle of the local box and rebuilds both radii:
 * the half diagonal, and the distance from the origin to the farthest corner.
 */
void phBound_CentreOnBox(void* thisPtr) {
    phBoundLayout* bound = phLayout<phBoundLayout>(thisPtr);
    const phVec4 boxMax = bound->m_boxMax;
    const phVec4 boxMin = bound->m_boxMin;

    // The original scales by {0.5, 0.5, 0.5, 0} (0x825CB7D0).
    phVec4 centre = (boxMax + boxMin) * 0.5f;
    centre.w = 0.0f;
    bound->m_centroidOffset = centre;
    bound->m_hasCentroidOffset = phAnyNonZero3(centre);

    const phVec4 halfDiagonal = centre - boxMax;
    bound->m_radiusAboutCentroid = sqrtf(phDot3(halfDiagonal, halfDiagonal));

    const phVec4 farCorner = {
        phSelect(fabsf(boxMax.x) - fabsf(boxMin.x), fabsf(boxMax.x), fabsf(boxMin.x)),
        phSelect(fabsf(boxMax.y) - fabsf(boxMin.y), fabsf(boxMax.y), fabsf(boxMin.y)),
        phSelect(fabsf(boxMax.z) - fabsf(boxMin.z), fabsf(boxMax.z), fabsf(boxMin.z)),
        0.0f,
    };
    bound->m_radiusAboutOrigin = sqrtf(phDot3(farCorner, farCorner));
}

/** phBound slot 3 @ 0x8228D0E8 | size: 0x90. Updates the world-space centroid. */
void phBound_CalcAABB(void* thisPtr, const phMat44* matrix) {
    phBoundLayout* bound = phLayout<phBoundLayout>(thisPtr);
    if (bound->m_unk07 != 0) {
        bound->m_worldCentroid = phTransformPoint(*matrix, bound->m_centroidOffset);
    }
}

/** phBound_SetCGOffset @ 0x8228D1B8 | size: 0x18 */
void phBound_SetCGOffset(void* thisPtr, const phVec4* offset) {
    phBoundLayout* bound = phLayout<phBoundLayout>(thisPtr);
    bound->m_hasCGOffset = 1;
    bound->m_cgOffset = *offset;
}

/**
 * phBound_GetWorldCentroid @ 0x8228D1D0 | size: 0x80
 *
 * Transforms the bound's own centroid offset by `matrix`.
 */
void phBound_GetWorldCentroid(const void* thisPtr, const phMat44* matrix, phVec4* outCentroid) {
    *outCentroid = phTransformPoint(*matrix, phLayout<phBoundLayout>(thisPtr)->m_centroidOffset);
}

/**
 * phBound_GetWorldCG @ 0x8228D250 | size: 0x98
 *
 * World-space centre of gravity: the matrix position unless a CG offset is set.
 */
void phBound_GetWorldCG(const void* thisPtr, const phMat44* matrix, phVec4* outCG) {
    const phBoundLayout* bound = phLayout<phBoundLayout>(thisPtr);
    *outCG = bound->m_hasCGOffset ? phTransformPoint(*matrix, bound->m_cgOffset) : matrix->row[3];
}

/**
 * phBound_SegmentHitsSphere @ 0x8228D6B0 | size: 0xD4
 *
 * True if any point of `segment` lies within `radius` of `centre`. The
 * comparisons are written so that NaN gives false, as in the original.
 */
uint8_t phBound_SegmentHitsSphere(const phVec4* centre, float radius, const phSegment* segment) {
    const phVec4 toStart = segment->start - *centre;
    const phVec4 delta = segment->end - segment->start;
    const float along = phDot3(toStart, delta);

    if (along >= 0.0f) {  // the segment leads away from the centre
        return phDot3(toStart, toStart) <= radius * radius;
    }
    const float lengthSq = phDot3(delta, delta);
    if (-along >= lengthSq) {  // the closest point is the end
        const phVec4 toEnd = segment->end - *centre;
        return phDot3(toEnd, toEnd) <= radius * radius;
    }
    return phDot3(toStart, toStart) * lengthSq - along * along <= lengthSq * radius * radius;
}

/** Batch of segments tested against one bound (virtual slot 25). */
struct phBoundSegmentQuery {
    int32_t  m_segmentCount;   // +0x00
    uint32_t m_pSegments;      // +0x04  phSegment* []
    uint8_t  m_unk08[8];       // +0x08
    phVec4   m_boundCentre;    // +0x10  world space
    uint8_t  m_unk20[0x54];    // +0x20
    uint32_t m_pMatrix;        // +0x74  bound to world
    uint32_t m_pHits;          // +0x78  phSegmentHit* [], may be null, as may each entry
    int32_t  m_hitCount;       // +0x7C
    uint32_t m_pHitIndices;    // +0x80  uint16_t[], segment index of each hit
};
PH_CHECK_OFFSET(phBoundSegmentQuery, m_boundCentre, 0x10);
PH_CHECK_OFFSET(phBoundSegmentQuery, m_pMatrix, 0x74);

/** World to local through an orthonormal matrix. */
static phVec4 phUntransformPoint(const phMat44& m, const phVec4& point) {
    const phVec4 v = point - m.row[3];
    // The original leaves a copy of y in the w lane.
    return {phDot3(m.row[0], v), phDot3(m.row[1], v), phDot3(m.row[2], v), phDot3(m.row[1], v)};
}

/**
 * phBound slot 25 @ 0x8228D450 | size: 0x25C
 *
 * Tests each segment that touches the bounding sphere with slot 19. A caller's
 * hit record limits the search to its current m_t and is overwritten, in the
 * bound's local space, by a closer hit. Returns true if anything was hit.
 */
uint8_t phBound_TestSegments(void* thisPtr, phBoundSegmentQuery* query) {
    phSegmentHit hit;
    memset(&hit, 0, sizeof hit);
    hit.m_unk3C = -1;
    hit.m_unk40 = 0xFFFF;

    query->m_hitCount = 0;
    for (int32_t i = 0; i < query->m_segmentCount; i++) {
        const phSegment* segment = phGuestPtr<phSegment>(phGuestPtr<uint32_t>(query->m_pSegments)[i]);
        if (!phBound_SegmentHitsSphere(&query->m_boundCentre,
                                       phLayout<phBoundLayout>(thisPtr)->m_radiusAboutCentroid, segment)) {
            continue;
        }
        const phMat44* matrix = phGuestPtr<phMat44>(query->m_pMatrix);
        const phSegment local = {phUntransformPoint(*matrix, segment->start),
                                 phUntransformPoint(*matrix, segment->end)};

        const uint32_t record = query->m_pHits != 0 ? phGuestPtr<uint32_t>(query->m_pHits)[i] : 0;
        phSegmentHit* callerHit = record != 0 ? phGuestPtr<phSegmentHit>(record) : nullptr;
        const float maxT = callerHit != nullptr ? callerHit->m_t : 2.0f;

        if (phGuestVCall<19, uint8_t>(thisPtr, &local, callerHit != nullptr ? &hit : nullptr, maxT) == 0) {
            continue;
        }
        phGuestPtr<uint16_t>(query->m_pHitIndices)[query->m_hitCount++] = static_cast<uint16_t>(i);
        if (callerHit != nullptr) {
            callerHit->m_position = hit.m_position;
            callerHit->m_normal = hit.m_normal;
            callerHit->m_t = hit.m_t;
            callerHit->m_depth = hit.m_depth;
            callerHit->m_materialId = hit.m_materialId;
            callerHit->m_unk3C = hit.m_unk3C;
            callerHit->m_unk40 = hit.m_unk40;
            callerHit->m_unk42 = hit.m_unk42;
            callerHit->m_unk44 = hit.m_unk44;
            callerHit->m_unk46 = hit.m_unk46;
        }
    }
    return query->m_hitCount > 0;
}

/** phBound_CopyBase @ 0x8228DA50 | size: 0xB0. Copies +0x04..+0x6F, not the vtable. */
void phBound_CopyBase(void* thisPtr, const void* source) {
    memcpy(static_cast<uint8_t*>(thisPtr) + 4, static_cast<const uint8_t*>(source) + 4, sizeof(phBoundLayout) - 4);
}

/** Tail of slot 11 for the shapes that hold one material id. */
void phBound_SelectMaterial(uint32_t materialId) {
    phGuestVCall<5>(g_display_obj_ptr, materialId);
}

/** Slot 7 of several shapes @ 0x8233AB50 | size: 0x48. Moves the centroid through slot 6. */
void phBound_AddCentroidOffset(void* thisPtr, const phVec4* offset) {
    const phVec4 moved = phLayout<phBoundLayout>(thisPtr)->m_centroidOffset + *offset;
    phGuestVCall<6>(thisPtr, &moved);
}

/** Slot 6 of several shapes @ 0x8233AB08 | size: 0x48. Sets the centroid and calls slot 37. */
void phBound_SetCentroidOffsetAndRecalc(void* thisPtr, const phVec4* offset) {
    phBoundLayout* bound = phLayout<phBoundLayout>(thisPtr);
    bound->m_centroidOffset = *offset;
    bound->m_hasCentroidOffset = phAnyNonZero3(bound->m_centroidOffset);
    phGuestVCall<37>(thisPtr);
}

/** Slots 14 and 15 of several shapes @ 0x8233A8F8 | size: 0x14. Slot 11 with index 0. */
void phBound_DrawFirstMaterial(void* thisPtr) {
    phGuestVCall<11>(thisPtr, 0);
}

/**
 * phBound_CapsuleInertia @ 0x82411B78 | size: 0x9C
 *
 * Principal inertia of a solid capsule along y. `length` is the distance
 * between the cap centres.
 */
void phBound_CapsuleInertia(float mass, float radius, float length, float* outInertia) {
    const float radiusSq = radius * radius;
    const float lengthSq = length * length;
    const float inverse = 1.0f / (radius * 1.3333334f + length);

    const float along = (radius * 1.0666667f + length) * radiusSq * inverse * mass;
    outInertia[1] = along * 0.5f;

    float across = radiusSq * radius * 1.6f + lengthSq * radius;
    across += lengthSq * length * 0.25f;
    across += radiusSq * length * 2.25f;
    outInertia[0] = across * inverse * mass * (1.0f / 3.0f);
    outInertia[2] = outInertia[0];
}

// ── Resource fix-up ───────────────────────────────────────────────────────

/** Resource header used to turn file-relative pointers into addresses. */
struct phResourceFixup {
    uint32_t m_unk00;           // +0x00
    uint32_t m_fileBase;        // +0x04
    uint32_t m_chunkOffset[17]; // +0x08  added to a pointer that falls in that chunk
    uint32_t m_chunkSize;       // +0x4C
};
PH_CHECK_OFFSET(phResourceFixup, m_chunkSize, 0x4C);

static void phFixupPointer(uint32_t& pointer, const phResourceFixup* fixup) {
    if (pointer != 0) {
        pointer += fixup->m_chunkOffset[(pointer - fixup->m_fileBase) / fixup->m_chunkSize];
    }
}

/**
 * phCollider resource constructor @ 0x822CD1B0 | size: 0x78
 *
 * Not a bound: 0x82059C3C is the phCollider vtable. Relocates the pointers at
 * +0x10 and +0x60 after the resource has been loaded.
 */
void phBound_RelocatePointers(void* collider, void* relocDesc) {
    uint32_t* words = static_cast<uint32_t*>(collider);
    const phResourceFixup* fixup = static_cast<const phResourceFixup*>(relocDesc);
    words[0] = 0x82059C3C;
    phFixupPointer(words[0x10 / 4], fixup);
    phFixupPointer(words[0x60 / 4], fixup);
}

/**
 * phBound_ComputeClampedExtent @ 0x82123E78 | size: 0x9C
 *
 * Mass of a part from the volume of its bound (+0x100) at a density of 300.
 * A negative volume is reported and its magnitude used. The first argument of
 * the original (r3) is not read.
 */
float phBound_ComputeClampedExtent(void* part) {
    const uint32_t bound = static_cast<const uint32_t*>(part)[0x100 / 4];
    float volume = 0.0f;
    if (bound != 0) {
        volume = phGuestVCall<8, float>(phGuestPtr(bound));
        if (volume < 0.0f) {
            nop_8240E6D0("Bound part has volume %f!", static_cast<double>(volume));
            volume = fabsf(volume);
        }
    }
    const float mass = volume * 300.0f;  // @ 0x8202D114
    return phSelect(-mass, 0.0f, mass);
}

namespace rage {

/** Slot 1 @ 0x8228CE18. Writes +0x07; the bound type itself is at +0x04. */
void phBound::SetType(uint8_t type) {
    phLayout<phBoundLayout>(this)->m_unk07 = type;
}

/** Slot 2 @ 0x8228CE20. Reads +0x07. */
uint8_t phBound::GetType() {
    return phLayout<phBoundLayout>(this)->m_unk07;
}

/** Slot 6 @ 0x8228D178 | size: 0x3C */
void phBound::SetCentroidOffset(const float* centroid) {
    phBoundLayout* bound = phLayout<phBoundLayout>(this);
    bound->m_centroidOffset = *reinterpret_cast<const phVec4*>(centroid);
    bound->m_hasCentroidOffset = phAnyNonZero3(bound->m_centroidOffset);
}

/**
 * Slot 9 @ 0x8228CE38 | size: 0x18
 *
 * Placeholder inertia for a bound that does not compute one. In the original
 * the result is returned by value: r3 is `outInertiaXYZ`, r4 the bound and f1
 * the mass. Neither of the last two is read here.
 */
void phBound::GetInertia(float* outInertiaXYZ) {
    outInertiaXYZ[0] = 1.0f;
    outInertiaXYZ[1] = 1.0f;
    outInertiaXYZ[2] = 1.0f;
}

/** Slots 14 and 15 @ 0x8228D2F0 | size: 0x18. Selects the default material. */
void phBound::DebugDraw() {
    phGuestVCall<9>(g_display_obj_ptr);
}

/** Slot 25 @ 0x8228D450. Takes one argument, a phBoundSegmentQuery; the second is not read. */
int phBound::CastRay(const void* query, void* /*unused*/) {
    return phBound_TestSegments(this, static_cast<phBoundSegmentQuery*>(const_cast<void*>(query)));
}

/**
 * Slot 27 @ 0x8228D978 | size: 0x80
 *
 * Picks the pair test for the other bound: slot 28 for a sphere, 29 capsule,
 * 30 box, 31 geometry. The other bound is at +0x42A4 of the argument.
 */
int phBound::CollideDispatch(void* other) {
    const phBoundLayout* otherBound = phGuestPtr<phBoundLayout>(static_cast<const uint32_t*>(other)[0x42A4 / 4]);
    switch (otherBound->m_type) {
        case PH_BOUND_SPHERE:   return phGuestVCall<28, int>(this, other);
        case PH_BOUND_CAPSULE:  return phGuestVCall<29, int>(this, other);
        case PH_BOUND_BOX:      return phGuestVCall<30, int>(this, other);
        case PH_BOUND_GEOMETRY: return phGuestVCall<31, int>(this, other);
        default:                return 0;
    }
}

/**
 * Slot 33 @ 0x8228D9F8 | size: 0x1C
 *
 * Farthest reach of the bound in a direction. The base class ignores the
 * direction and returns a radius: about the centroid if `useOuter`, else about
 * the local origin.
 */
float phBound::GetMargin(void* /*direction*/, bool useOuter) {
    const phBoundLayout* bound = phLayout<phBoundLayout>(this);
    return useOuter ? bound->m_radiusAboutCentroid : bound->m_radiusAboutOrigin;
}

/** Slot 34 @ 0x8228DA18 | size: 0x34. The copy starts with one reference. */
void phBound::CopyFrom(const phBound* src) {
    phBound_CopyBase(this, src);
    phLayout<phBoundLayout>(this)->m_refCount = 1;
}

/** Slot 35 @ 0x8228DB08 | size: 0x54. A failed allocation is not checked. */
phBound* phBound::Clone() {
    phBound* copy = AllocateByType(phLayout<phBoundLayout>(this)->m_type);
    phGuestVCall<34>(copy, static_cast<const phBound*>(this));
    return copy;
}

/**
 * Slot 37 @ 0x8228D438 | size: 0x18
 *
 * Every shape overrides this to rebuild its box and radii; the base version
 * only reports the type. The declared name is wrong: Load_v110 is slot 36.
 */
void phBound::LoadFromStream() {
    nop_8240E6D0("phBound:CalculateExtents - not defined for this bound type, %d",
                 static_cast<unsigned>(phLayout<phBoundLayout>(this)->m_type));
}

/** Allocates and constructs a bound of the given type @ 0x8228C1F0 | size: 0x1CC */
phBound* phBound::AllocateByType(uint8_t boundType) {
    static const phVec4 kUnitSize = {1.0f, 1.0f, 1.0f, 0.0f};  // w is not set in the original

    uint32_t size;
    switch (boundType) {
        case PH_BOUND_SPHERE:    size = sizeof(phBoundSphereLayout); break;
        case PH_BOUND_CAPSULE:   size = sizeof(phBoundCapsuleLayout); break;
        case PH_BOUND_BOX:       size = sizeof(phBoundBoxLayout); break;
        case PH_BOUND_GEOMETRY:  size = sizeof(phBoundGeometryLayout); break;
        case PH_BOUND_OCTREE:    size = 0xC0; break;
        case PH_BOUND_QUADTREE:  size = 0xC0; break;
        case PH_BOUND_OTGRID:    size = 0xA0; break;
        case PH_BOUND_RIBBON:    size = sizeof(phBoundRibbonLayout); break;
        case PH_BOUND_COMPOSITE: size = sizeof(phBoundCompositeLayout); break;
        default:                 return nullptr;
    }
    void* bound = rage_Alloc(size);
    if (bound == nullptr) {
        return nullptr;
    }
    switch (boundType) {
        case PH_BOUND_SPHERE:    phBoundSphere_Constructor(bound); break;
        case PH_BOUND_CAPSULE:   phBoundCapsule_Constructor(bound); break;
        case PH_BOUND_BOX:       phBoundBox_Constructor(bound, &kUnitSize.x); break;
        case PH_BOUND_GEOMETRY:  phBoundGeometry_Constructor(bound); break;
        case PH_BOUND_OCTREE:    phBoundOctree_Constructor(bound); break;
        case PH_BOUND_QUADTREE:  phBoundQuadtree_Constructor(bound); break;
        case PH_BOUND_OTGRID:    phBoundOTGrid_Constructor(bound); break;
        case PH_BOUND_RIBBON:    phBoundRibbon_Constructor(bound); break;
        case PH_BOUND_COMPOSITE: phBoundComposite_Constructor(bound); break;
    }
    return static_cast<phBound*>(bound);
}

} // namespace rage
