/**
 * ph_bound_geometry.cpp — rage::phBoundGeometry, the polygon mesh bound.
 * Vtable 0x82058494. Fields are read through phBoundGeometryLayout.
 *
 * Slots 3, 9, 18..22, 28..31, 36, 38 and 39 are not decompiled.
 */

#include "ph_bound_layout.hpp"
#include "ph_physics.hpp"

static const int32_t kNoCurrentMaterial = -1;

extern uint32_t g_phDebugFlags;  // @ 0x825C48E8, bit 0x200 enables the message in slot 16

extern "C" void nop_8240E6D0(const char* format, ...);
namespace rage { void rage_1058(void*); }                                  // @ 0x82291058, frees the mesh arrays
extern "C" void rage_free(void*);                                    // @ 0x820C00C0
extern void ph_AdvanceSegmentedPtr(void* param, void* dest);     // @ 0x820C3870
void* ph_GetSimulationContext(void* thisPtr);                    // @ 0x820F95A8

/** @ 0x82290F78 | size: 0x8C */
void phBoundGeometry_Constructor(void* self) {
    phBound_Constructor(self);

    phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    bound->m_pVtable = 0x82058494;
    bound->m_type = PH_BOUND_GEOMETRY;
    bound->m_pVertices = 0;
    bound->m_unk74 = 0;
    bound->m_pPolygons = 0;
    bound->m_unk7C = 0;
    bound->m_unk80 = 0;
    bound->m_unk84[0] = 0xFFFFFFFF;
    bound->m_unk84[1] = 0;
    bound->m_unk84[2] = 0xFFFFFFFF;
    bound->m_unk84[3] = 0;
    bound->m_vertexCount = 0;
    bound->m_polygonCount = 0;
    bound->m_pMaterials = 0;
    bound->m_pCurrentMaterial = 0;
    bound->m_materialCount = 0;
    for (uint8_t& unknown : bound->m_unkA9) {
        unknown = 0;
    }
}

/**
 * ph_ctor_FFD8 @ 0x822AFFD8 | size: 0xF8
 * The part of the resource constructor below that belongs to the base class.
 */
void ph_ctor_FFD8(void* self, void* resource) {
    phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    bound->m_pVtable = 0x82058DD4;
    bound->m_unk84[0] = 0xFFFFFFFF;
    bound->m_unk84[1] = 0;
    bound->m_unk84[2] = 0xFFFFFFFF;
    bound->m_unk84[3] = 0;
    for (uint32_t offset = 0x70; offset <= 0x7C; offset += 4) {
        ph_AdvanceSegmentedPtr(resource, static_cast<uint8_t*>(self) + offset);
    }
}

/**
 * Resource constructor @ 0x82291310 | size: 0x6C
 * Used for an object already loaded in place; `resource` relocates its pointers.
 */
void* phBoundGeometryIntermediate_Constructor(void* self, void* resource) {
    ph_ctor_FFD8(self, resource);
    phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    bound->m_pVtable = 0x82058494;
    ph_GetSimulationContext(self);
    ph_AdvanceSegmentedPtr(resource, &bound->m_pMaterials);
    return self;
}

/** Slot 8 @ 0x822B9468 | size: 0x64. Divergence theorem: area * (normal . vertex) / 3. */
float phBoundGeometry_GetVolume(const void* self) {
    const phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    const phVec4* vertices = phGuestPtr<const phVec4>(bound->m_pVertices);
    const phPolygonLayout* polygons = phGuestPtr<const phPolygonLayout>(bound->m_pPolygons);
    float sum = 0.0f;
    for (int i = 0; i < static_cast<int>(bound->m_polygonCount); i++) {
        const phPolygonLayout& polygon = polygons[i];
        const phVec4& v = vertices[polygon.m_vertex[0]];
        const float height = polygon.m_normal[0] * v.x + polygon.m_normal[1] * v.y + polygon.m_normal[2] * v.z;
        sum += polygon.m_area * height;
    }
    return sum * (1.0f / 3.0f);  // @ 0x825C806C
}

/** Slot 11 @ 0x822912A8 | size: 0x58. Selects entry `index` of the material array. */
void phBoundGeometry_SelectMaterial(const void* self, int index) {
    const uint32_t* materials = phGuestPtr<const uint32_t>(phLayout<phBoundGeometryLayout>(self)->m_pMaterials);
    phGuestVCall<5>(g_display_obj_ptr, materials[index]);
}

/** Slot 14 @ 0x82293BE8 | size: 0x60. Selects the material of one polygon. */
void phBoundGeometry_SelectPartMaterial(void* self, int partIndex) {
    const int index = phGuestVCall<16, int>(self, partIndex);
    phBoundGeometry_SelectMaterial(self, index);
}

/**
 * Slot 16 @ 0x82293C48 | size: 0xB0
 *
 * Material index of a polygon. An index out of range gives the current
 * material; without one, 0 if there is a single material, else -1.
 */
int phBoundGeometry_GetMaterialIndexFromPartIndex(const void* self, int partIndex) {
    const phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    const int polygonCount = static_cast<int>(bound->m_polygonCount);
    if (partIndex < polygonCount && partIndex >= 0) {
        return phPolygon_GetMaterialIndex(&phGuestPtr<const phPolygonLayout>(bound->m_pPolygons)[partIndex]);
    }

    if (g_phDebugFlags & 0x200) {
        nop_8240E6D0("Bad part index in phBoundGeometry::GetMaterialIndexFromPartIndex().\n");
        nop_8240E6D0("m_NumPolygons = %i \t partIndex = %i \n", polygonCount, partIndex);
    }
    const int current = static_cast<int>(bound->m_pCurrentMaterial);
    if (current != kNoCurrentMaterial) {
        return current;
    }
    return bound->m_materialCount == 1 ? 0 : -1;
}

