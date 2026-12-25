/**
 * pong_creature_inst.hpp - pongCreatureInst, the physics instance of a creature
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "creature_internal.hpp"
#include "physics/frag_cache.hpp"
#include "rage/data/resource_map.hpp"

struct AnimSkeleton;
namespace rage {
struct fragType;
}
using rage::fragType;

/** pongCreatureInst [vtable @ 0x82027DAC] */
struct pongCreatureInst : rage::fragInst {
    /** For an instance in a resource. @ 0x820C9090 */
    explicit pongCreatureInst(const rage::ResourceMap& map);
    ~pongCreatureInst() override;                                                    // [0]  @ 0x820C8EE0
    phMat44* GetLastMatrix() override { return &m_lastMatrix; }                      // [2]  @ 0x820C8ED8
    void SetLastMatrix(const phMat44* matrix) override { m_lastMatrix = *matrix; }   // [3]  @ 0x820C8E98
    bool CanBreak(bool /*isHit*/) const override { return false; }                   // [8]  shared
    /** A creature never gets a collider: null. */
    rage::phInst* PrepareForActivation(uint32_t* outCollider, const rage::phImpactList* impacts,
                                       const rage::phImpact* impact,
                                       const rage::phContact* contacts) override;    // [30] @ 0x820C8F80
    void Activate(rage::phSimulator* /*simulator*/) override {}                      // [40] shared
    bool NeedsCacheEntry() const override { return true; }                           // [44] shared

    /** Type of the instance, see m_pTypeStub. */
    const fragType* GetFragType() const;
    float*       Matrix() { return &m_matrix.row[0].x; }
    const float* Position() const { return &m_matrix.row[3].x; }

    pongCreature*   m_creature;       // +0xD0
    uint8_t         m_paddingAfterCreature[0x0C];  // +0xD4
    phMat44         m_lastMatrix;     // +0xE0
    uint8_t         m_isVisible;      // +0x120  the creature only finishes its update when this is set
    phBoundTaperedCapsule* m_bounds;  // +0x124  array from new[]
    uint16_t        m_boundCount;     // +0x128
    uint16_t        m_boundCapacity;  // +0x12A  array capacity
    uint8_t         m_paddingAfterBounds[4];  // +0x12C
};
PH_CHECK_OFFSET32(pongCreatureInst, m_creature, 0xD0);
PH_CHECK_OFFSET32(pongCreatureInst, m_bounds, 0x124);
static_assert(sizeof(void*) != 4 || sizeof(pongCreatureInst) == 0x130, "pongCreatureInst");

/** Doubly linked list whose links are inside the nodes. */
struct FragNode {
    uint8_t   m_skippedBeforeLinks[0x1C0];  // +0x000  not described here
    FragNode* m_prev;           // +0x1C0
    FragNode* m_next;           // +0x1C4
};

struct FragList {
    FragNode* m_head;   // +0x00
    FragNode* m_tail;   // +0x04
    int32_t   m_count;  // +0x08

    void PushFront(FragNode* node);                    // @ 0x821267E8
};

/** Removes the first match from a pointer array and closes the gap. @ 0x822C9420 */
void Array_RemoveItem(uint32_t* array, const void* element, int32_t* count);

/** True while a network session object exists. @ 0x8211C9C8 */
bool fragTuning_IsSet();

/** Reads one bone matrix, calculating it if the skeleton keeps none. @ 0x821183B0 */
void AnimSkeleton_GetBoneMatrixByIndex(const AnimSkeleton* skeleton, int boneIndex, float* matrix);
