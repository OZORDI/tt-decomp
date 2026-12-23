/**
 * ph_level.hpp — rage::phLevelNew: the instances of the physics world, kept in
 * a loose octree. Private to src/physics.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ph_archetype.hpp"
#include "ph_bound_layout.hpp"
#include "ph_field_access.hpp"

namespace rage {
struct phCollider;
struct phInst;

const uint16_t kNoLevelIndex = 0xFFFF;    // also ends the lists of nodes and instances
const uint32_t kOutsideTree = 0x1FFF;     // node number of an instance outside the level

/** Cube of the octree. An instance lies in the smallest cube that contains its centre and is not smaller than it. */
struct phLevelNode {
    float    m_largestRadius;     // +0x00 — of the instances in this node and below it
    uint8_t  m_stateFlags;        // +0x04 — bit n: this node or one below has an instance of phLevelState n
    uint8_t  m_unk05;             // +0x05
    uint16_t m_children[8];       // +0x06 — by octant: bit 0 is +x, bit 1 +y, bit 2 +z
    uint16_t m_parent;            // +0x16
    uint8_t  m_childCount;        // +0x18
    uint8_t  m_instanceCount;     // +0x19
    uint16_t m_firstInstance;     // +0x1A — level index
    uint8_t  _pad1C[4];
    phVec4   m_centre;            // +0x20
    float    m_halfWidth;         // +0x30
    uint32_t m_smallCounts;       // +0x34 — 4 bits per octant: instances that would fit into a child
    uint8_t  _pad38[8];

    /** Radius up to which an instance fits into a child. */
    float ChildHalfWidth() const { return m_halfWidth * 0.5f; }

    bool Contains(const phVec4* point) const;                               // @ 0x822C4E30
    bool TouchesSegment(const phVec4* start, const phVec4* end) const;      // @ 0x822C4EB8
};
PH_CHECK_OFFSET(phLevelNode, m_parent, 0x16);
PH_CHECK_OFFSET(phLevelNode, m_centre, 0x20);
static_assert(sizeof(phLevelNode) == 0x40, "phLevelNode");

struct phLevelEntry {
    uint32_t m_pInstance;         // +0x00 — phInst
    uint16_t m_next;              // +0x04 — next instance of the node
    uint16_t m_location;          // +0x06 — node number, and the octant in the upper 3 bits

    uint32_t Node() const { return m_location & kOutsideTree; }
    uint32_t Octant() const { return m_location >> 13; }
    void SetNode(uint32_t node) { m_location = static_cast<uint16_t>((m_location & 0xE000) | node); }
    void SetOctant(uint32_t octant) { m_location = static_cast<uint16_t>((octant << 13) | Node()); }
};
static_assert(sizeof(phLevelEntry) == 0x08, "phLevelEntry");

enum phLevelShape : int32_t {
    PH_LEVEL_SPHERE = 0,
    PH_LEVEL_SEGMENT = 1,
    PH_LEVEL_CYLINDER = 2,        // upright and of any height
    PH_LEVEL_CAPSULE = 3,
    PH_LEVEL_POINT = 4,
};

/** Visits the instances near a shape: slot 28 gives the first and slot 29 the next. */
struct alignas(16) phLevelIterator {
    phVec4   m_start;             // +0x00 — or the centre
    union {
        phVec4 m_end;             // +0x10 — of a segment
        phVec4 m_direction;       // +0x10 — of a capsule, a unit vector
        float  m_radius;          // +0x10 — of a sphere or cylinder
    };
    float    m_length;            // +0x20 — of a capsule
    float    m_capsuleRadius;     // +0x24
    uint8_t  _pad28[8];
    int32_t  m_shape;             // +0x30 — phLevelShape; any other value accepts everything
    uint32_t m_typeFlags;         // +0x34 — accepted types
    uint32_t m_includeFlags;      // +0x38 — at least one must be included by the instance
    uint32_t m_stateFlags;        // +0x3C — bit n: visit instances of phLevelState n
    uint16_t m_levelIndex;        // +0x40 — current instance
    uint16_t m_nodes[15];         // +0x42 — path from the root
    uint8_t  m_octants[16];       // +0x60 — child taken at each level of the path
    int32_t  m_depth;             // +0x70 — -1 at the end

