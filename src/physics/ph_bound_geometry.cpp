/**
 * ph_bound_geometry.cpp — rage::phBoundGeometry, the polygon mesh bound.
 * Vtable 0x82058494. Fields are read through phBoundGeometry.
 *
 * The point, segment and sphere tests are in ph_bound_geometry_tests.cpp.
 * The contacts are in ph_bound_geometry_impacts.cpp, ph_bound_geometry_capsule.cpp
 * and ph_mesh_cuts.cpp, the loader in ph_bound_geometry_load.cpp.
 */

#include "ph_bound_geometry.hpp"
#include "ph_heap.hpp"
#include "ph_physics.hpp"

static const int32_t kNoCurrentMaterial = -1;

extern "C" uint32_t g_phCollisionFlags;  // @ 0x825C48E8, bit 0x200 enables the message in slot 16

extern "C" void nop_8240E6D0(const char* format, ...);
void phCollisionPairArrayInit(void* polygon);                             // @ 0x8221FD78, resets one phPolygonLayout
extern "C" void rage_free(void*);                                    // @ 0x820C00C0
extern void ph_AdvanceSegmentedPtr(void* param, void* dest);     // @ 0x820C3870
namespace rage { bool ph_TestCollisionBit9(); }                          // @ 0x8228C1C8
extern "C" void* rage_Alloc(uint32_t byteCount);                          // @ 0x820DEC88
void* ph_GetSimulationContext(void* thisPtr);                    // @ 0x820F95A8

/** @ 0x82290F78 | size: 0x8C */
void* phBoundGeometry_Constructor(phBoundGeometry* bound) {
    phBound_Constructor(bound);

    bound->m_pVtable = 0x82058494;
    bound->m_type = PH_BOUND_GEOMETRY;
    bound->m_pVertices = 0;
    bound->m_pWorldVertices = 0;
    bound->m_pPolygons = 0;
    bound->m_pWorldPolygons = 0;
    bound->m_isCulled = 0;
    bound->m_listedPolygonCount = 0xFFFFFFFF;
    bound->m_pListedPolygons = 0;
    bound->m_listedVertexCount = 0xFFFFFFFF;
    bound->m_pListedVertices = 0;
    bound->m_vertexCount = 0;
    bound->m_polygonCount = 0;
    bound->m_pMaterials = 0;
    bound->m_currentMaterial = 0;
    bound->m_materialCount = 0;
    for (uint8_t& unknown : bound->m_unkA9) {
        unknown = 0;
    }
    return bound;
}

/**
 * phBoundPolyhedron_ResourceConstructor @ 0x822AFFD8 (was ph_ctor_FFD8) | size: 0xF8
 * The part of the resource constructor below that belongs to the base class.
 */
void phBoundPolyhedron_ResourceConstructor(phBoundGeometry* bound, void* resource) {
    bound->m_pVtable = 0x82058DD4;
    bound->m_listedPolygonCount = 0xFFFFFFFF;
    bound->m_pListedPolygons = 0;
    bound->m_listedVertexCount = 0xFFFFFFFF;
    bound->m_pListedVertices = 0;
    for (uint32_t offset = 0x70; offset <= 0x7C; offset += 4) {
        ph_AdvanceSegmentedPtr(resource, static_cast<uint8_t*>(bound) + offset);
    }
}

/**
 * Resource constructor @ 0x82291310 | size: 0x6C
 * Used for an object already loaded in place; `resource` relocates its pointers.
 */
void* phBoundGeometryIntermediate_Constructor(phBoundGeometry* bound, void* resource) {
    phBoundPolyhedron_ResourceConstructor(bound, resource);
    bound->m_pVtable = 0x82058494;
    ph_GetSimulationContext(bound);
    ph_AdvanceSegmentedPtr(resource, &bound->m_pMaterials);
    return bound;
}

/** Size of an array; as large as possible if it does not fit in 32 bits. */
static uint32_t ArraySize(uint32_t count, uint32_t elementSize) {
    return count > 0xFFFFFFFFu / elementSize ? 0xFFFFFFFFu : count * elementSize;
}

/**
 * phBoundGeometry_Allocate @ 0x822910D0 | size: 0x190
 *
 * Allocates the arrays, those for the world copies included. Room is made for
 * a multiple of four vertices.
 */
