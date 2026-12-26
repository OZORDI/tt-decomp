/**
 * ph_bound_geometry.cpp — rage::phBoundGeometry, the polygon mesh, and what it
 * has from rage::phBoundPolyhedron.
 *
 * The point, segment and sphere tests are in ph_bound_geometry_tests.cpp.
 * The contacts are in ph_bound_geometry_impacts.cpp, ph_bound_geometry_capsule.cpp
 * and ph_mesh_cuts.cpp, the loader in ph_bound_geometry_load.cpp.
 */

#include "ph_bound_geometry.hpp"
#include "ph_heap.hpp"
#include "rage/debug_log.h"
#include "rage/rage_allocator.h"
#include "physics/ph_bound.hpp"
#include "physics/ph_bound_tree.hpp"


void phCollisionPairArrayInit(void* polygon);     // @ 0x8221FD78, resets one phPolygonLayout
namespace rage { bool ph_WarnsAboutBounds(); }   // @ 0x8228C1C8

/** @ 0x82290F78 | size: 0x8C */
phBoundGeometry::phBoundGeometry()
    : m_pMaterials(0), m_currentMaterial(0), m_materialCount(0), m_reservedAfterMaterialCount() {
    m_type = PH_BOUND_GEOMETRY;
}

/** @ 0x822AFFD8 | size: 0xF8. The lists are not in the file. */
phBoundPolyhedron::phBoundPolyhedron(const rage::ResourceMap& map)
    : phBound(map), m_listedPolygonCount(kNoList), m_pListedPolygons(0), m_listedVertexCount(kNoList),
      m_pListedVertices(0) {
    rage::Relocate(m_pVertices, map);
    rage::Relocate(m_pWorldVertices, map);
    rage::Relocate(m_pPolygons, map);
    rage::Relocate(m_pWorldPolygons, map);
}

/** @ 0x820F95A8 | size: 0x8 */
uint32_t phBoundPolyhedron::GetVertexCount() const {
    return m_vertexCount;
}

/** @ 0x82291310 | size: 0x6C */
phBoundGeometry::phBoundGeometry(const rage::ResourceMap& map) : phBoundPolyhedron(map) {
    rage::Relocate(m_pMaterials, map);
}

/** @ 0x82291058 | size: 0x74. The deleting destructor is @ 0x82291008 | size: 0x50. */
phBoundGeometry::~phBoundGeometry() {
    rage_free(phGuestPtr<void>(m_pPolygons));
    rage_free(phGuestPtr<void>(m_pVertices));
    rage_free(phGuestPtr<void>(m_pMaterials));
    rage_free(phGuestPtr<void>(m_pWorldVertices));
    rage_free(phGuestPtr<void>(m_pWorldPolygons));
}

/** @ 0x822BB2D8 | size: 0x5C, the deleting destructor. The original has the destructor itself only in there. */
phBoundGeomCullable::~phBoundGeomCullable() {}

/** Size of an array; as large as possible if it does not fit in 32 bits. */
static uint32_t ArraySize(uint32_t count, uint32_t elementSize) {
    return count > 0xFFFFFFFFu / elementSize ? 0xFFFFFFFFu : count * elementSize;
}

/**
 * @ 0x822910D0 | size: 0x190
 *
 * Allocates the arrays, those for the world copies included. Room is made for
 * a multiple of four vertices.
 */
void phBoundGeometry::Allocate(uint32_t vertexCount, uint8_t materialCount, uint32_t polygonCount) {
    m_vertexCount = vertexCount;
    m_NumPolygons = polygonCount;
    m_materialCount = materialCount;
    const uint32_t polygons = phHeap_Allocate(ArraySize(polygonCount, sizeof(phPolygonLayout)));
    if (polygons != 0) {
        for (int i = 0; i < static_cast<int>(polygonCount); i++) {
            phCollisionPairArrayInit(phGuestPtr<phPolygonLayout>(polygons) + i);
        }
    }
    m_pPolygons = polygons;
    m_pWorldPolygons = phHeap_Allocate(ArraySize(m_NumPolygons, sizeof(phPolygonLayout)));
    m_pVertices = phHeap_Allocate(ArraySize((m_vertexCount + 3) & ~3u, sizeof(phVec4)));
    m_pWorldVertices = phHeap_Allocate(ArraySize((m_vertexCount + 3) & ~3u, sizeof(phVec4)));
    m_pMaterials = phHeap_Allocate(m_materialCount * sizeof(uint32_t));
}

/** @ 0x82294100 | size: 0xCC */
phBoundPolyhedron& phBoundPolyhedron::operator=(const phBoundPolyhedron& source) = default;

/** @ 0x82294070 | size: 0x8C */
phBoundGeometry& phBoundGeometry::operator=(const phBoundGeometry& source) = default;

