/**
 * ph_cloth_topology.hpp — how the vertices, edges and triangles of a verlet cloth
 * hang together, and the building of a cloth from a mesh. Private to src/physics.
 */
#pragma once

#include "ph_verlet_cloth.hpp"

namespace rage { struct ResourceMap; }
using grcResourceMap = rage::ResourceMap;

namespace rage {

constexpr int kNoClothIndex = 0xFFFF;
constexpr int kEdgesPerGroup = 8;  // edges of one group have no vertex in common

/** The first part of phVerletCloth, from +0x00C. */
struct phClothMesh {
    phClothArray m_edges;             // +0x00 — int32_t[2], the vertices of each edge
    phClothArray m_startPositions;    // +0x08 — phVec4[]
    phClothArray m_positions;         // +0x10 — phVec4[]
    phClothArray m_lastPositions;     // +0x18 — phVec4[]
    uint32_t     m_pPolygonOfVertex;  // +0x20 — phClothPolygonMap, or null
};
static_assert(sizeof(phClothMesh) == 0x24, "phClothMesh");

inline phClothMesh* phVerletCloth_GetMesh(phVerletCloth* cloth) {
    return reinterpret_cast<phClothMesh*>(&cloth->m_pEdgeVertices);
}

struct phClothVertexEdges {
    int32_t m_edges[22];  // +0x00
    int32_t m_count;      // +0x58
};
static_assert(sizeof(phClothVertexEdges) == 0x5C, "phClothVertexEdges");

struct phClothTopology {
    phClothArray m_triangleEdges;     // +0x00 — int32_t[3], along sides 01, 12 and 20
    phClothArray m_edgeTriangles;     // +0x08 — int32_t[2], kNoClothIndex if there is no second one
    phClothArray m_vertexEdges;       // +0x10 — phClothVertexEdges[]
    phClothArray m_triangleVertices;  // +0x18 — int32_t[3]
};
static_assert(sizeof(phClothTopology) == 0x20, "phClothTopology");

/** Told about each swap of two vertices, for data that others keep by vertex. */
struct phClothSwapCallback {
    uint32_t m_pObject;    // +0x00
    uint32_t m_pFunction;  // +0x04 — (object, vertexA, vertexB)
};

// ── Mesh and topology ───────────────────────────────────────────────────────

int  phClothMesh_CountEdges(const phPolygonLayout* polygons, int polygonCount);                      // @ 0x823402B8
void phClothMesh_SwapVertices(phClothMesh* mesh, int a, int b, phClothTopology* topology);           // @ 0x8233A3C8
int  phClothMesh_GetThirdVertex(const phClothMesh* mesh, int triangle, int edge,  // @ 0x8233A5F0
                                const phClothTopology* topology);
void phClothMesh_ConstructPolygonMap(uint32_t* pointer);                                             // @ 0x8233A6D8
void phClothMesh_FindPolygons(phClothMesh* mesh, const phBoundGeometryLayout* bound, const phMat44* matrix);  // @ 0x82339F50

void phIntPairArray_SetCount(phClothArray* array, int count);                                        // @ 0x8233A660
void phIntTripleArray_SetCount(phClothArray* array, int count);                                      // @ 0x8233EC88

void phClothTopology_Allocate(phClothTopology* topology, int vertexCount, int edgeCount,  // @ 0x8233E920
                              int polygonCount);
void phClothTopology_Build(phClothTopology* topology, const phPolygonLayout* polygons,  // @ 0x8233EA70
                           int polygonCount);
int  phClothTopology_FindEdge(const phClothTopology* topology, int vertexA, int vertexB);            // @ 0x8233E9E0
void phClothTopology_Place(phClothTopology* topology, const grcResourceMap* map);                    // @ 0x8233E848

// ── Cloth ───────────────────────────────────────────────────────────────────

void phVerletCloth_Construct(phVerletCloth* cloth);                                                  // @ 0x8233EFC0
void phVerletCloth_Place(phVerletCloth* cloth, const grcResourceMap* map);                           // @ 0x8233EDD0
void phVerletCloth_Init(phVerletCloth* cloth, const phVec4* positions, int vertexCount,  // @ 0x82340348
                        const phPolygonLayout* polygons, int polygonCount);
void phVerletCloth_Start(phVerletCloth* cloth);                                                      // @ 0x823401D8
void phVerletCloth_FixVertices(phVerletCloth* cloth, phClothArray* vertices, phClothTopology* topology,  // @ 0x8233F2B0
                               const phClothSwapCallback* callback, float* compressWeights);
void phVerletCloth_BuildEdges(phVerletCloth* cloth, const float* compressWeights);                   // @ 0x8233F640
void phVerletCloth_BuildSecondEdges(phVerletCloth* cloth, const phClothTopology* topology,  // @ 0x8233FC50
                                    const float* compressWeights, const float* lengthScales);
void phVerletCloth_UpdateAfterJump(phVerletCloth* cloth);                                            // @ 0x823406E8
void phVerletCloth_CalcNormals(const phVerletCloth* cloth, phVec4* normals, const phClothTopology* topology);  // @ 0x82341C88
int  phVerletEdges_Group(int count, phVerletEdge* edges, int unused, int fillVertex, int groupSize); // @ 0x8233F3D8

} // namespace rage
