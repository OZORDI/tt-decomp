/**
 * ph_mesh_cuts.hpp — where the edges of one polygon mesh go through the
 * polygons of another. The contacts of two meshes are made from these cuts.
 * Private to src/physics.
 */
#pragma once

#include "ph_bound_geometry.hpp"
#include "ph_impact_list.hpp"

#include <cstring>

const int kMaxMeshCuts = 144;

/** Bits of phMeshCut::m_flags. The upper three survive phMeshCuts_Pair. */
enum phMeshCutFlag : uint8_t {
    PH_CUT_NO_EDGE_IMPACT = 0x01,   // the edge passes the mesh by, or an impact of its vertex covers it
    PH_CUT_APPROACHES = 0x02,       // at the current speed the contact began within the last steps
    PH_CUT_GOES_THROUGH = 0x04,     // the edge comes out again: both ends are outside
    PH_CUT_VERTEX_PENDING = 0x08,   // the vertex gets an impact if no edge impact covers it
    PH_CUT_VERTEX_DONE = 0x10,      // looked at together with the other cuts of the same vertex
    PH_CUT_CROSSING_FITS = 0x20,    // the normal of m_crossing lies between the polygons of both edges
    PH_CUT_INNER_EDGE = 0x40,   // both ends are inside the other mesh
    PH_CUT_VERTEX_PATH = 0x80,  // the path of a vertex during the step instead of an edge
};

const uint8_t PH_CUT_HAS_IMPACT = 0x80;  // in phMeshCut::m_flags2

struct phMeshCut {
    phVec4   m_unk00;            // +0x00
    phVec4   m_position;         // +0x10
    phVec4   m_faceNormal;       // +0x20
    float    m_t;                // +0x30  along the edge, 0..1
    float    m_depth;            // +0x34  of the end that is inside
    uint8_t  m_unk38[8];         // +0x38
    uint16_t m_face;             // +0x40  polygon of the other mesh
    uint8_t  m_unk42[2];         // +0x42
    uint8_t  m_endIsInside;      // +0x44  1 for m_end, 0 for m_start
    uint8_t  m_unk45[11];        // +0x45
    int32_t  m_edge;             // +0x50  polygon * 4 + side; the vertex for a vertex path
    int32_t  m_startVertex;      // +0x54  -1 for a vertex path
    int32_t  m_endVertex;        // +0x58
    uint8_t  m_unk5C[4];         // +0x5C
    phVec4   m_start;            // +0x60
    phVec4   m_end;              // +0x70
    phVec4   m_edgeNormal;       // +0x80  sum of the normals on both sides
    phMat44  m_matrix;           // +0x90  of the mesh that has the edge
    uint32_t m_pFace;            // +0xD0  phPolygonLayout
    uint32_t m_pBound;           // +0xD4  the mesh that has the edge
    uint32_t m_pOther;           // +0xD8  the mesh that is cut
    float    m_contactTime;      // +0xDC  how long ago the contact began, FLT_MAX if it moves away
    int32_t  m_crossing;         // +0xE0  the cut in the other table whose edge touches this one, or -1
    float    m_crossingHeight;   // +0xE4  of the other edge over the polygon
    uint8_t  m_unkE8[8];         // +0xE8
    phVec4   m_crossingMiddle;   // +0xF0  between the two edges
    phVec4   m_crossingNormal;   // +0x100
    float    m_crossingDepth;    // +0x110
    uint8_t  m_flags;            // +0x114
    uint8_t  m_flags2;           // +0x115
    uint8_t  m_unk116[10];       // +0x116
};
PH_CHECK_OFFSET(phMeshCut, m_edge, 0x50);
PH_CHECK_OFFSET(phMeshCut, m_matrix, 0x90);
PH_CHECK_OFFSET(phMeshCut, m_pBound, 0xD4);
PH_CHECK_OFFSET(phMeshCut, m_crossingMiddle, 0xF0);
PH_CHECK_OFFSET(phMeshCut, m_flags, 0x114);
static_assert(sizeof(phMeshCut) == 0x120, "phMeshCut");