/** Slot 34 @ 0x822B99F0 | size: 0xE8 */
void phBoundPolyhedron::Copy(const phBound* other) {
    const phBoundPolyhedron* source = static_cast<const phBoundPolyhedron*>(other);
    const uint32_t vertices = m_pVertices;
    const uint32_t polygons = m_pPolygons;
    *this = *source;
    if (g_phBoundRefCounting != 0) {
        m_refCount = 1;
    }
    m_pVertices = vertices;
    m_pPolygons = polygons;
    phBoundPolyhedron_CopyArrays(this, source);
}

/** Slot 34 @ 0x822941D0 | size: 0x15C. Makes this mesh a copy with arrays of its own. */
void phBoundGeometry::Copy(const phBound* other) {
    const phBoundGeometry* source = static_cast<const phBoundGeometry*>(other);
    Allocate(source->m_vertexCount, static_cast<uint8_t>(source->GetMaterialCount()), source->m_NumPolygons);

    // The world copies are lost here: the fields below point to those of `other`.
    const uint32_t vertices = m_pVertices;
    const uint32_t polygons = m_pPolygons;
    const uint32_t materials = m_pMaterials;
    *this = *source;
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
    for (int i = 0; i < static_cast<int>(m_NumPolygons); i++) {
        const phPolygonLayout& polygon = polygons[i];
        const phVec4& v = vertices[polygon.m_vertex[0]];
        const float height = polygon.m_normal[0] * v.x + polygon.m_normal[1] * v.y + polygon.m_normal[2] * v.z;
        sum += polygon.m_area * height;
    }
    return sum * (1.0f / 3.0f);  // @ 0x825C806C
}

/** Slot 11 @ 0x822912A8 | size: 0x58 */
const rage::phMaterial* phBoundGeometry::GetMaterial(int index) const {
    const uint32_t* materials = phGuestPtr<const uint32_t>(m_pMaterials);
    return phBound_GetMaterial(materials[index]);
}

/** Slot 14 @ 0x82293BE8 | size: 0x60. The material of one polygon. */
const rage::phMaterial* phBoundGeometry::GetMaterialFromPartIndex(int partIndex, int component) const {
    return phBoundGeometry::GetMaterial(GetMaterialIndexFromPartIndex(partIndex, component));
}

/**
 * Slot 16 @ 0x82293C48 | size: 0xB0
 *
 * Material index of a polygon. An index out of range gives the current
 * material; without one, 0 if there is a single material, else -1.
 */
int phBoundGeometry::GetMaterialIndexFromPartIndex(int partIndex, int /*component*/) const {
    const int polygonCount = static_cast<int>(m_NumPolygons);
    if (partIndex < polygonCount && partIndex >= 0) {
        return phPolygon_GetMaterialIndex(&phGuestPtr<const phPolygonLayout>(m_pPolygons)[partIndex]);
    }

    if (g_phCollisionFlags & 0x200) {
        rage_DebugLog("Bad part index in phBoundGeometry::GetMaterialIndexFromPartIndex().\n");
        rage_DebugLog("m_NumPolygons = %i \t partIndex = %i \n", polygonCount, partIndex);
    }
    if (m_currentMaterial != kNoMaterial) {
        return static_cast<int>(m_currentMaterial);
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
    phVec4 center = phSplat(0.0f);
    ComputeSphereAndBox(&center, &m_radiusAboutCentroid, &m_boxMin, &m_boxMax);
    m_centroidOffset = center;
    m_hasCentroidOffset = phAnyNonZero3(center);
    m_radiusAboutOrigin = m_radiusAboutCentroid + phLengthFromSquare(phDot3(center, center));
}

/** Slot 6 @ 0x82293D88 | size: 0x84 */
void phBoundGeometry::SetCentroidOffset(const phVec4* offset) {
    const phVec4 move = *offset - m_centroidOffset;
    if (phAnyNonZero3(move)) {
        AddCentroidOffset(&move);
    }
}

/** Slot 7 @ 0x82293E10 | size: 0x88 */
void phBoundGeometry::AddCentroidOffset(const phVec4* offset) {
    phVec4* vertices = phGuestPtr<phVec4>(m_pVertices);
    for (int i = 0; i < static_cast<int>(m_vertexCount); i++) {
        vertices[i] = vertices[i] + *offset;
    }
    m_centroidOffset = m_centroidOffset + *offset;
    m_hasCentroidOffset = phAnyNonZero3(m_centroidOffset);
    CalculateExtents();
}

/** Slot 10 @ 0x82290F60 | size: 0x8 */
int phBoundGeometry::GetMaterialCount() const {
    return m_materialCount;
}

/** Slot 12 @ 0x82290F68 | size: 0x10 */
uint32_t phBoundGeometry::GetMaterialId(int index) const {
    return phGuestPtr<const uint32_t>(m_pMaterials)[index];
}

/** Slot 13 @ 0x82293D50 | size: 0x38 */
void phBoundGeometry::SetMaterial(uint32_t materialId) {
    uint32_t* materials = phGuestPtr<uint32_t>(m_pMaterials);
    for (int i = 0; i < m_materialCount; i++) {
        materials[i] = materialId;
    }
    m_currentMaterial = materialId;
}

/** Slot 15 @ 0x82293CF8 | size: 0x54. The current material, the only one, or the default. */
const rage::phMaterial* phBoundGeometry::GetComponentMaterial(int /*component*/) const {
    if (m_currentMaterial != kNoMaterial) {
        return GetMaterial(static_cast<int>(m_currentMaterial));
    }
    if (m_materialCount == 1) {
        return GetMaterial(0);
    }
    return phBound_GetDefaultMaterial();
}

/** Slot 40 @ 0x82291260 | size: 0x44 */
bool phBoundGeometry::RecalculateExtents() {
    CalculateExtents();
    return true;
}

// ── Center ──────────────────────────────────────────────────────────────────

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
    return polygon.m_neighbor[0] == kNone || polygon.m_neighbor[1] == kNone || polygon.m_neighbor[2] == kNone ||
           (polygon.m_vertex[3] != 0 && polygon.m_neighbor[3] == kNone);
}

