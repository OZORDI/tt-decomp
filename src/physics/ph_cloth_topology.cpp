/**
 * ph_cloth_topology.cpp — builds a verlet cloth from the polygons of a mesh:
 * its edges, which vertices are fixed, and the order in which edges are solved.
 */

#include "ph_cloth_topology.hpp"
#include "ph_inst.hpp"
#include "ph_field_access.hpp"
#include "ph_heap.hpp"
#include "ph_resource.hpp"
#include "rage/rage_allocator.h"

#include <float.h>
#include <string.h>

extern "C" void* rage_Alloc(uint32_t size);  // @ 0x820DEC88
void phVec4Array_Allocate(uint32_t* array, int count);  // @ 0x822A2C08
struct vec3;
int  Segment_ClosestToOrigin(const vec3* start, const vec3* path, vec3* outPoint);  // @ 0x8223C3B8
void Matrix_PreMultiply(float* matrix, const float* transform);  // @ 0x820DECD8
void phVec4Array_Resize(void* array, int count);  // @ 0x82247C20

namespace rage {

namespace {

constexpr float kFillLengthSq = 1.0e8f;  // rest length of the edges that only fill up a group

template <class T> inline T* Elements(const phClothArray& array) {
    return phGuestPtr<T>(array.m_pElements);
}

/** `index` if it is a polygon of the mesh, else kNoClothIndex. */
inline int CheckedPolygon(int index, int polygonCount) {
    for (int i = 0; i < polygonCount; i++) {
        if (index == i) {
            return index;
        }
    }
    return kNoClothIndex;
}

/** An edge between two polygons belongs to the one with the lower number. */
inline bool OwnsEdge(int polygon, int neighbor) {
    return neighbor > polygon || neighbor == kNoClothIndex;
}

inline void SwapIndex(int32_t* index, int a, int b) {
    if (*index == a) {
        *index = b;
    } else if (*index == b) {
        *index = a;
    }
}

template <class T> inline void Swap(T* elements, int a, int b) {
    const T first = elements[a];
    elements[a] = elements[b];
    elements[b] = first;
}

/** The height of a point over a polygon, given from one of its corners. */
inline float HeightOver(const phPolygonLayout& polygon, const phVec4& offset) {
    const phVec4 normal = {polygon.m_normal[0], polygon.m_normal[1], polygon.m_normal[2], 0.0f};
    return phDot3(offset, normal);
}

inline float Larger(float a, float b) {
    return a > b ? a : b;
}

inline uint32_t ArraySize(int count, uint32_t elementSize) {
    const uint32_t elements = static_cast<uint32_t>(count);
    return elements > 0xFFFFFFFFu / elementSize ? 0xFFFFFFFFu : elements * elementSize;
}

/** Allocates an empty array, then sets the count. */
inline void SetCount(phClothArray* array, int count, uint32_t elementSize) {
    if (array->m_capacity == 0) {
        array->m_capacity = static_cast<uint16_t>(count);
        array->m_pElements = count != 0 ? phGuestAddress(rage_Alloc(ArraySize(count, elementSize))) : 0;
    }
    array->m_count = static_cast<uint16_t>(count);
}

/** Relocates an array of arrays. The original calls the function at 0x82156DD8. */
inline void PlaceArrays(phClothArray* arrays, const grcResourceMap* map) {
    phResource_Fixup(&arrays->m_pElements, map);
    for (int i = 0; i < arrays->m_count; i++) {
        phResource_Fixup(&Elements<phClothArray>(*arrays)[i].m_pElements, map);
    }
}

inline void SetFillEdge(phVerletEdge* edge, int vertexA, int vertexB) {
    edge->m_vertex[0] = static_cast<uint16_t>(vertexA);
    edge->m_vertex[1] = static_cast<uint16_t>(vertexB);
    edge->m_compressWeight = 0.0f;
    edge->m_restLengthSq = kFillLengthSq;
    edge->m_share = 0.0f;
}

/** The vertex of a triangle that is not on the edge, or kNoClothIndex. */
inline int ThirdVertex(const phClothMesh* mesh, int triangle, int edge, const phClothTopology* topology) {
    const int32_t* corners = &Elements<int32_t>(topology->m_triangleVertices)[triangle * 3];
    const int32_t* ends = &Elements<int32_t>(mesh->m_edges)[edge * 2];
    for (int i = 0; i < 3; i++) {
        if (corners[i] != ends[0] && corners[i] != ends[1]) {
            return corners[i];
        }
    }
    return kNoClothIndex;
}

inline bool IsFixed(const phVerletCloth* cloth, int vertex) {
    return vertex < cloth->m_firstFree;
}

inline bool IsNoEdge(const phVerletEdge& edge) {
    return edge.m_vertex[0] == kNoClothIndex && edge.m_vertex[1] == kNoClothIndex;
}

} // namespace

// =============================================================================
// Arrays
// =============================================================================

/** atArray<uint16_t>::SetCount @ 0x820FFF00 | size: 0x78 */
static void phUInt16Array_SetCount(phClothArray* array, int count) {
    SetCount(array, count, sizeof(uint16_t));
}

/** atArray<int32_t>::SetCount @ 0x8240A250 | size: 0x78 */
static void phInt32Array_SetCount(phClothArray* array, int count) {
    SetCount(array, count, sizeof(int32_t));
}

/** xe_A660 @ 0x8233A660 | size: 0x78 */
void phIntPairArray_SetCount(phClothArray* array, int count) {
    SetCount(array, count, 2 * sizeof(int32_t));
}

/** xe_EC88 @ 0x8233EC88 | size: 0x88 */
void phIntTripleArray_SetCount(phClothArray* array, int count) {
    SetCount(array, count, 3 * sizeof(int32_t));
}

// =============================================================================
// Mesh
// =============================================================================

/**
 * xe_1F48 @ 0x82341F48 | size: 0x114
 *
 * Adds an element of 16 bytes and returns its address. A full array gets room for 16 more, whatever `growBy` is.
 */
uint32_t phVec4Array_Append(phClothArray* array, int /*growBy*/) {
    constexpr uint32_t kElementSize = 16;
    if (array->m_count == array->m_capacity) {
        array->m_capacity = static_cast<uint16_t>(array->m_capacity + 16);
        const uint32_t elements = phGuestAddress(rage_Alloc(ArraySize(array->m_capacity, kElementSize)));
        for (int i = 0; i < array->m_count; i++) {
            Elements<phVec4>({elements, 0, 0})[i] = Elements<phVec4>(*array)[i];
        }
        if (array->m_pElements != 0) {
            phHeap_Free(array->m_pElements);
        }
        array->m_pElements = elements;
    }
    return array->m_pElements + kElementSize * array->m_count++;
}

/** phBoundTaperedCapsule_02B8_p44 @ 0x823402B8 | size: 0x90 — each edge once; the polygons are triangles */
int phClothMesh_CountEdges(const phPolygonLayout* polygons, int polygonCount) {
    int edgeCount = 0;
    for (int polygon = 0; polygon < polygonCount; polygon++) {
        for (int side = 0; side < 3; side++) {
            if (OwnsEdge(polygon, CheckedPolygon(polygons[polygon].m_neighbor[side], polygonCount))) {
                edgeCount++;
            }
        }
    }
    return edgeCount;
}

/** The polygon whose edge is nearest to a point, in the space of the bound. Of the two at that edge, the one facing it. */
static int FindNearestPolygon(const phBoundGeometry* bound, const phVec4& point) {
    const phPolygonLayout* const polygons = phGuestPtr<const phPolygonLayout>(bound->m_pPolygons);
    const phVec4* const corners = phGuestPtr<const phVec4>(bound->m_pVertices);
    float leastDistance = FLT_MAX;
    int nearest = -1;
    int nearestSide = -1;
    for (int i = 0; i < static_cast<int>(bound->m_polygonCount); i++) {
        const phPolygonLayout& polygon = polygons[i];
        const int sideCount = polygon.m_vertex[3] != 0 ? 4 : 3;
        for (int side = 0; side < sideCount; side++) {
            if (!OwnsEdge(i, polygon.m_neighbor[side])) {
                continue;
            }
            const phVec4& corner = corners[polygon.m_vertex[side]];
            alignas(16) const phVec4 direction = corners[polygon.m_vertex[(side + 1) % sideCount]] - corner;
            alignas(16) const phVec4 start = corner - point;
            alignas(16) phVec4 offset;
            Segment_ClosestToOrigin(reinterpret_cast<const vec3*>(&start), reinterpret_cast<const vec3*>(&direction),
                                    reinterpret_cast<vec3*>(&offset));
            offset = (offset + point) - point;
            const float distance = phLengthFromSquare(phDot3(offset, offset));
            if (distance < leastDistance) {
                leastDistance = distance;
                nearest = i;
                nearestSide = side;
            }
        }
    }
    const phPolygonLayout& polygon = polygons[nearest];  // the original does not check for a bound without polygons
    const int neighbor = polygon.m_neighbor[nearestSide];
    if (neighbor != kNoClothIndex) {
        const phVec4 offset = point - corners[polygon.m_vertex[nearestSide]];
        if (HeightOver(polygon, offset) < HeightOver(polygons[neighbor], offset)) {
            return neighbor;
        }
    }
    return nearest;
}

/**
 * xe_9F50 @ 0x82339F50 | size: 0x478
 *
 * Finds the polygon that each vertex is over. `matrix` is that of the bound. The original then goes through the edges
 * of the polygons once more and tests how they are folded, but does nothing with the result.
 */
void phClothMesh_FindPolygons(phClothMesh* mesh, const phBoundGeometry* bound, const phMat44* matrix) {
    const int vertexCount = mesh->m_positions.m_count;
    if (mesh->m_pPolygonOfVertex == 0) {
        phClothPolygonMap* const map = static_cast<phClothPolygonMap*>(rage_Alloc(sizeof(phClothPolygonMap)));
        memset(map, 0, sizeof(*map));
        mesh->m_pPolygonOfVertex = phGuestAddress(map);
        phClothArray* const current = reinterpret_cast<phClothArray*>(&map->m_pCurrent);
        phUInt16Array_SetCount(current, vertexCount);
        for (int i = 0; i < vertexCount; i++) {
            Elements<uint16_t>(*current)[i] = 0;
        }
        phInt32Array_SetCount(reinterpret_cast<phClothArray*>(&map->m_pStart), vertexCount);
    }
    for (int i = 0; i < vertexCount; i++) {
        const phVec4 point = phUnrotate(*matrix, Elements<phVec4>(mesh->m_positions)[i] - matrix->row[3]);
        const int polygon = FindNearestPolygon(bound, point);
        const phClothPolygonMap* const map = phGuestPtr<phClothPolygonMap>(mesh->m_pPolygonOfVertex);
        phGuestPtr<uint16_t>(map->m_pCurrent)[i] = static_cast<uint16_t>(polygon);
        phGuestPtr<uint32_t>(map->m_pStart)[i] = static_cast<uint32_t>(polygon);
    }
}

/** phBoundTaperedCapsule_A3C8_p44 @ 0x8233A3C8 | size: 0x228 — exchanges the numbers of two vertices everywhere */
void phClothMesh_SwapVertices(phClothMesh* mesh, int a, int b, phClothTopology* topology) {
    for (int i = 0; i < mesh->m_edges.m_count; i++) {
        SwapIndex(&Elements<int32_t>(mesh->m_edges)[i * 2], a, b);
        SwapIndex(&Elements<int32_t>(mesh->m_edges)[i * 2 + 1], a, b);
    }
    Swap(Elements<phVec4>(mesh->m_positions), a, b);
    Swap(Elements<phVec4>(mesh->m_lastPositions), a, b);
    Swap(Elements<phVec4>(mesh->m_startPositions), a, b);
    if (topology != nullptr) {
        Swap(Elements<phClothVertexEdges>(topology->m_vertexEdges), a, b);
    }
    if (mesh->m_pPolygonOfVertex != 0) {
        const phClothPolygonMap* map = phGuestPtr<phClothPolygonMap>(mesh->m_pPolygonOfVertex);
        Swap(phGuestPtr<uint16_t>(map->m_pCurrent), a, b);
        Swap(phGuestPtr<uint32_t>(map->m_pStart), a, b);
    }
    if (topology != nullptr) {
        for (int i = 0; i < topology->m_triangleVertices.m_count; i++) {
            int32_t* vertices = &Elements<int32_t>(topology->m_triangleVertices)[i * 3];
            SwapIndex(&vertices[0], b, a);
            SwapIndex(&vertices[1], b, a);
            SwapIndex(&vertices[2], b, a);
        }
    }
}

/** phBoundTaperedCapsule_A5F0_p44 @ 0x8233A5F0 | size: 0x70 */
int phClothMesh_GetThirdVertex(const phClothMesh* mesh, int triangle, int edge, const phClothTopology* topology) {
    return ThirdVertex(mesh, triangle, edge, topology);
}

/** ke_A6D8 @ 0x8233A6D8 | size: 0x1C0 — relocates the pointer and the map, or clears it outside a resource */
void phClothMesh_ConstructPolygonMap(uint32_t* pointer) {
    if (!phResource_IsLoading(pointer)) {
        *pointer = 0;
        return;
    }
    phResource_Fixup(pointer, grcResourceMap::GetCurrent());
    const grcResourceMap* resource = grcResourceMap::GetCurrent();
    if (*pointer != 0) {
        phResource_Fixup(&phGuestPtr<phClothPolygonMap>(*pointer)->m_pCurrent, resource);
        phResource_Fixup(&phGuestPtr<phClothPolygonMap>(*pointer)->m_pStart, resource);
        phResource_Fixup(&phGuestPtr<phClothPolygonMap>(*pointer)->m_pReservedArray, resource);
    }
}

// =============================================================================
// Topology
// =============================================================================

/** ke_9BC0 @ 0x82339BC0 | size: 0x104 — relocates the arrays after loading */
void phClothMesh_Place(phClothMesh* mesh, const grcResourceMap* map) {
    phResource_Fixup(&mesh->m_edges.m_pElements, map);
    phResource_Fixup(&mesh->m_startPositions.m_pElements, map);
    phResource_Fixup(&mesh->m_positions.m_pElements, map);
    phResource_Fixup(&mesh->m_lastPositions.m_pElements, map);
    phClothMesh_ConstructPolygonMap(&mesh->m_pPolygonOfVertex);
}

/**
 * xe_9D98 @ 0x82339D98 | size: 0xDC
 *
 * The positions, now and one step before, get room for two more vertices, which are not counted: the origin twice,
 * but the second one is now at x = 1.
 */
void phClothMesh_Allocate(phClothMesh* mesh, int vertexCount, int edgeCount) {
    const auto setPosition = [](const phClothArray& array, int index, float x) {
        phVec4& position = Elements<phVec4>(array)[index];
        position.x = x;
        position.y = 0.0f;
        position.z = 0.0f;
    };
    phVec4Array_Resize(&mesh->m_startPositions, vertexCount);
    phVec4Array_Resize(&mesh->m_lastPositions, vertexCount + 2);
    setPosition(mesh->m_lastPositions, vertexCount, 0.0f);
    setPosition(mesh->m_lastPositions, vertexCount + 1, 0.0f);
    phVec4Array_Resize(&mesh->m_positions, vertexCount + 2);
    setPosition(mesh->m_positions, vertexCount, 0.0f);
    setPosition(mesh->m_positions, vertexCount + 1, 1.0f);
    phVec4Array_Resize(&mesh->m_positions, vertexCount);
    phVec4Array_Resize(&mesh->m_lastPositions, vertexCount);
    phIntPairArray_SetCount(&mesh->m_edges, edgeCount);
}

/** xe_E920 @ 0x8233E920 | size: 0xC0 */
void phClothTopology_Allocate(phClothTopology* topology, int vertexCount, int edgeCount, int polygonCount) {
    phIntTripleArray_SetCount(&topology->m_triangleEdges, polygonCount);
    phIntPairArray_SetCount(&topology->m_edgeTriangles, edgeCount);
    SetCount(&topology->m_vertexEdges, vertexCount, sizeof(phClothVertexEdges));
    phIntTripleArray_SetCount(&topology->m_triangleVertices, polygonCount);
    for (int i = 0; i < vertexCount; i++) {
        Elements<phClothVertexEdges>(topology->m_vertexEdges)[i].m_count = 0;
    }
}

/** phBoundTaperedCapsule_E9E0_p33 @ 0x8233E9E0 | size: 0x90 — the edge that both vertices have, or -1 */
int phClothTopology_FindEdge(const phClothTopology* topology, int vertexA, int vertexB) {
    const phClothVertexEdges* vertices = Elements<phClothVertexEdges>(topology->m_vertexEdges);
    const phClothVertexEdges* a = &vertices[vertexA];
    const phClothVertexEdges* b = &vertices[vertexB];
    int edge = -1;
    for (int i = 0; i < a->m_count && edge == -1; i++) {
        for (int k = 0; k < b->m_count && edge == -1; k++) {
            if (a->m_edges[i] == b->m_edges[k]) {
                edge = a->m_edges[i];
            }
        }
    }
    return edge;
}

/** phBoundTaperedCapsule_EA70_p33 @ 0x8233EA70 | size: 0x218 — edges get the numbers phVerletCloth_Init gives them */
void phClothTopology_Build(phClothTopology* topology, const phPolygonLayout* polygons, int polygonCount) {
    const auto addEdge = [topology](int vertex, int edge) {
        phClothVertexEdges* edges = &Elements<phClothVertexEdges>(topology->m_vertexEdges)[vertex];
        edges->m_edges[edges->m_count] = edge;  // the length is not checked
        edges->m_count++;
    };

    int edge = 0;
    for (int polygon = 0; polygon < polygonCount; polygon++) {
        const uint16_t* corners = polygons[polygon].m_vertex;
        for (int side = 0; side < 3; side++) {
            const int neighbor = CheckedPolygon(polygons[polygon].m_neighbor[side], polygonCount);
            if (OwnsEdge(polygon, neighbor)) {
                int32_t* triangles = &Elements<int32_t>(topology->m_edgeTriangles)[edge * 2];
                triangles[1] = neighbor;
                triangles[0] = polygon;
                addEdge(corners[side], edge);
                addEdge(corners[(side + 1) % 3], edge);
                edge++;
            }
        }
        for (int side = 0; side < 3; side++) {
            const int found = phClothTopology_FindEdge(topology, corners[side], corners[(side + 1) % 3]);
            Elements<int32_t>(topology->m_triangleEdges)[polygon * 3 + side] = found;
        }
        for (int corner = 0; corner < 3; corner++) {
            Elements<int32_t>(topology->m_triangleVertices)[polygon * 3 + corner] = corners[corner];
        }
    }
}

/** phBoundTaperedCapsule_E848_p33 @ 0x8233E848 | size: 0xD8 — relocates the arrays after loading */
void phClothTopology_Place(phClothTopology* topology, const grcResourceMap* map) {
    phResource_Fixup(&topology->m_triangleEdges.m_pElements, map);
    phResource_Fixup(&topology->m_edgeTriangles.m_pElements, map);
    phResource_Fixup(&topology->m_vertexEdges.m_pElements, map);
    phResource_Fixup(&topology->m_triangleVertices.m_pElements, map);
}

// =============================================================================
// Life time
// =============================================================================

/** v / divisors lane by lane. Like phDivide3, with a rounding error times v.w in the fourth lane. */
static phVec4 DivideLanes3(const phVec4& v, const phVec4& divisors) {
    return {phDivide3(v, divisors.x).x, phDivide3(v, divisors.y).y, phDivide3(v, divisors.z).z,
            phDivide3(v, divisors.w).w};
}

/** phVerletCloth::phVerletCloth (phBoundTaperedCapsule_EFC0_p33) @ 0x8233EFC0 | size: 0x210 */
void phVerletCloth_Construct(phVerletCloth* cloth) {
    const auto clear = [](void* array) { *static_cast<phClothArray*>(array) = phClothArray{0, 0, 0}; };
    phClothMesh* mesh = phVerletCloth_GetMesh(cloth);
    clear(&mesh->m_edges);
    clear(&mesh->m_startPositions);
    clear(&mesh->m_positions);
    clear(&mesh->m_lastPositions);
    phClothMesh_ConstructPolygonMap(&mesh->m_pPolygonOfVertex);
    cloth->m_pPolygonOfVertex = 0;
    clear(&cloth->m_pEdges);
    clear(&cloth->m_pSecondEdges);
    clear(&cloth->m_collisionParts);
    clear(&cloth->m_verticesOfPart);
    clear(&cloth->m_edgeRanges);
    clear(&cloth->m_pEdgeRangeIndices);
    clear(&cloth->m_pPartMotions);
    clear(&cloth->m_pMotionOfPart);

    cloth->m_lastTimeStep = 0.01667f;
    cloth->m_keptVelocity = 0.995f;
    cloth->m_part = -1;
    cloth->m_pInst = 0;
    cloth->m_instMotionShare = 0.85f;
    cloth->m_instBrakeShare = 0.1f;
    cloth->m_compressWeight = 0.25f;
    cloth->m_firstFree = 0;
    cloth->m_nIterations = 15;
    cloth->m_nIterationsPerCollision = 2;
    cloth->m_iterationsPerSecondEdges = 6;
    // The fourth lanes of the friction vectors stay unset.
    cloth->m_slowFriction.x = cloth->m_slowFriction.y = cloth->m_slowFriction.z = 0.65f;
    cloth->m_fastFriction.x = cloth->m_fastFriction.y = cloth->m_fastFriction.z = 0.00125f;
    cloth->m_thickness = 0.002f;
    cloth->m_margin = 0.002f;
    cloth->m_reservedAfterMargin = 0.01f;
    cloth->m_edgeDamping = 0.5f;
    cloth->m_edgeStiffness = 1.55f;
    cloth->m_secondCompressWeight = 0.7f;
    cloth->m_secondLengthScale = 1.0f;

    // Where the loss of a fast movement equals the part that a slow one loses.
    const phVec4& slow = cloth->m_slowFriction;
    const phVec4& fast = cloth->m_fastFriction;
    if (slow.x < FLT_EPSILON) {
        cloth->m_slowSpeedSq = phSplat(0.0f);
    } else {
        cloth->m_slowSpeedSq = DivideLanes3(phScale(fast, fast), phScale(slow, slow));
    }
}

/** ke_EDD0 @ 0x8233EDD0 | size: 0x1F0 — relocates the pointers after loading */
void phVerletCloth_Place(phVerletCloth* cloth, const grcResourceMap* map) {
    phClothMesh_Place(phVerletCloth_GetMesh(cloth), map);
    phResource_Fixup(&cloth->m_pEdges, map);
    phResource_Fixup(&cloth->m_pSecondEdges, map);
    phResource_Fixup(&cloth->m_collisionParts.m_pElements, map);
    PlaceArrays(&cloth->m_verticesOfPart, map);
    phResource_Fixup(&cloth->m_edgeRanges.m_pElements, map);
    phResource_Fixup(&cloth->m_pEdgeRangeIndices, map);
    phResource_Fixup(&cloth->m_pPartMotions, map);
    phResource_Fixup(&cloth->m_pMotionOfPart, map);
    phResource_Fixup(&cloth->m_pInst, map);
}

/** phBoundTaperedCapsule_0348_p44 @ 0x82340348 | size: 0x168 — takes over the vertices and the triangles of a mesh */
void phVerletCloth_Init(phVerletCloth* cloth, const phVec4* positions, int vertexCount,
                        const phPolygonLayout* polygons, int polygonCount) {
    cloth->m_simulatedCount = vertexCount;
    cloth->m_edgeCount = phClothMesh_CountEdges(polygons, polygonCount);
    phClothMesh_Allocate(phVerletCloth_GetMesh(cloth), vertexCount, cloth->m_edgeCount);
    for (int i = 0; i < cloth->m_simulatedCount; i++) {
        phGuestPtr<phVec4>(cloth->m_pPositions)[i] = positions[i];
    }

    int edge = 0;
    for (int polygon = 0; polygon < polygonCount; polygon++) {
        const uint16_t* corners = polygons[polygon].m_vertex;
        for (int side = 0; side < 3; side++) {
            if (OwnsEdge(polygon, CheckedPolygon(polygons[polygon].m_neighbor[side], polygonCount))) {
                phGuestPtr<int32_t>(cloth->m_pEdgeVertices)[edge * 2] = corners[side];
                phGuestPtr<int32_t>(cloth->m_pEdgeVertices)[edge * 2 + 1] = corners[(side + 1) % 3];
                edge++;
            }
        }
    }
    phVerletCloth_Start(cloth);
}

/** phBoundTaperedCapsule_01D8_p44 @ 0x823401D8 | size: 0xE0 — the present positions become start and rest shape */
void phVerletCloth_Start(phVerletCloth* cloth) {
    if (cloth->m_pInst != 0) {
        cloth->m_lastInstMatrix = phGuestPtr<const phInst>(cloth->m_pInst)->m_matrix;
        cloth->m_lastInstPosition = cloth->m_lastInstMatrix.row[3];
    }
    cloth->m_lastTimeStep = 0.01667f;
    cloth->m_usesSecondEdges = 0;
    const int count = cloth->m_vertexCount;
    for (int i = 0; i < count; i++) {
        phGuestPtr<phVec4>(cloth->m_pStartPositions)[i] = phGuestPtr<phVec4>(cloth->m_pPositions)[i];
    }
    cloth->ResetToStart();
    phVerletCloth_BuildEdges(cloth, nullptr);
}

/**
 * phBoundTaperedCapsule_F2B0_p39 @ 0x8233F2B0 | size: 0x128
 *
 * Moves the listed vertices to the front, where they are not simulated, and
 * rebuilds the edges. The list is changed to their new numbers. Only right for
 * a cloth without fixed vertices: the new places are counted from 0, but the
 * list from m_firstFree.
 */
void phVerletCloth_FixVertices(phVerletCloth* cloth, phClothArray* vertices, phClothTopology* topology,
                               const phClothSwapCallback* callback, float* compressWeights) {
    int32_t* const list = phGuestPtr<int32_t>(vertices->m_pElements);
    const int end = cloth->m_firstFree + vertices->m_count;
    int place = 0;
    for (int i = cloth->m_firstFree; i < end; i++, place++) {
        phClothMesh_SwapVertices(phVerletCloth_GetMesh(cloth), list[i], place, topology);
        if (compressWeights != nullptr) {
            Swap(compressWeights, list[i], place);
        }
        if (callback != nullptr) {
            typedef void (*SwapFunction)(void*, int, int);
            const SwapFunction swap = reinterpret_cast<SwapFunction>(phGuestPtr<void>(callback->m_pFunction));
            swap(phGuestPtr<void>(callback->m_pObject), list[i], place);
        }
        // The vertex that was at this place is now where the listed one was.
        for (int k = i + 1; k < cloth->m_firstFree + vertices->m_count; k++) {
            if (list[k] == place) {
                list[k] = list[i];
            }
        }
        list[i] = place;
    }
    cloth->m_firstFree += vertices->m_count;
    phVerletCloth_BuildEdges(cloth, compressWeights);
}

// =============================================================================
// Edges of the solver
// =============================================================================

/**
 * phBoundTaperedCapsule_F3D8 @ 0x8233F3D8 | size: 0x268
 *
 * Sorts edges so that those of each group of eight have no vertex in common,
 * as the solver moves eight edges at once. An edge that does not fit waits for
 * a later group. Edges whose first vertex is `fillVertex` always fit. Returns
 * how many edges at the end are not grouped.
 */
int phVerletEdges_Group(int count, phVerletEdge* edges, int /*unused*/, int fillVertex, int /*groupSize*/) {
    struct VertexPair {
        uint16_t m_first;
        uint16_t m_second;
    };
    const size_t size = static_cast<size_t>(count) * sizeof(phVerletEdge);
    phVerletEdge* const waiting = static_cast<phVerletEdge*>(__builtin_alloca(size));
    memcpy(waiting, edges, size);
    memset(edges, 0xFF, size);

    VertexPair group[kEdgesPerGroup];
    int groupCount = 0;
    int placed = 0;
    int firstSkipped = -1;
    for (int next = 0; placed < count && next < count;) {
        phVerletEdge& edge = waiting[next];
        if (IsNoEdge(edge)) {
            next++;
            continue;
        }
        VertexPair pair = {kNoClothIndex, kNoClothIndex};
        bool isInGroup = false;
        if (edge.m_vertex[0] != fillVertex) {
            pair = {edge.m_vertex[0], edge.m_vertex[1]};
            for (int i = 0; i < groupCount && !isInGroup; i++) {
                isInGroup = pair.m_first == group[i].m_first || pair.m_first == group[i].m_second ||
                            pair.m_second == group[i].m_first || pair.m_second == group[i].m_second;
            }
        }
        if (isInGroup) {
            if (firstSkipped < 0) {
                firstSkipped = next;
            }
            next++;
            continue;
        }
        group[groupCount] = pair;
        edges[placed++] = edge;
        memset(&edge, 0xFF, sizeof edge);
        groupCount = (groupCount + 1) % kEdgesPerGroup;
        next++;
        if (firstSkipped >= 0) {
            next = firstSkipped;
            firstSkipped = -1;
        }
    }

    int leftOver = 0;
    phVerletEdge* source = &waiting[firstSkipped];
    while (placed < count) {
        if (!IsNoEdge(*source)) {
            edges[placed++] = *source;
            memset(source, 0xFF, sizeof *source);
            leftOver++;
        }
        source++;
    }
    return leftOver;
}

/**
 * xe_F640 @ 0x8233F640 | size: 0x610
 *
 * Makes the edges of the solver from those of the mesh, with their present
 * lengths; edges between fixed vertices are left out. An edge resists being
 * short with the larger weight of its vertices. Empty edges fill up the groups.
 */
void phVerletCloth_BuildEdges(phVerletCloth* cloth, const float* compressWeights) {
    phClothArray* const edges = reinterpret_cast<phClothArray*>(&cloth->m_pEdges);
    cloth->m_edgeCount = 0;
    for (int i = 0; i < cloth->m_edgeVertexCount; i++) {
        const int32_t* ends = &phGuestPtr<int32_t>(cloth->m_pEdgeVertices)[i * 2];
        if (!IsFixed(cloth, ends[0]) || !IsFixed(cloth, ends[1])) {
            cloth->m_edgeCount++;
        }
    }
    const int paddedCount = (cloth->m_edgeCount + kEdgesPerGroup - 1) & ~(kEdgesPerGroup - 1);
    const int fillCount = paddedCount - cloth->m_edgeCount;
    if (edges->m_capacity < cloth->m_edgeCount + fillCount) {
        if (edges->m_capacity > 0) {
            rage_free(phGuestPtr<void>(edges->m_pElements));
            *edges = {0, 0, 0};
        }
        phBaseHeapScope baseHeap;
        const int capacity = fillCount + cloth->m_edgeCount;
        edges->m_pElements = capacity != 0 ? phHeap_Allocate(ArraySize(capacity, sizeof(phVerletEdge))) : 0;
        edges->m_capacity = static_cast<uint16_t>(capacity);
    }
    phVec4Array_Resize(edges, cloth->m_edgeCount);

    int stored = 0;
    for (int i = 0; i < cloth->m_edgeVertexCount; i++) {
        const int32_t* ends = &phGuestPtr<int32_t>(cloth->m_pEdgeVertices)[i * 2];
        const int a = ends[0];
        const int b = ends[1];
        if (IsFixed(cloth, a) && IsFixed(cloth, b)) {
            continue;
        }
        const phVec4* positions = phGuestPtr<phVec4>(cloth->m_pStartPositions);
        const phVec4 along = positions[a] - positions[b];
        phVerletEdge* edge = &phGuestPtr<phVerletEdge>(edges->m_pElements)[stored++];
        edge->m_restLengthSq = phDot3(along, along);
        edge->m_share = IsFixed(cloth, a) ? 0.0f : IsFixed(cloth, b) ? 1.0f : 0.5f;
        edge->m_compressWeight = compressWeights != nullptr ? Larger(compressWeights[a], compressWeights[b])
                                                            : cloth->m_compressWeight;
        edge->m_vertex[0] = static_cast<uint16_t>(a);
        edge->m_vertex[1] = static_cast<uint16_t>(b);
    }
    const auto appendFillEdge = [cloth](uint32_t edge) {
        SetFillEdge(phGuestPtr<phVerletEdge>(edge), cloth->m_simulatedCount, cloth->m_simulatedCount + 1);
    };
    for (int i = 0; i < fillCount; i++) {
        appendFillEdge(phVec4Array_Append(edges, 16));
    }

    cloth->m_edgeCount = paddedCount;
    int leftOver = phVerletEdges_Group(paddedCount, phGuestPtr<phVerletEdge>(edges->m_pElements), 0,
                                       cloth->m_simulatedCount, kEdgesPerGroup);
    while (leftOver > 0) {
        // One more group of empty edges, then again from the first group that was not full.
        for (int i = 0; i < kEdgesPerGroup; i++) {
            uint32_t edge;
            {
                phBaseHeapScope baseHeap;
                edge = phVec4Array_Append(edges, 16);
            }
            appendFillEdge(edge);
        }
        const int first = (cloth->m_edgeCount - leftOver) & ~(kEdgesPerGroup - 1);
        cloth->m_edgeCount += kEdgesPerGroup;
        leftOver = phVerletEdges_Group(cloth->m_edgeCount - first,
                                       phGuestPtr<phVerletEdge>(edges->m_pElements) + first, 0,
                                       cloth->m_simulatedCount, kEdgesPerGroup);
    }

    // Puts the edges into an array of just their size.
    const size_t size = static_cast<size_t>(cloth->m_edgeCount) * sizeof(phVerletEdge);
    void* const copy = __builtin_alloca(size);
    memcpy(copy, phGuestPtr<void>(edges->m_pElements), size);
    {
        phBaseHeapScope baseHeap;
        if (edges->m_pElements != 0) {
            phHeap_Free(edges->m_pElements);
        }
        *edges = {0, 0, 0};
    }
    if (edges->m_capacity == 0) {
        const int count = cloth->m_edgeCount;
        edges->m_capacity = static_cast<uint16_t>(count);
        edges->m_pElements = count != 0 ? phHeap_Allocate(ArraySize(count, sizeof(phVerletEdge))) : 0;
    }
    edges->m_count = static_cast<uint16_t>(cloth->m_edgeCount);
    memcpy(phGuestPtr<void>(edges->m_pElements), copy, size);
}

/**
 * xe_FC50 @ 0x8233FC50 | size: 0x588
 *
 * Second edges hold the cloth stiff: each joins the far vertices of two
 * triangles that share an edge. Those between fixed vertices or with a zero
 * weight or scale are left out. The original also works out the angle between
 * the triangles, but does not use it.
 */
void phVerletCloth_BuildSecondEdges(phVerletCloth* cloth, const phClothTopology* topology,
                                    const float* compressWeights, const float* lengthScales) {
    phClothArray* const edges = reinterpret_cast<phClothArray*>(&cloth->m_pSecondEdges);
    const phClothMesh* mesh = phVerletCloth_GetMesh(cloth);
    const auto isWanted = [=](int a, int b) {
        if (IsFixed(cloth, a) && IsFixed(cloth, b)) {
            return false;
        }
        if (compressWeights != nullptr && (compressWeights[a] == 0.0f || compressWeights[b] == 0.0f)) {
            return false;
        }
        return lengthScales == nullptr || !(lengthScales[a] == 0.0f || lengthScales[b] == 0.0f);
    };

    int edgeCount = 0;
    for (int i = 0; i < cloth->m_edgeVertexCount; i++) {
        const int32_t* triangles = &Elements<int32_t>(topology->m_edgeTriangles)[i * 2];
        if (triangles[0] == kNoClothIndex || triangles[1] == kNoClothIndex) {
            continue;
        }
        const int a = phClothMesh_GetThirdVertex(mesh, triangles[0], i, topology);
        const int b = phClothMesh_GetThirdVertex(mesh, triangles[1], i, topology);
        if (isWanted(a, b)) {
            edgeCount++;
        }
    }
    if (edgeCount == 0) {
        cloth->m_usesSecondEdges = 0;
        return;
    }
    cloth->m_usesSecondEdges = 1;
    const int fillCount = ((edgeCount + kEdgesPerGroup - 1) & ~(kEdgesPerGroup - 1)) - edgeCount;
    if (edges->m_capacity < fillCount + edgeCount) {
        if (edges->m_capacity > 0) {
            rage_free(phGuestPtr<void>(edges->m_pElements));
            *edges = {0, 0, 0};
        }
        phVec4Array_Allocate(&edges->m_pElements, fillCount + edgeCount);
    }
    phVec4Array_Resize(edges, edgeCount);

    int stored = 0;
    for (int i = 0; i < cloth->m_edgeVertexCount; i++) {
        const int32_t* triangles = &Elements<int32_t>(topology->m_edgeTriangles)[i * 2];
        if (triangles[0] == kNoClothIndex || triangles[1] == kNoClothIndex) {
            continue;
        }
        const int a = ThirdVertex(mesh, triangles[0], i, topology);
        const int b = ThirdVertex(mesh, triangles[1], i, topology);
        if (!isWanted(a, b)) {
            continue;
        }
        phVerletEdge* edge = &phGuestPtr<phVerletEdge>(edges->m_pElements)[stored++];
        edge->m_vertex[0] = static_cast<uint16_t>(a);
        edge->m_vertex[1] = static_cast<uint16_t>(b);
        const phVec4* positions = phGuestPtr<phVec4>(cloth->m_pStartPositions);
        const phVec4 along = positions[b] - positions[a];
        const float scale = lengthScales != nullptr ? Larger(lengthScales[a], lengthScales[b])
                                                    : cloth->m_secondLengthScale;
        edge->m_restLengthSq = phDot3(along, along) * scale * scale;
        edge->m_compressWeight = compressWeights != nullptr ? Larger(compressWeights[a], compressWeights[b])
                                                            : cloth->m_secondCompressWeight;
        edge->m_share = IsFixed(cloth, a) ? 0.0f : IsFixed(cloth, b) ? 1.0f : 0.5f;
    }
    for (int i = 0; i < fillCount; i++) {
        SetFillEdge(phGuestPtr<phVerletEdge>(phVec4Array_Append(edges, 16)), i * 2, i * 2 + 1);
    }
}

// =============================================================================
// Reactions to a movement from outside
// =============================================================================

/**
 * fxHair_06E8_wrh @ 0x823406E8 | size: 0x190
 *
 * After the vertices were put somewhere else: tells the parts of the instance's bound that they have moved, and finds
 * the polygons of the bound that the vertices are over now.
 */
void phVerletCloth_UpdateAfterJump(phVerletCloth* cloth) {
    alignas(16) phMat44 matrix = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 0}}};  // @ 0x825CB800
    const auto* const inst = phGuestPtr<const rage::phInst>(cloth->m_pInst);
    if (inst != nullptr && inst->m_pArchetype != 0) {
        phBound* bound = inst->Bound();
        if (bound != nullptr) {
            if (bound->m_type == PH_BOUND_COMPOSITE) {
                const auto* const composite = static_cast<const phBoundComposite*>(bound);
                matrix = inst->m_matrix;
                Matrix_PreMultiply(&matrix.row[0].x,
                                   &phGuestPtr<phMat44>(composite->m_pChildMatrices)[cloth->m_part].row[0].x);
                bound->SetUpdatesWorldSpace(true);
                for (int i = 0; i < cloth->m_collisionParts.m_count; i++) {
                    const int part = Elements<int32_t>(cloth->m_collisionParts)[i];
                    composite->GetChild(part)->SetUpdatesWorldSpace(true);
                }
            }
            bound = inst->Bound();
            if (bound->m_type == PH_BOUND_COMPOSITE && cloth->m_part >= 0) {
                bound = static_cast<const phBoundComposite*>(bound)->GetChild(cloth->m_part);
            }
            phClothMesh_FindPolygons(phVerletCloth_GetMesh(cloth), static_cast<const phBoundGeometry*>(bound), &matrix);
        }
    }
    cloth->UpdateSphere();
}

