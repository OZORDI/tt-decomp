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
    phGuestPtr<void>(curve)->UpdateWorldSpace(outPoint, segment, t, outTangent, nullptr);
}

/** Slot 4 of the first curve: several curves at the same t. */
inline void phCurves_Evaluate(const uint32_t* curves, int count, phVec4* outPoints, float t,
                              const uint32_t* outTangents) {
    phGuestVCall<4>(phGuestPtr<void>(curves[0]), count, curves, outPoints, -1, t, outTangents);
}

inline const uint32_t* phRibbon_Curves(const phBoundRibbon* ribbon) {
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


// ── Queries ─────────────────────────────────────────────────────────────────

int   phLine_SideOfEdge(const phVec4* point, const phVec4* edgeStart, const phVec4* edgeEnd, float* outAlong,
                        float* outLengthSq);                                              // @ 0x8229F160

// ── Contacts with a mesh ────────────────────────────────────────────────────

