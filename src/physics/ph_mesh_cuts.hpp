/**
 * ph_mesh_cuts.hpp — where the edges of one polygon mesh go through the
 * polygons of another. The contacts of two meshes are made from these cuts.
 * Private to src/physics.
 */
#pragma once

#include "ph_bound_geometry.hpp"
#include "ph_impact_list.hpp"

const int kMaxMeshCuts = 144;

/** Bits of phMeshCut::m_flags. */
enum phMeshCutFlag : uint8_t {
    PH_CUT_FLAG_01 = 0x01,
    PH_CUT_FLAG_02 = 0x02,
    PH_CUT_FLAG_04 = 0x04,
    PH_CUT_FLAG_08 = 0x08,
    PH_CUT_FLAG_10 = 0x10,
    PH_CUT_INNER_EDGE = 0x40,   // both ends are inside the other mesh
    PH_CUT_VERTEX_PATH = 0x80,  // the path of a vertex during the step instead of an edge
};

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
    float    m_unkDC;            // +0xDC
    int32_t  m_unkE0;            // +0xE0
    uint8_t  m_unkE4[48];        // +0xE4
    uint8_t  m_flags;            // +0x114
    uint8_t  m_flags2;           // +0x115
    uint8_t  m_unk116[10];       // +0x116
};
PH_CHECK_OFFSET(phMeshCut, m_edge, 0x50);
PH_CHECK_OFFSET(phMeshCut, m_matrix, 0x90);
PH_CHECK_OFFSET(phMeshCut, m_pBound, 0xD4);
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