void phBoundGeometry::Allocate(uint32_t vertexCount, uint8_t materialCount, uint32_t polygonCount) {
    m_vertexCount = vertexCount;
    m_polygonCount = polygonCount;
    m_materialCount = materialCount;
    const uint32_t polygons = phHeap_Allocate(ArraySize(polygonCount, sizeof(phPolygonLayout)));
    if (polygons != 0) {
        for (int i = 0; i < static_cast<int>(polygonCount); i++) {
            phCollisionPairArrayInit(phGuestPtr<phPolygonLayout>(polygons) + i);
        }
    }
    m_pPolygons = polygons;
    m_pWorldPolygons = phHeap_Allocate(ArraySize(m_polygonCount, sizeof(phPolygonLayout)));
    m_pVertices = phHeap_Allocate(ArraySize((m_vertexCount + 3) & ~3u, sizeof(phVec4)));
    m_pWorldVertices = phHeap_Allocate(ArraySize((m_vertexCount + 3) & ~3u, sizeof(phVec4)));
    m_pMaterials = phHeap_Allocate(m_materialCount * sizeof(uint32_t));
}

/** @ 0x82294100 | size: 0xCC. Copies the fields of a polyhedron; the arrays are shared afterwards. */
void phBoundPolyhedron_CopyFields(phBoundGeometry* bound, const void* source) {
    phBound_CopyBase(bound, source);
    const size_t offset = offsetof(phBoundGeometry, m_pVertices);
    memcpy(static_cast<uint8_t*>(bound) + offset, static_cast<const uint8_t*>(source) + offset,
           offsetof(phBoundGeometry, m_pMaterials) - offset);
}

/** @ 0x82294070 | size: 0x8C */
static void CopyFields(phBoundGeometry* bound, const void* source) {
    phBoundPolyhedron_CopyFields(bound, source);
    const size_t offset = offsetof(phBoundGeometry, m_pMaterials);
    memcpy(static_cast<uint8_t*>(bound) + offset, static_cast<const uint8_t*>(source) + offset,
           sizeof(phBoundGeometry) - offset);
}

/** Slot 34 @ 0x822941D0 | size: 0x15C. Makes this mesh a copy with arrays of its own. */
void phBoundGeometry::Copy(const void* other) {
    const phBoundGeometry* source = phLayout<phBoundGeometry>(other);
    const uint8_t materialCount = const_cast<void*>(other)->GetMaterialCount();
    Allocate(source->m_vertexCount, materialCount, source->m_polygonCount);

    // The world copies are lost here: the fields below point to those of `other`.
    const uint32_t vertices = m_pVertices;
    const uint32_t polygons = m_pPolygons;
    const uint32_t materials = m_pMaterials;
    CopyFields(this, other);
    if (g_phBoundRefCounting != 0) {
        m_refCount = 1;
    }
    m_pVertices = vertices;
    m_pPolygons = polygons;
    m_pMaterials = materials;
    phBoundPolyhedron_CopyArrays(this, source);
    for (int i = 0; i < m_materialCount; i++) {
        phGuestPtr<uint32_t>(m_pMaterials)[i] = phGuestPtr<const uint32_t>(source->m_pMaterials)[i];
    }
}

/** Slot 8 @ 0x822B9468 | size: 0x64. Divergence theorem: area * (normal . vertex) / 3. */
float phBoundPolyhedron::GetVolume() const {
    const phVec4* vertices = phGuestPtr<const phVec4>(m_pVertices);
    const phPolygonLayout* polygons = phGuestPtr<const phPolygonLayout>(m_pPolygons);
    float sum = 0.0f;
    for (int i = 0; i < static_cast<int>(m_polygonCount); i++) {
        const phPolygonLayout& polygon = polygons[i];
        const phVec4& v = vertices[polygon.m_vertex[0]];
        const float height = polygon.m_normal[0] * v.x + polygon.m_normal[1] * v.y + polygon.m_normal[2] * v.z;
        sum += polygon.m_area * height;
    }
    return sum * (1.0f / 3.0f);  // @ 0x825C806C
}

/** Slot 11 @ 0x822912A8 | size: 0x58. 0x82228C58 is the getter of the manager. The material at an entry of the material array. */
const rage::phMaterial* phBoundGeometry::GetMaterial(int index) const {
    const uint32_t* materials = phGuestPtr<const uint32_t>(m_pMaterials);
    return phBound_GetMaterial(materials[index]);
}

/** Slot 14 @ 0x82293BE8 | size: 0x60. The material of one polygon. */
const rage::phMaterial* phBoundGeometry::GetMaterialFromPartIndex(int partIndex) const {
    const int index = GetMaterialIndexFromPartIndex(partIndex);
    return phBoundGeometry::GetMaterial(index);
}