/** Work space for the pair that is being tested: the cuts of the edges of A and of B. */
extern phMeshCut g_phMeshCutsA[kMaxMeshCuts];  // @ 0x82624D40
extern phMeshCut g_phMeshCutsB[kMaxMeshCuts];  // @ 0x8261AB40

float phBoundGeometry_MaxExtent(const void* self, const phVec4* direction, const phMat44* matrix,
                                const phVec4* lastPosition, phVec4* outLocalDirection);  // @ 0x822B0750
bool phMeshes_FindCuts(void* self, phImpactListLayout* impacts, const phVec4* separation, int32_t* outCountA,
                       int32_t* outCountB);                                              // @ 0x822B2A50
int  phMeshCuts_AddInnerEdges(void* self, phMeshCut* cuts, int count, const phMat44* matrix);  // @ 0x822B3658
void phMeshCuts_ToWorld(const phMat44* matrix, const phMat44* otherMatrix, phMeshCut* cuts, int count);  // @ 0x822B66A8
bool phMeshes_AddImpactsFromCuts(void* self, phImpactListLayout* impacts, const phVec4* separation, int32_t* countA,
                                 int32_t* countB);                                       // @ 0x822B69F0
bool phMeshes_MakeImpacts(void* self, const phVec4* separation, const phMat44* matrixA, const phMat44* lastMatrixA,
                          const phMat44* matrixB, const phMat44* lastMatrixB, int countA, int countB,
                          phImpactListLayout* impacts);                                  // @ 0x822B7448
void phMeshCuts_Pair(phMeshCut* cuts, int count);                                        // @ 0x8228D840
void phMeshCuts_AddVertexImpact(int vertex, phMeshCut* cuts, int count, const phImpactListLayout* list,
                                phImpactLayout** impact, int* remaining, uint8_t isA);   // @ 0x822B3BC8
void phMeshCut_AddPendingImpact(phMeshCut* cut, phImpactLayout** impact, int* remaining, uint8_t isA);  // @ 0x822B47F8
void phMeshCut_SetCrossing(phMeshCut* cut, int crossing, uint8_t isMoving, uint8_t isParallel, const phVec4* middle,
                           const phVec4* point, const phVec4* otherPoint, const phVec4* normal, float depth,
                           float depthSq, uint8_t fits, float time, float timeLimit);    // @ 0x822B2CA0
bool phMeshCut_FindFaceEdge(const phMeshCut* cut, const phVec4* velocity, const phMat44* matrix,
                            const phMat44* inverse, const phVec4* direction, phVec4* outNormal, phVec4* outMiddle,
                            float* outDepth, int* outEdge, uint8_t* outIsMoving, uint8_t edgeIsOfA);  // @ 0x822B2E20
void phMeshCuts_ClearPending(phMeshCut* cut, phMeshCut* other, uint8_t withNext, uint8_t otherWithNext,
                             float depth);                                               // @ 0x822B8ED0
int  phMeshes_RemoveVertexImpacts(const void* self, phImpactListLayout* list, int end, int edgeA, int edgeB);  // @ 0x822B8F68

// ── Small helpers ───────────────────────────────────────────────────────────

/** The sign bit, so also true for -0. */
inline bool phMesh_IsNegative(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    return (bits >> 31) != 0;
}

inline int phMesh_NextSide(const phPolygonLayout& polygon, int side) {
    return side >= phPolygonLayout_VertexCount(polygon) - 1 ? 0 : side + 1;
}

inline phVec4 phMesh_NormalAt(const phPolygonLayout* polygons, int index) {
    return phPolygonLayout_Normal(polygons[index]);
}

inline const phVec4* phMesh_Corners(const phBoundGeometryLayout* bound) {
    return phGuestPtr<const phVec4>(bound->m_pVertices);
}

/** As phTransformPoint and phRotate, but w is left alone. */
inline void phMesh_TransformInPlace(const phMat44& m, phVec4* v) {
    const phVec4 p = phTransformPoint(m, *v);
    v->x = p.x;
    v->y = p.y;
    v->z = p.z;
}

inline void phMesh_RotateInPlace(const phMat44& m, phVec4* v) {
    const phVec4 p = phRotate(m, *v);
    v->x = p.x;
    v->y = p.y;
    v->z = p.z;
}