/**
 * game_1C88 @ 0x82341C88 | size: 0x2C0
 *
 * The normal of each vertex is the mean of the normals of the triangles around it, weighted by their areas. A triangle
 * counts twice for each of its vertices, once for each edge.
 */
void phVerletCloth_CalcNormals(const phVerletCloth* cloth, phVec4* normals, const phClothTopology* topology) {
    const int triangleCount = topology->m_triangleEdges.m_count;
    const int vertexCount = cloth->m_vertexCount;
    phVec4* const triangleNormals = static_cast<phVec4*>(__builtin_alloca(triangleCount * sizeof(phVec4)));
    float* const counts = static_cast<float*>(__builtin_alloca(vertexCount * sizeof(float)));

    const phVec4* const positions = phGuestPtr<const phVec4>(cloth->m_pPositions);
    for (int i = 0; i < triangleCount; i++) {
        const int32_t* const corners = &Elements<int32_t>(topology->m_triangleVertices)[i * 3];
        const phVec4& origin = positions[corners[0]];
        triangleNormals[i] = phCross3(positions[corners[1]] - origin, positions[corners[2]] - origin);
    }
    for (int i = 0; i < vertexCount; i++) {
        counts[i] = 0.0f;
        normals[i] = phSplat(0.0f);
    }
    for (int i = 0; i < cloth->m_edgeVertexCount; i++) {
        const int32_t* const triangles = &Elements<int32_t>(topology->m_edgeTriangles)[i * 2];
        const int32_t* const ends = &phGuestPtr<int32_t>(cloth->m_pEdgeVertices)[i * 2];
        for (int side = 0; side < 2; side++) {
            if (triangles[side] == kNoClothIndex) {
                continue;
            }
            for (int end = 0; end < 2; end++) {
                normals[ends[end]] = normals[ends[end]] + triangleNormals[triangles[side]];
                counts[ends[end]] += 1.0f;
            }
        }
    }
    for (int i = 0; i < vertexCount; i++) {
        normals[i] = phNormalize3(normals[i] * (1.0f / counts[i]));
    }
}

} // namespace rage