/**
 * Slot 16 @ 0x82293C48 | size: 0xB0
 *
 * Material index of a polygon. An index out of range gives the current
 * material; without one, 0 if there is a single material, else -1.
 */
int phBoundGeometry::GetMaterialIndexFromPartIndex(int partIndex) const {
    const int polygonCount = static_cast<int>(m_polygonCount);
    if (partIndex < polygonCount && partIndex >= 0) {
        return phPolygon_GetMaterialIndex(&phGuestPtr<const phPolygonLayout>(m_pPolygons)[partIndex]);
    }

    if (g_phCollisionFlags & 0x200) {
        nop_8240E6D0("Bad part index in phBoundGeometry::GetMaterialIndexFromPartIndex().\n");
        nop_8240E6D0("m_NumPolygons = %i \t partIndex = %i \n", polygonCount, partIndex);
    }
    const int current = static_cast<int>(m_currentMaterial);
    if (current != kNoCurrentMaterial) {
        return current;
    }
    return m_materialCount == 1 ? 0 : -1;
}

/**
 * Slot 33 @ 0x822B0818 | size: 0x8C
 * Farthest extent along `direction`, from the centroid if `fromCentroid` is set.
 */
float phBoundPolyhedron::GetReach(const phVec4* direction, bool fromCentroid) const {
    const phVec4* vertices = phGuestPtr<const phVec4>(m_pVertices);
    float reach = phDot3(*direction, vertices[0]);
    for (int i = 1; i < static_cast<int>(m_vertexCount); i++) {
        const float distance = phDot3(*direction, vertices[i]);
        if (distance > reach) {
            reach = distance;
        }
    }
    return fromCentroid ? reach - phDot3(m_centroidOffset, *direction) : reach;
}

/** Slot 37 @ 0x82293E98 | size: 0x1D8. Recomputes the box, the enclosing sphere and the radii. */
void phBoundGeometry::CalculateExtents() {
    if (m_vertexCount == 0) {
        m_boxMin = phSplat(0.0f);
        m_boxMax = phSplat(0.0f);
    }

    // The original fills the box in a loop of its own first; this call
    // computes the same box again.
    phVec4 centre = phSplat(0.0f);
    phBoundGeometry_ComputeSphereAndBox(this, &centre, &m_radiusAboutCentroid, &m_boxMin,
                                        &m_boxMax);
    m_centroidOffset = centre;
    m_hasCentroidOffset = phAnyNonZero3(centre);
    m_radiusAboutOrigin = m_radiusAboutCentroid + sqrtf(phDot3(centre, centre));
}