/**
 * Slot 38 @ 0x822B94D0 | size: 0x448
 *
 * The original looks for open edges at every second polygon only. A quad counts as a
 * pyramid over the mean of its corners.
 */
void phBoundPolyhedron::CalculateCenter(phVec4* outCenter) const {
    const phPolygonLayout* polygons = phGuestPtr<phPolygonLayout>(m_pPolygons);
    const phVec4* vertices = phGuestPtr<phVec4>(m_pVertices);
    const int count = static_cast<int>(m_NumPolygons);

    bool isOpen = false;
    for (int i = 0; i < count && !isOpen; i += 2) {
        isOpen = HasOpenEdge(polygons[i]);
    }

    *outCenter = {0.0f, 0.0f, 0.0f, 0.0f};
    float total = 0.0f;
    for (int i = 0; i < count; i++) {
        const phPolygonLayout& polygon = polygons[i];
        phVec4 middle = PolygonMiddle(polygon, vertices);
        float weight = polygon.m_area;
        if (!isOpen) {
            // Pyramid from the origin: its center is at 3/4 of the way, its volume a third of this weight.
            middle = middle * 0.75f;
            weight = phProduct(weight, phDot3(phPolygonLayout_Normal(polygon), vertices[polygon.m_vertex[0]]));
        }
        *outCenter = *outCenter + middle * weight;
        total += weight;
    }
    *outCenter = phDivide3(*outCenter, total);
}

// ── Neighbors ──────────────────────────────────────────────────────────────

/** Entry of the list of polygons that use a vertex. */
struct PolygonUse {
    uint32_t m_polygon;  // +0x00
    uint32_t m_pNext;    // +0x04  PolygonUse
};

/**
 * @ 0x822B02A0 | size: 0x3F0
 *
 * Fills in the polygon across each edge, 0xFFFF where there is none. An edge
 * with more than two polygons is reported with the name of the bound's file.
 */
void phBoundGeometry::FindNeighbors(const char* fileName) {
    if (m_NumPolygons == 0) {
        return;
    }
    phPolygonLayout* polygons = phGuestPtr<phPolygonLayout>(m_pPolygons);
    phBaseHeapScope baseHeap;
    uint32_t* usesOfVertex = static_cast<uint32_t*>(rage_Alloc(ArraySize(m_vertexCount, sizeof(uint32_t))));
    memset(usesOfVertex, 0, m_vertexCount * sizeof(uint32_t));

    for (int i = 0; i < static_cast<int>(m_NumPolygons); i++) {
        phPolygonLayout& polygon = polygons[i];
        polygon.m_neighbor[0] = 0xFFFF;
        polygon.m_neighbor[1] = 0xFFFF;
        polygon.m_neighbor[2] = 0xFFFF;
        if (polygon.m_vertex[3] != 0) {
            polygon.m_neighbor[3] = 0xFFFF;
        }
        for (int j = 0; j < (polygon.m_vertex[3] != 0 ? 4 : 3); j++) {
            const uint32_t block = phHeap_Allocate(sizeof(PolygonUse));
            PolygonUse* use = phGuestPtr<PolygonUse>(block);
            use->m_pNext = usesOfVertex[polygon.m_vertex[j]];
            usesOfVertex[polygon.m_vertex[j]] = block;
            use->m_polygon = static_cast<uint32_t>(i);
        }
    }

    for (uint32_t i = 0; i < m_NumPolygons - 1; i++) {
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
                if (polygon.m_neighbor[j] == 0xFFFF && other.m_neighbor[previous] == 0xFFFF) {
                    polygon.m_neighbor[j] = static_cast<uint16_t>(otherIndex);
                    other.m_neighbor[previous] = static_cast<uint16_t>(i);
                } else if (rage::ph_WarnsAboutBounds()) {
                    rage_DebugLog("More than two polygons are incident at the same edge in file '%s'.", fileName);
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