    bool AcceptsInstance(const phInst* instance) const;    // @ 0x822DE3D0

    void SetFilter(uint32_t typeFlags, uint32_t includeFlags, uint8_t stateFlags) {
        m_typeFlags = typeFlags;
        m_includeFlags = includeFlags;
        m_stateFlags = stateFlags;
    }
};
PH_CHECK_OFFSET(phLevelIterator, m_stateFlags, 0x3C);
PH_CHECK_OFFSET(phLevelIterator, m_depth, 0x70);

/** Result of the level's tests. The same memory as phSegmentHit, plus the instance. */
struct alignas(16) phLevelHit {
    uint32_t m_pInstance;         // +0x00 — 0 without a hit
    uint8_t  _pad04[12];
    phVec4   m_position;          // +0x10
    phVec4   m_normal;            // +0x20
    float    m_t;                 // +0x30 — 0 at the segment's start, 1 at its end
    float    m_depth;             // +0x34
    uint32_t m_material;          // +0x38
    int32_t  m_unk3C;             // +0x3C
    uint16_t m_element;           // +0x40
    uint16_t m_elementKind;       // +0x42
    uint8_t  m_unk44;             // +0x44
    uint8_t  m_unk45;             // +0x45
    uint16_t m_part;              // +0x46 — of a composite bound
    uint8_t  m_unk48[8];
};
PH_CHECK_OFFSET(phLevelHit, m_t, 0x30);
PH_CHECK_OFFSET(phLevelHit, m_part, 0x46);
static_assert(sizeof(phLevelHit) == 0x50, "phLevelHit");

// ── rage::phLevelNew  [vtable @ 0x82059894, base class phLevelBase @ 0x82059F24] ──
struct phLevelNew {
    uint32_t m_pVtable;             // +0x00
    uint8_t  _pad04[9];
    uint8_t  m_isFrozen;            // +0x0D — between slots 17 and 18
    uint16_t m_maxInstances;        // +0x0E
    uint16_t m_maxActive;           // +0x10
    uint16_t m_instanceCount;       // +0x12 — used entries of m_pFreeIndices
    uint16_t m_fixedCount;          // +0x14
    uint16_t m_inactiveCount;       // +0x16
    uint16_t m_activeCount;         // +0x18
    uint8_t  _pad1A[2];
    uint32_t m_pStates;             // +0x1C — uint8_t[], phLevelState in the low 3 bits
    uint16_t m_frozenActiveCount;   // +0x20
    uint8_t  _pad22[2];
    int32_t  m_nextActive;          // +0x24 — position of slots 15 and 16
    uint8_t  m_keepNodes;           // +0x28 — do not split or merge nodes
    uint8_t  _pad29[7];
    phVec4   m_min;                 // +0x30
    phVec4   m_max;                 // +0x40
    float    m_halfWidth;           // +0x50 — of the root
    int32_t  m_splitCount;          // +0x54 — small instances in an octant that make it a node
    int32_t  m_mergeCount;          // +0x58 — a leaf with no more instances is merged into its parent
    uint32_t m_pEntries;            // +0x5C — phLevelEntry[]
    uint32_t m_pFreeIndices;        // +0x60 — uint16_t[]
    uint32_t m_pActiveColliders;    // +0x64 — phCollider*[], in the order of m_pActiveIndices
    uint32_t m_pActiveIndices;      // +0x68 — uint16_t[], ascending
    uint16_t m_maxNodes;            // +0x6C
    uint16_t m_nodeCount;           // +0x6E — used entries of m_pFreeNodes
    uint32_t m_pNodes;              // +0x70 — phLevelNode[], the first is the root
    uint32_t m_pFreeNodes;          // +0x74 — uint16_t[]

    uint8_t* States() const { return phGuestPtr<uint8_t>(m_pStates); }
    uint32_t State(uint32_t levelIndex) const { return States()[levelIndex] & 7; }
    phLevelEntry* Entry(uint32_t levelIndex) const { return &phGuestPtr<phLevelEntry>(m_pEntries)[levelIndex]; }
    phLevelNode* Node(uint32_t node) const { return &phGuestPtr<phLevelNode>(m_pNodes)[node]; }