namespace rage {

/** Destructor body @ 0x82291058 | size: 0x74 */
void phBoundGeometry_Destruct(phBoundGeometry* bound) {
    auto* const bound = static_cast<phBoundGeometry*>(bound);
    const uint32_t vertices = bound->m_pVertices;
    bound->m_pVtable = 0x82058494;
    rage_free(phGuestPtr<void>(bound->m_pPolygons));
    rage_free(phGuestPtr<void>(vertices));
    rage_free(phGuestPtr<void>(bound->m_pMaterials));
    rage_free(phGuestPtr<void>(bound->m_pWorldVertices));
    rage_free(phGuestPtr<void>(bound->m_pWorldPolygons));
    bound->m_pVtable = 0x820276C4;  // datBase
}

/** Slot 0 @ 0x82291008 | size: 0x50 */
void phBoundGeometry::Destructor(int shouldFree) {
    phBoundGeometry_Destruct(this);
    if (shouldFree & 1) {
        rage_free(this);
    }
}

/** Slot 0 of rage::phBoundGeomCullable @ 0x822BB2D8 | size: 0x5C. Bit 0 of `flags` frees the memory. */
void* phBoundGeomCullable_Delete(phBoundGeometry* bound, uint32_t flags) {
    bound->m_pVtable = 0x82058E7C;
    phBoundGeometry_Destruct(bound);
    if ((flags & 1) != 0) {
        rage_free(bound);
    }
    return bound;
}

/** Slot 6 @ 0x82293D88 | size: 0x84. Moves the mesh so that its centroid is at `point`. */
void phBoundGeometry::CheckBoundsAndUpdate(const float* point) {
    const phVec4 offset =
        *reinterpret_cast<const phVec4*>(point) - this->m_centroidOffset;
    if (phAnyNonZero3(offset)) {
        this->AddCentroidOffset(&offset);
    }
}

/** Slot 7 @ 0x82293E10 | size: 0x88. Moves every vertex and the centroid, then recomputes the extents. */
void phBoundGeometry::UpdateBounds(const float* offsetPtr) {
    phBoundGeometry* bound = phLayout<phBoundGeometry>(this);
    const phVec4& offset = *reinterpret_cast<const phVec4*>(offsetPtr);
    phVec4* vertices = phGuestPtr<phVec4>(bound->m_pVertices);
    for (int i = 0; i < static_cast<int>(bound->m_vertexCount); i++) {
        vertices[i] = vertices[i] + offset;
    }
    bound->m_centroidOffset = bound->m_centroidOffset + offset;
    bound->m_hasCentroidOffset = phAnyNonZero3(bound->m_centroidOffset);
    this->CalculateExtents();
}

/** Slot 10 @ 0x82290F60 | size: 0x8 */
uint8_t phBoundGeometry::GetMaterialCount() const {
    return this->m_materialCount;
}

/** Slot 12 @ 0x82290F68 | size: 0x10 */
uint32_t phBoundGeometry::GetMaterialId(int index) const {
    return phGuestPtr<const uint32_t>(this->m_pMaterials)[index];
}

/** Slot 13 @ 0x82293D50 | size: 0x38. Uses one material for the whole mesh. */
void phBoundGeometry::SetAllMaterials(uint32_t materialId) {
    phBoundGeometry* bound = phLayout<phBoundGeometry>(this);
    uint32_t* materials = phGuestPtr<uint32_t>(bound->m_pMaterials);
    for (int i = 0; i < bound->m_materialCount; i++) {
        materials[i] = materialId;
    }
    bound->m_currentMaterial = materialId;
}

/** Slot 15 @ 0x82293CF8 | size: 0x54. The current material, the only one, or the default. */
const rage::phMaterial* phBoundGeometry::GetCurrentMaterial() {
    const phBoundGeometry* bound = phLayout<phBoundGeometry>(this);
    const int current = static_cast<int>(bound->m_currentMaterial);
    if (current != kNoCurrentMaterial) {
        return this->GetMaterial(current);
    }
    if (bound->m_materialCount == 1) {
        return this->GetMaterial(0);
    }
    return phBound_GetDefaultMaterial();
}

/** Slot 40 @ 0x82291260 | size: 0x44 */
bool phBoundGeometry::CallVTableSlot37() {
    this->CalculateExtents();
    return true;
}

} // namespace rage

// ── Centre ──────────────────────────────────────────────────────────────────

/** Mean of the corners of a polygon. */
static phVec4 PolygonMiddle(const phPolygonLayout& polygon, const phVec4* vertices) {
    phVec4 sum = vertices[polygon.m_vertex[0]] + vertices[polygon.m_vertex[1]] + vertices[polygon.m_vertex[2]];
    if (phPolygonLayout_VertexCount(polygon) == 3) {
        return sum * 0.33333334f;
    }
    return (sum + vertices[polygon.m_vertex[3]]) * 0.25f;
}

static bool HasOpenEdge(const phPolygonLayout& polygon) {
    const uint16_t kNone = 0xFFFF;
    return polygon.m_neighbour[0] == kNone || polygon.m_neighbour[1] == kNone || polygon.m_neighbour[2] == kNone ||
           (polygon.m_vertex[3] != 0 && polygon.m_neighbour[3] == kNone);
}

/**
 * Slot 38 @ 0x822B94D0 | size: 0x448
 *
 * Centre of the volume of a closed mesh, or of the surface of an open one. The
 * original looks for open edges at every second polygon only. A quad counts as a
 * pyramid over the mean of its corners.
 */
void phBoundPolyhedron::CalculateCentre(phVec4* outCentre) const {
    const phPolygonLayout* polygons = phGuestPtr<phPolygonLayout>(m_pPolygons);
    const phVec4* vertices = phGuestPtr<phVec4>(m_pVertices);
    const int count = static_cast<int>(m_polygonCount);

    bool isOpen = false;
    for (int i = 0; i < count && !isOpen; i += 2) {
        isOpen = HasOpenEdge(polygons[i]);
    }

    *outCentre = {0.0f, 0.0f, 0.0f, 0.0f};
    float total = 0.0f;
    for (int i = 0; i < count; i++) {
        const phPolygonLayout& polygon = polygons[i];
        phVec4 middle = PolygonMiddle(polygon, vertices);
        float weight = polygon.m_area;
        if (!isOpen) {
            // Pyramid from the origin: its centre is at 3/4 of the way, its volume a third of this weight.
            middle = middle * 0.75f;
            weight *= phDot3(phPolygonLayout_Normal(polygon), vertices[polygon.m_vertex[0]]);
        }
        *outCentre = *outCentre + middle * weight;
        total += weight;
    }
    *outCentre = *outCentre * (1.0f / total);
    outCentre->w = 0.0f;
}

