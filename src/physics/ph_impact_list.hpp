/**
 * ph_impact_list.hpp — guest layout of the contact list filled by the bound
 * pair tests (slots 27 to 31). Private to src/physics.
 *
 * phImpactList in ph_world.hpp and pongImpactList in the ball code describe
 * the same memory; this version names what the bound code uses.
 */
#pragma once

#include "ph_bound_layout.hpp"

/** What touches what, seen from object A. @ 0x820290AC gives the reversed value. */
enum phImpactKind : uint32_t {
    PH_IMPACT_GENERAL = 0,
    PH_IMPACT_FACE_ON_A = 1,
    PH_IMPACT_FACE_ON_B = 2,
    PH_IMPACT_EDGES = 3,
};

struct phImpactLayout {
    uint32_t m_kind;           // +0x00  phImpactKind
    int32_t  m_element[2];     // +0x04  polygon, edge or material part of A and B
    int32_t  m_part[2];        // +0x0C  composite part of A and B
    uint8_t  m_unk14[12];      // +0x14
    phVec4   m_position[2];    // +0x20  contact point on A and on B
    phVec4   m_normal;         // +0x40
    float    m_depth;          // +0x50
    float    m_friction;       // +0x54
    float    m_restitution;    // +0x58
    uint8_t  m_unk5C;          // +0x5C
    uint8_t  m_unk5D[3];       // +0x5D
    phVec4   m_unk60;          // +0x60
    phVec4   m_unk70[2];       // +0x70
    phVec4   m_unk90;          // +0x90
    uint32_t m_pInstance[2];   // +0xA0
    uint32_t m_unkA8[2];       // +0xA8
};
PH_CHECK_OFFSET(phImpactLayout, m_position, 0x20);
PH_CHECK_OFFSET(phImpactLayout, m_unk60, 0x60);
PH_CHECK_OFFSET(phImpactLayout, m_pInstance, 0xA0);
static_assert(sizeof(phImpactLayout) == 0xB0, "phImpactLayout");

const int kMaxImpacts = 96;

struct phImpactListLayout {
    int32_t  m_count;               // +0x0000
    uint32_t m_unk04;               // +0x0004
    uint8_t  m_unk08[8];            // +0x0008
    phImpactLayout m_impacts[kMaxImpacts];  // +0x0010
    uint32_t m_pMatrix[2];          // +0x4210  phMat44 of A and B
    uint32_t m_unk4218[2];          // +0x4218
    phMat44  m_lastMatrix[2];       // +0x4220  at the start of the step
    uint32_t m_pBound[2];           // +0x42A0
    uint32_t m_pCollider[2];        // +0x42A8
    uint32_t m_pInstance[2];        // +0x42B0
};
PH_CHECK_OFFSET(phImpactListLayout, m_pMatrix, 0x4210);
PH_CHECK_OFFSET(phImpactListLayout, m_pBound, 0x42A0);
static_assert(sizeof(phImpactListLayout) == 0x42B8, "phImpactListLayout");

void phImpact_Set(phImpactLayout* impact, uint32_t kind, int32_t elementA, int32_t elementB, float depth,
                  const phVec4* positionA, const phVec4* positionB, const phVec4* normal, uint8_t unk5C);  // @ 0x82411168
void phImpact_Reverse(phImpactLayout* impact);                                            // @ 0x82411218

void phImpactList_Constructor(phImpactListLayout* list);                                  // @ 0x822943E8
uint32_t phImpactList_GetCollider(const phImpactListLayout* list, uint32_t instance);     // @ 0x822944B8
void phImpactList_SwapObjects(phImpactListLayout* list);                                  // @ 0x82294548
bool phImpactList_SortByBoundType(phImpactListLayout* list);                              // @ 0x82294600
void phImpactList_Reverse(phImpactListLayout* list, int firstImpact);                     // @ 0x82294650
bool phImpactList_Add(phImpactListLayout* list, const phVec4* positionA, const phVec4* positionB, const phVec4* normal,
                      float depth, uint32_t kind, int32_t elementA, int32_t elementB, const phVec4* unk60,
                      uint8_t unk5C);                                                     // @ 0x822946B8
void phImpactList_RelativeTravel(const phMat44* matrix, const phMat44* lastMatrix, const phVec4* otherLastPosition,
                                 const phVec4* separation, phVec4* outTravel);            // @ 0x822953D0
void phSegmentHit_ToWorld(phSegmentHit* hit, const phMat44* matrix);                      // @ 0x8228DDB0