    // Virtual functions
    void*    ScalarDestructor(uint32_t flags);                            // [0]  @ 0x822DE2E0
    void     Init();                                                      // [2]  @ 0x822C50D8
    void     Shutdown();                                                  // [3]  @ 0x822C5390
    phCollider* GetCollider(uint32_t levelIndex) const;                   // [4]  @ 0x822C5638
    uint32_t AddActive(phInst* instance, phCollider* collider);           // [5]  @ 0x822C5528
    uint32_t AddFixed(phInst* instance);                                  // [6]  @ 0x822C5698
    uint32_t AddInactive(phInst* instance);                               // [7]  @ 0x822C5798
    void     RemoveAt(uint32_t levelIndex);                               // [8]  @ 0x822C58B0
    void     Remove(phInst* instance);                                    // [9]  @ 0x822C5898
    void     RemoveAll();                                                 // [10] @ 0x822C4D78
    void     UpdateLocation(uint32_t levelIndex);                         // [11] @ 0x822C5998
    bool     HasRoomForActive(uint32_t count) const;                      // [12] @ 0x822C4E08
    void     SetKeepNodes(bool keepNodes);                                // [13] @ 0x822C60B0
    phInst*  GetInstance(uint32_t levelIndex) const;                      // [14] @ 0x822C4D68
    uint32_t FirstActive();                                               // [15] @ 0x822C61B8
    uint32_t NextActive();                                                // [16] @ 0x822C61D0
    void     Freeze();                                                    // [17] @ 0x822DE3B8
    void     Unfreeze();                                                  // [18] @ 0x822C6208
    bool     Activate(uint32_t levelIndex, phCollider* collider);         // [19] @ 0x822C60B8
    bool     Deactivate(uint32_t levelIndex);                             // [20] @ 0x822C6138
    // The tests skip `ignored`. `hit` may be null.
    bool     TestPoint(const phVec4* point, phLevelHit* hit, const phInst* ignored, uint32_t typeFlags,
                       uint32_t includeFlags, uint8_t stateFlags);        // [21] @ 0x822C85F0
    bool     TestSegment(const phSegment* segment, phLevelHit* hit, const phInst* ignored, uint32_t typeFlags,
                         uint32_t includeFlags, uint8_t stateFlags);      // [22] @ 0x822C76E8
    int      TestSegmentBothWays(const phSegment* segment, phLevelHit* enter, phLevelHit* exit, const phInst* ignored,
                                 uint32_t typeFlags, uint32_t includeFlags, uint8_t stateFlags);  // [23] @ 0x822C7A38
    bool     TestSegments(int count, const uint32_t* segments, const phVec4* centre, float radius, const phMat44* box,
                          uint32_t* hits, const phInst* ignored, uint32_t typeFlags, uint32_t includeFlags,
                          uint8_t stateFlags);                            // [24] @ 0x822C7E78
    bool     TestSphere(const phVec4* centre, float radius, phLevelHit* hit, const phInst* ignored, uint32_t typeFlags,
                        uint32_t includeFlags, uint8_t stateFlags);       // [25] @ 0x822C8880
    bool     TestCapsule(const phVec4* start, const phVec4* end, float radius, phLevelHit* hit, const phInst* ignored,
                         uint32_t typeFlags, uint32_t includeFlags, uint8_t stateFlags, uint8_t boundFlag);  // [26] @ 0x822C5030
    bool     TestInstance(phInst* instance, phLevelHit* hit, const phInst* ignored, uint32_t typeFlags,
                          uint32_t includeFlags, uint8_t stateFlags);     // [27] @ 0x822C8B50
    uint16_t FirstNear(phLevelIterator* iterator);                        // [28] @ 0x822C72D0
    uint16_t NextNear(phLevelIterator* iterator);                         // [29] @ 0x822C7350

    void SetExtents(const phVec4* min, const phVec4* max);                // @ 0x822C5430
    void InitStates();                                                    // @ 0x822DE328
    void UpdateRadius(uint32_t levelIndex, float previousRadius);         // @ 0x822C5D78