// ── Neighbours ──────────────────────────────────────────────────────────────

/** Entry of the list of polygons that use a vertex. */
struct PolygonUse {
    uint32_t m_polygon;  // +0x00
    uint32_t m_pNext;    // +0x04  PolygonUse
};

/**
 * phBoundGeometry_FindNeighbours @ 0x822B02A0 | size: 0x3F0
 *
 * Fills in the polygon across each edge, 0xFFFF where there is none. An edge
 * with more than two polygons is reported with the name of the bound's file.
 */
void phBoundGeometry::FindNeighbours(const char* fileName) {
    if (m_polygonCount == 0) {
        return;
    }
    phPolygonLayout* polygons = phGuestPtr<phPolygonLayout>(m_pPolygons);
    phBaseHeapScope baseHeap;
    uint32_t* usesOfVertex = static_cast<uint32_t*>(rage_Alloc(ArraySize(m_vertexCount, sizeof(uint32_t))));
    memset(usesOfVertex, 0, m_vertexCount * sizeof(uint32_t));

    for (int i = 0; i < static_cast<int>(m_polygonCount); i++) {
        phPolygonLayout& polygon = polygons[i];
        polygon.m_neighbour[0] = 0xFFFF;
        polygon.m_neighbour[1] = 0xFFFF;
        polygon.m_neighbour[2] = 0xFFFF;
        if (polygon.m_vertex[3] != 0) {
            polygon.m_neighbour[3] = 0xFFFF;
        }
        for (int j = 0; j < (polygon.m_vertex[3] != 0 ? 4 : 3); j++) {
            const uint32_t block = phHeap_Allocate(sizeof(PolygonUse));
            PolygonUse* use = phGuestPtr<PolygonUse>(block);
            use->m_pNext = usesOfVertex[polygon.m_vertex[j]];
            usesOfVertex[polygon.m_vertex[j]] = block;
            use->m_polygon = static_cast<uint32_t>(i);
        }
    }

    for (uint32_t i = 0; i < m_polygonCount - 1; i++) {
        phPolygonLayout& polygon = polygons[i];
        const int count = polygon.m_vertex[3] != 0 ? 4 : 3;
        for (int j = 0; j < count; j++) {
            const uint16_t vertex = polygon.m_vertex[j];
            const uint16_t nextVertex = polygon.m_vertex[j == count - 1 ? 0 : j + 1];
            for (uint32_t address = usesOfVertex[vertex]; address != 0;
                 address = phGuestPtr<PolygonUse>(address)->m_pNext) {
                const uint32_t otherIndex = phGuestPtr<PolygonUse>(address)->m_polygon;
                if (otherIndex <= i) {
                    continue;
                }
                // The other polygon runs along the edge in the opposite direction.
                phPolygonLayout& other = polygons[otherIndex];
                const int otherCount = other.m_vertex[3] != 0 ? 4 : 3;
                int k = 0;
                while (k < otherCount && other.m_vertex[k] != vertex) {
                    k++;
                }
                if (k >= otherCount) {
                    continue;
                }
                const int previous = k == 0 ? otherCount - 1 : k - 1;
                if (nextVertex != other.m_vertex[previous]) {
                    continue;
                }
                if (polygon.m_neighbour[j] == 0xFFFF && other.m_neighbour[previous] == 0xFFFF) {
                    polygon.m_neighbour[j] = static_cast<uint16_t>(otherIndex);
                    other.m_neighbour[previous] = static_cast<uint16_t>(i);
                } else if (rage::ph_TestCollisionBit9()) {
                    nop_8240E6D0("More than two polygons are incident at the same edge in file '%s'.", fileName);
                }
            }
        }
    }

    for (int i = 0; i < static_cast<int>(m_vertexCount); i++) {
        for (uint32_t address = usesOfVertex[i]; address != 0;) {
            const uint32_t next = phGuestPtr<PolygonUse>(address)->m_pNext;
            phHeap_Free(address);
            address = next;
        }
    }
    if (usesOfVertex != nullptr) {
        phHeap_Free(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(usesOfVertex)));
    }
}