/**
 * Slot 33 @ 0x822B0818 | size: 0x8C
 * Farthest extent along `direction`, from the centroid if `fromCentroid` is set.
 */
float phBoundGeometry_GetReach(const void* self, const phVec4* direction, uint8_t fromCentroid) {
    const phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    const phVec4* vertices = phGuestPtr<const phVec4>(bound->m_pVertices);
    float reach = phDot3(*direction, vertices[0]);
    for (int i = 1; i < static_cast<int>(bound->m_vertexCount); i++) {
        const float distance = phDot3(*direction, vertices[i]);
        if (distance > reach) {
            reach = distance;
        }
    }
    return fromCentroid ? reach - phDot3(bound->m_centroidOffset, *direction) : reach;
}

/** Slot 37 @ 0x82293E98 | size: 0x1D8. Recomputes the box, the enclosing sphere and the radii. */
void phBoundGeometry_CalculateExtents(void* self) {
    phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    if (bound->m_vertexCount == 0) {
        bound->m_boxMin = phSplat(0.0f);
        bound->m_boxMax = phSplat(0.0f);
    }

    // The original fills the box in a loop of its own first; this call
    // computes the same box again.
    phVec4 centre = phSplat(0.0f);
    phBoundGeometry_ComputeSphereAndBox(self, &centre, &bound->m_radiusAboutCentroid, &bound->m_boxMin,
                                        &bound->m_boxMax);
    bound->m_centroidOffset = centre;
    bound->m_hasCentroidOffset = phAnyNonZero3(centre);
    bound->m_radiusAboutOrigin = bound->m_radiusAboutCentroid + sqrtf(phDot3(centre, centre));
}

namespace rage {

/** Slot 0 @ 0x82291008 | size: 0x50 */
void phBoundGeometry::Destructor(int shouldFree) {
    rage::rage_1058(this);
    if (shouldFree & 1) {
        rage_free(this);
    }
}

/** @ 0x82228C58 | size: 0xC. Does not read `this`; returns the object the material selectors call. */
void* phBoundGeometry::GetDisplayObject() {
    return g_display_obj_ptr;
}

/** Slot 6 @ 0x82293D88 | size: 0x84. Moves the mesh so that its centroid is at `point`. */
void phBoundGeometry::CheckBoundsAndUpdate(const float* point) {
    const phVec4 offset =
        *reinterpret_cast<const phVec4*>(point) - phLayout<phBoundGeometryLayout>(this)->m_centroidOffset;
    if (phAnyNonZero3(offset)) {
        phGuestVCall<7>(this, &offset);
    }
}

/** Slot 7 @ 0x82293E10 | size: 0x88. Moves every vertex and the centroid, then recomputes the extents. */
void phBoundGeometry::UpdateBounds(const float* offsetPtr) {
    phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(this);
    const phVec4& offset = *reinterpret_cast<const phVec4*>(offsetPtr);
    phVec4* vertices = phGuestPtr<phVec4>(bound->m_pVertices);
    for (int i = 0; i < static_cast<int>(bound->m_vertexCount); i++) {
        vertices[i] = vertices[i] + offset;
    }
    bound->m_centroidOffset = bound->m_centroidOffset + offset;
    bound->m_hasCentroidOffset = phAnyNonZero3(bound->m_centroidOffset);
    phGuestVCall<37>(this);
}

/** Slot 10 @ 0x82290F60 | size: 0x8 */
uint8_t phBoundGeometry::GetMaterialCount() const {
    return phLayout<phBoundGeometryLayout>(this)->m_materialCount;
}

/** Slot 12 @ 0x82290F68 | size: 0x10 */
void* phBoundGeometry::GetMaterialAtIndex(int index) const {
    return phGuestPtr(phGuestPtr<const uint32_t>(phLayout<phBoundGeometryLayout>(this)->m_pMaterials)[index]);
}

/** Slot 13 @ 0x82293D50 | size: 0x38. Uses one material for the whole mesh. */
void phBoundGeometry::SetAllMaterials(void* material) {
    phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(this);
    const uint32_t value = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(material));
    uint32_t* materials = phGuestPtr<uint32_t>(bound->m_pMaterials);
    for (int i = 0; i < bound->m_materialCount; i++) {
        materials[i] = value;
    }
    bound->m_pCurrentMaterial = value;
}

/** Slot 15 @ 0x82293CF8 | size: 0x54. Selects the current material, the only one, or the default. */
void phBoundGeometry::SelectMaterialForRendering() {
    const phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(this);
    const int current = static_cast<int>(bound->m_pCurrentMaterial);
    if (current != kNoCurrentMaterial) {
        phGuestVCall<11>(this, current);
    } else if (bound->m_materialCount == 1) {
        phGuestVCall<11>(this, 0);
    } else {
        phBound_SelectDefaultMaterial();
    }
}

/** Slot 40 @ 0x82291260 | size: 0x44 */
bool phBoundGeometry::CallVTableSlot37() {
    phGuestVCall<37>(this);
    return true;
}

} // namespace rage
