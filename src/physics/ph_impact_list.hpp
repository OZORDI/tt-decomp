/**
 * ph_impact_list.hpp — guest layout of the contact list filled by the bound
 * pair tests (slots 27 to 31). Private to src/physics.
 *
 * phImpactList in ph_world.hpp and pongImpactList in the ball code describe
 * the same memory; this version names what the bound code uses.
 */
#pragma once

#include "ph_bound_layout.hpp"

/** How phImpactList_AddCulled thins out the impacts of a pair. */
enum phImpactCull : int {
    PH_CULL_NONE = 0,
    PH_CULL_ALL = 1,
    PH_CULL_SAME_SIDE = 2,  // only impacts on the same side of a plane
};

/** What touches what, seen from object A. @ 0x820290AC gives the reversed value. */
enum phImpactKind : uint32_t {
    PH_IMPACT_GENERAL = 0,
    PH_IMPACT_FACE_ON_B = 1,  // a vertex of A
    PH_IMPACT_FACE_ON_A = 2,  // a vertex of B
    PH_IMPACT_EDGES = 3,
};

struct phImpactLayout {
    uint32_t m_kind;           // +0x00  phImpactKind
    int32_t  m_element[2];     // +0x04  polygon, edge or material part of A and B
    int32_t  m_part[2];        // +0x0C  composite part of A and B
    uint8_t  m_paddingAfterPart[12];  // +0x14
    phVec4   m_position[2];    // +0x20  contact point on A and on B
    phVec4   m_normal;         // +0x40
    float    m_depth;          // +0x50
    float    m_friction;       // +0x54
    float    m_restitution;    // +0x58
    uint8_t  m_isContact;      // +0x5C
    phVec4   m_impulse;        // +0x60
    phVec4   m_push[2];        // +0x70
    phVec4   m_relativeVelocity;  // +0x90
    uint32_t m_pInstance[2];   // +0xA0
    uint32_t m_paddingAfterInstance[2];  // +0xA8
};
PH_CHECK_OFFSET(phImpactLayout, m_position, 0x20);
PH_CHECK_OFFSET(phImpactLayout, m_impulse, 0x60);
PH_CHECK_OFFSET(phImpactLayout, m_pInstance, 0xA0);
static_assert(sizeof(phImpactLayout) == 0xB0, "phImpactLayout");

const int kMaxImpacts = 96;

struct phImpactListLayout {
    int32_t  m_count;               // +0x0000
    int32_t  m_firstOfPair;         // +0x0004  new impacts are compared with the ones from here on
    uint8_t  m_withPaths;           // +0x0008  the bounds are tested along their way through the step
    uint8_t  m_paddingAfterWithPaths[7];
    phImpactLayout m_impacts[kMaxImpacts];  // +0x0010
    uint32_t m_pMatrix[2];          // +0x4210  phMat44 of A and B
    uint32_t m_paddingAfterMatrix[2];  // +0x4218
    phMat44  m_lastMatrix[2];       // +0x4220  at the start of the step
    uint32_t m_pBound[2];           // +0x42A0
    uint32_t m_pCollider[2];        // +0x42A8
    uint32_t m_pInstance[2];        // +0x42B0
};
PH_CHECK_OFFSET(phImpactListLayout, m_pMatrix, 0x4210);
PH_CHECK_OFFSET(phImpactListLayout, m_pBound, 0x42A0);
static_assert(sizeof(phImpactListLayout) == 0x42B8, "phImpactListLayout");

namespace rage {
phBound* phImpactList_GetBound(const phImpactListLayout* impacts, bool first);  // @ 0x822AFFB8
}

extern const phVec4 g_phZeroVector;  // @ 0x82606740

void phImpact_Set(phImpactLayout* impact, uint32_t kind, int32_t elementA, int32_t elementB, float depth,
                  const phVec4* positionA, const phVec4* positionB, const phVec4* normal, uint8_t isContact);  // @ 0x82411168
void phImpact_Reverse(phImpactLayout* impact);                                            // @ 0x82411218
void phImpact_ToWorld(phImpactLayout* impact, const phMat44* matrix);                    // @ 0x824112E0
void phImpact_Copy(phImpactLayout* impact, const phImpactLayout* source);                 // @ 0x82294AB8

void phImpactList_Constructor(phImpactListLayout* list);                                  // @ 0x822943E8
uint32_t phImpactList_GetCollider(const phImpactListLayout* list, uint32_t instance);     // @ 0x822944B8
void phImpactList_SwapObjects(phImpactListLayout* list);                                  // @ 0x82294548
bool phImpactList_SortByBoundType(phImpactListLayout* list);                              // @ 0x82294600
void phImpactList_Reverse(phImpactListLayout* list, int firstImpact);                     // @ 0x82294650
bool phImpactList_Add(phImpactListLayout* list, const phVec4* positionA, const phVec4* positionB, const phVec4* normal,
                      float depth, uint32_t kind, int32_t elementA, int32_t elementB, const phVec4* impulse,
                      uint8_t isContact);                                                 // @ 0x822946B8
bool phImpactList_IsFull(const phImpactListLayout* list);                                 // @ 0x82294790
bool phImpactList_AddCulled(phImpactListLayout* list, int partA, int cull, const phVec4* positionA,
                            const phVec4* positionB, const phVec4* normal, float depth, uint32_t kind, int32_t elementA,
                            int32_t elementB, uint8_t toWorld, const phVec4* planePoint,
                            const phVec4* planeNormal);                                   // @ 0x822947B0
void phImpactList_CullBackFacing(phImpactListLayout* list, const phVec4* direction);      // @ 0x82295170
void phImpactList_RelativeTravel(const phMat44* matrix, const phMat44* lastMatrix, const phVec4* otherLastPosition,
                                 const phVec4* separation, phVec4* outTravel);            // @ 0x822953D0
void phSegmentHit_ToWorld(phSegmentHit* hit, const phMat44* matrix);                      // @ 0x8228DDB0