    // Octree
    void     InsertIntoTree(uint16_t levelIndex, float radius, const phVec4* centre);       // @ 0x822C6218
    void     RemoveFromTree(uint16_t levelIndex, float radius);                             // @ 0x822C62F8
    uint32_t FindParentAround(uint32_t node, const phVec4* centre, float radius, uint32_t stateFlag);  // @ 0x822C63A0
    uint32_t FindSmallestChild(uint32_t node, const phVec4* centre, float radius, uint32_t stateFlag,
                               int32_t* octant);                          // @ 0x822C6508
    void     UpdateParents(uint32_t node, float radius, uint32_t stateFlag);                // @ 0x822C6690
    void     ChangeState(uint32_t node, uint32_t oldFlag, uint32_t newFlag);                // @ 0x822C67B8
    void     Unlink(uint32_t node, uint32_t levelIndex);                  // @ 0x822C6858
    float    LargestRadiusIn(uint32_t node) const;                        // @ 0x822C68C0
    bool     UpdateStateFlag(uint32_t node, uint32_t stateFlag);          // @ 0x822C6918
    uint32_t Split(uint32_t node, uint32_t octant);                       // @ 0x822C69C0
    void     MergeIntoParent(uint32_t node);                              // @ 0x822C6CD0
    void     AddToActive(uint32_t levelIndex, phCollider* collider);      // @ 0x822C6E48
    void     RemoveFromActive(uint32_t levelIndex);                       // @ 0x822C6EE0

    // Iteration; each returns kNoLevelIndex at the end
    uint16_t FirstNode(phLevelIterator* iterator) const;                  // @ 0x822C6F60
    uint16_t NextNode(phLevelIterator* iterator) const;                   // @ 0x822C7008
    uint16_t NextInstance(const phLevelIterator* iterator);               // @ 0x822C7158
    uint16_t FirstInstance(phLevelIterator* iterator, uint32_t node);     // @ 0x822C7220

    bool FindDeepestCapsuleHit(const phVec4* start, const phVec4* direction, float length, float radius,
                               phLevelHit* hit, const phInst* ignored, uint32_t typeFlags, uint32_t includeFlags,
                               uint8_t stateFlags, uint8_t boundFlag);    // @ 0x822C82B8
};
PH_CHECK_OFFSET(phLevelNew, m_isFrozen, 0x0D);
PH_CHECK_OFFSET(phLevelNew, m_pStates, 0x1C);
PH_CHECK_OFFSET(phLevelNew, m_keepNodes, 0x28);
PH_CHECK_OFFSET(phLevelNew, m_halfWidth, 0x50);
PH_CHECK_OFFSET(phLevelNew, m_pNodes, 0x70);

// ── Shared by the level's files ──────────────────────────────────────────────

inline const phArchetype* phLevel_GetArchetype(const phInst* instance) {
    return phGuestPtr<const phArchetype>(FieldAt<uint32_t>(instance, 0x04));
}
inline phBoundLayout* phLevel_GetBound(const phInst* instance) {
    return phGuestPtr<phBoundLayout>(phLevel_GetArchetype(instance)->m_pBound);
}
inline const phMat44* phLevel_GetMatrix(const phInst* instance) {
    return &FieldAt<phMat44>(instance, 0x10);
}
/** World position of the bound's centroid. */
inline phVec4 phLevel_GetCentre(const phInst* instance) {
    const phVec4& offset = phLevel_GetBound(instance)->m_centroidOffset;
    phVec4 centre = phTransformPoint(*phLevel_GetMatrix(instance), offset);
    centre.w = offset.x;  // not used
    return centre;
}

/** True if instances of `node` can be near the shape. */
bool phLevelIterator_AcceptsNode(const phLevelNode* node, const phLevelIterator* iterator);  // @ 0x822C73E8

/** True if the segment from `start` to `end` touches the box around the origin. */
bool phBox_TouchesSegment(const phVec4* start, const phVec4* end, const phVec4* halfSize);  // @ 0x8223E648

} // namespace rage
