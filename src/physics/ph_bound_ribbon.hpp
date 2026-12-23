/**
 * ph_bound_ribbon.hpp — the ribbon bound: a strip ("road") between two curves.
 * Private to src/physics.
 *
 * The strip is cut into segments by planes ("sections") across the curves.
 * Height is measured along a normal of the surface, depth is the opposite.
 */
#pragma once

#include "ph_bound_layout.hpp"
#include "ph_impact_list.hpp"

/** cvCurve (vtable 0x82058A84). The virtual methods are empty until a derived class fills them in. */
struct phCurveLayout {
    uint32_t m_pVtable;     // +0x00
    uint8_t  m_unk04;       // +0x04
    uint8_t  m_isClosed;    // +0x05
    uint8_t  m_unk06[2];    // +0x06
    uint32_t m_pPoints;     // +0x08  phVec4[]
    uint16_t m_pointCount;  // +0x0C
    uint16_t m_capacity;    // +0x0E
};
static_assert(sizeof(phCurveLayout) == 0x10, "phCurveLayout");

/** Slot 3. `segment` is -1 or 0 here; `outTangent` may be null. */
inline void phCurve_Evaluate(uint32_t curve, phVec4* outPoint, int segment, float t, phVec4* outTangent = nullptr) {
    phGuestVCall<3>(phGuestPtr<void>(curve), outPoint, segment, t, outTangent, static_cast<phVec4*>(nullptr));
}

/** Slot 4 of the first curve: several curves at the same t. */
inline void phCurves_Evaluate(const uint32_t* curves, int count, phVec4* outPoints, float t,
                              const uint32_t* outTangents) {
    phGuestVCall<4>(phGuestPtr<void>(curves[0]), count, curves, outPoints, -1, t, outTangents);
}

inline const uint32_t* phRibbon_Curves(const phBoundRibbonLayout* ribbon) {
    return phGuestPtr<const uint32_t>(ribbon->m_pCurves);
}

/** Position of node `index` of `level` in the arrays of the box tree. Its children are 2 * index and 2 * index + 1. */
inline int phRibbonNode_Index(int level, int index) {
    return (1 << level) - 2 + index;
}

struct phMeshCut;

// ── Curves ──────────────────────────────────────────────────────────────────

void  phCurve_Load(phCurveLayout* self, void* tokenizer);                                 // @ 0x822A2948

// ── Building ────────────────────────────────────────────────────────────────

void  phBoundRibbon_AllocateCurves(void* self, int count);                                // @ 0x8229DD80
void  phBoundRibbon_CalculateSphere(const void* self, phVec4* outCentre, float* outRadius, float startT, float endT,
                                    phVec4* outMin, phVec4* outMax);                      // @ 0x8229E2F0
void  phBoundRibbon_CalculateSlab(const void* self, const phVec4* centre, phVec4* outNormal, float* outHalfHeight,
                                  float* outOffset, float startT, float endT);            // @ 0x8229E748
void  phBoundRibbon_BalanceSections(const void* unused, float* sectionT, int segmentCount,
                                    const float* weights);                                // @ 0x8229EA00
void  phBoundRibbon_MeasureSegments(const void* self, const float* sectionT, int segmentCount, float* outHalfHeights,
                                    float* outOffsets, phVec4* outNormals);               // @ 0x8229EC50
void  phBoundRibbon_BuildSegments(void* self);                                            // @ 0x822A0268

// ── Queries ─────────────────────────────────────────────────────────────────

int   phBoundRibbon_FindSegment(const void* self, const phVec4* point);                   // @ 0x822A2200
float phBoundRibbon_FindCurveT(const void* self, const phVec4* point, int segment);       // @ 0x822A2270
float phBoundRibbon_DepthBelow(const void* unused, const phVec4* point, const phVec4* left, const phVec4* right,
                               const phVec4* tangent, phVec4* outNormal);                 // @ 0x822A2370
float phBoundRibbon_DepthAt(const void* self, float t, const phVec4* point, phVec4* outTangent, phVec4* outNormal,
                            float* outDepth, phVec4* outEdges);                           // @ 0x822A00C8
bool  phBoundRibbon_FindVertexSegment(const void* self, int vertex, const phVec4* points, uint32_t* states,
                                      int32_t* outSegment);                               // @ 0x822A0030
bool  phBoundRibbon_MayTouchSlabs(const void* self, const phVec4* start, const phVec4* end, int startSegment,
                                  int endSegment, uint8_t withInside);                    // @ 0x822A0148
bool  phBoundRibbon_NodeTouchesSphere(const void* self, const phVec4* centre, float radius, int index, int level,
                                      const phVec4* boxCorners);                          // @ 0x8229EF38
bool  phBoundRibbon_FindSphereContact(const void* self, const phVec4* lastCentre, const phVec4* centre, float radius,
                                      phVec4* outZero, phVec4* outOnSphere, float* outDepth, phVec4* outNormal,
                                      int32_t* outSegment);                               // @ 0x8229FD50
int   phLine_SideOfEdge(const phVec4* point, const phVec4* edgeStart, const phVec4* edgeEnd, float* outAlong,
                        float* outLengthSq);                                              // @ 0x8229F160

// ── Contacts with a mesh ────────────────────────────────────────────────────

bool  phBoundRibbon_CutBorder(const void* unused, const phVec4* start, const phVec4* end, const phVec4* borderStart,
                              const phVec4* borderEnd, float maxDepth, phMeshCut* cut,
                              float startDepth);                                          // @ 0x8229F1D0
int   phBoundRibbon_CutEdge(const void* self, int startVertex, int endVertex, const phVec4* points, phVec4* normals,
                            float* depths, phVec4* tangents, uint32_t* states, phMeshCut* cut,
                            uint8_t withBorders);                                         // @ 0x8229F360
int   phBoundRibbon_CutInnerEdge(const void* self, int startVertex, int endVertex, const phVec4* points,
                                 phVec4* normals, float* depths, phVec4* tangents, uint32_t* states,
                                 phMeshCut* cut);                                         // @ 0x8229F890
bool  phBoundRibbon_TouchesMesh(const void* self, const void* mesh, const phMat44* matrix);  // @ 0x822A0F10
bool  phBoundRibbon_FindMeshCuts(void* self, void* mesh, const phMat44* matrix, const phMat44* lastMatrix,
                                 float unused, phMeshCut* cuts, int32_t* outCount, uint8_t isMoving);  // @ 0x822A1230
bool  phBoundRibbon_AddImpactsFromCuts(void* self, phMeshCut* unusedCuts, phImpactListLayout* impacts,
                                       int count);                                        // @ 0x822A1C18
