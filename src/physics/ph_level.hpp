/**
 * ph_level.hpp — rage::phLevelNew: the instances of the physics world, kept in
 * a loose octree. Private to src/physics.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ph_archetype.hpp"
#include "ph_inst.hpp"
#include "ph_bound_layout.hpp"
#include "ph_field_access.hpp"

namespace rage { struct phLevelNew; }
extern rage::phLevelNew* g_pPhLevel;  // @ 0x826065E4  the current level, a phLevelNew

namespace rage {
struct phCollider;
struct phInst;  // ph_inst.hpp

const uint16_t kNoLevelIndex = 0xFFFF;    // also ends the lists of nodes and instances
const uint32_t kOutsideTree = 0x1FFF;     // node number of an instance outside the level

/** Cube of the octree. An instance lies in the smallest cube that contains its center and is not smaller than it. */
struct phLevelNode {
    float    m_largestRadius;     // +0x00 — of the instances in this node and below it
    uint8_t  m_stateFlags;        // +0x04 — bit n: this node or one below has an instance of phLevelState n
    uint8_t  m_reservedAfterStateFlags;  // +0x05 — only cleared, purpose unknown
    uint16_t m_children[8];       // +0x06 — by octant: bit 0 is +x, bit 1 +y, bit 2 +z
    uint16_t m_parent;            // +0x16
    uint8_t  m_childCount;        // +0x18
    uint8_t  m_instanceCount;     // +0x19
    uint16_t m_firstInstance;     // +0x1A — level index
    uint8_t  m_paddingAfterFirstInstance[4];
    phVec4   m_center;            // +0x20
    float    m_halfWidth;         // +0x30
    uint32_t m_smallCounts;       // +0x34 — 4 bits per octant: instances that would fit into a child
    uint8_t  m_paddingAfterSmallCounts[8];

    /** Radius up to which an instance fits into a child. */
    float ChildHalfWidth() const { return m_halfWidth * 0.5f; }

    bool Contains(const phVec4* point) const;                               // @ 0x822C4E30
    bool TouchesSegment(const phVec4* start, const phVec4* end) const;      // @ 0x822C4EB8
};
PH_CHECK_OFFSET(phLevelNode, m_parent, 0x16);
PH_CHECK_OFFSET(phLevelNode, m_center, 0x20);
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
    phVec4   m_start;             // +0x00 — or the center
    union {
        phVec4 m_end;             // +0x10 — of a segment
        phVec4 m_direction;       // +0x10 — of a capsule, a unit vector
        float  m_radius;          // +0x10 — of a sphere or cylinder
    };
    float    m_length;            // +0x20 — of a capsule
    float    m_capsuleRadius;     // +0x24
    uint8_t  m_paddingAfterCapsuleRadius[8];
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

// ── rage::phLevelBase  [vtable @ 0x82059F24] ────────────────────────────────
/** The numbers and states of the instances of a physics level. How the instances are stored is up to the derived class. */
struct phLevelBase {
    virtual ~phLevelBase() = default;                                     // [0] @ 0x822DE2E0, also of phLevelNew
    virtual void Reset() {}                                               // [1] @ 0x8240E6D0, shared code
    virtual void Init() = 0;                                              // [2]
    virtual void Shutdown() = 0;                                          // [3]
    virtual phCollider* GetCollider(uint32_t levelIndex) const = 0;       // [4]
    virtual uint32_t AddActive(phInst* instance, phCollider* collider, uint32_t unused) = 0;  // [5]
    virtual uint32_t AddFixed(phInst* instance) = 0;                      // [6]
    virtual uint32_t AddInactive(phInst* instance) = 0;                   // [7]
    virtual void RemoveAt(uint32_t levelIndex) = 0;                       // [8]
    virtual void Remove(phInst* instance) = 0;                            // [9]
    virtual void RemoveAll() = 0;                                         // [10]
    virtual void UpdateLocation(uint32_t levelIndex) = 0;                 // [11]
    virtual bool HasRoomForActive(uint32_t count) const = 0;              // [12]
    virtual void SetKeepNodes(bool keepNodes) = 0;                        // [13]
    virtual phInst* GetInstance(uint32_t levelIndex) const = 0;           // [14]
    virtual uint32_t FirstActive() = 0;                                   // [15]
    virtual uint32_t NextActive() = 0;                                    // [16]
    virtual void Freeze();                                                // [17] @ 0x822DE3B8
    virtual void Unfreeze() = 0;                                          // [18]
    virtual bool Activate(uint32_t levelIndex, phCollider* collider, uint32_t unused) = 0;  // [19]
    virtual bool Deactivate(uint32_t levelIndex) = 0;                     // [20]
    // The tests skip `ignored`. `hit` may be null.
    virtual bool TestPoint(const phVec4* point, phSegmentHit* hit, const phInst* ignored, uint32_t typeFlags,
                           uint32_t includeFlags, uint8_t stateFlags) = 0;  // [21]
    virtual bool TestSegment(const phSegment* segment, phSegmentHit* hit, const phInst* ignored,
                             uint32_t typeFlags, uint32_t includeFlags, uint8_t stateFlags) = 0;  // [22]
    virtual int TestSegmentBothWays(const phSegment* segment, phSegmentHit* enter, phSegmentHit* exit,
                                    const phInst* ignored, uint32_t typeFlags, uint32_t includeFlags,
                                    uint8_t stateFlags) = 0;              // [23]
    virtual bool TestSegments(int count, const uint32_t* segments, const phVec4* center, float radius,
                              const phMat44* box, uint32_t* hits, const phInst* ignored, uint32_t typeFlags,
                              uint32_t includeFlags, uint8_t stateFlags) = 0;  // [24]
    virtual bool TestSphere(const phVec4* center, float radius, phSegmentHit* hit, const phInst* ignored,
                            uint32_t typeFlags, uint32_t includeFlags, uint8_t stateFlags) = 0;  // [25]
    virtual bool TestCapsule(const phVec4& start, const phVec4& end, float radius, phSegmentHit* hit,
                             const phInst* ignored, uint32_t typeFlags, uint32_t includeFlags,
                             uint8_t stateFlags, uint8_t boundFlag) = 0;  // [26]
    virtual bool TestInstance(phInst* instance, phSegmentHit* hit, const phInst* ignored, uint32_t typeFlags,
                              uint32_t includeFlags, uint8_t stateFlags) = 0;  // [27]
    virtual uint16_t FirstNear(phLevelIterator* iterator) = 0;            // [28]
    virtual uint16_t NextNear(phLevelIterator* iterator) = 0;             // [29]
    virtual void OnReservedAfterNextNear() = 0;                           // [30] never called, purpose unknown

    void InitStates();  // @ 0x822DE328

    uint8_t* States() const { return phGuestPtr<uint8_t>(m_pStates); }
    uint32_t State(uint32_t levelIndex) const { return States()[levelIndex] & 7; }

    int32_t  m_sphereTests = 0;      // +0x04 — phDemoWorld::Simulate prints both
    int32_t  m_sphereHits = 0;       // +0x08
    uint8_t  m_reservedAfterSphereHits = 0;  // +0x0C — only cleared, purpose unknown
    uint8_t  m_isFrozen = 0;         // +0x0D — between slots 17 and 18
    uint16_t m_maxInstances = 0;     // +0x0E
    uint16_t m_maxActive = 0;        // +0x10
    uint16_t m_instanceCount = 0;    // +0x12 — used entries of phLevelNew::m_pFreeIndices
    uint16_t m_fixedCount = 0;       // +0x14
    uint16_t m_inactiveCount = 0;    // +0x16
    uint16_t m_activeCount = 0;      // +0x18
    uint32_t m_pStates = 0;          // +0x1C — uint8_t[], phLevelState in the low 3 bits
    uint16_t m_frozenActiveCount;    // +0x20
};

// ── rage::phLevelNew  [vtable @ 0x82059894] ─────────────────────────────────
struct alignas(16) phLevelNew : phLevelBase {
    void Init() override;                                                 // [2] @ 0x822C50D8
    void Shutdown() override;                                             // [3] @ 0x822C5390
    phCollider* GetCollider(uint32_t levelIndex) const override;          // [4] @ 0x822C5638
    uint32_t AddActive(phInst* instance, phCollider* collider, uint32_t unused) override;  // [5] @ 0x822C5528
    uint32_t AddFixed(phInst* instance) override;                         // [6] @ 0x822C5698
    uint32_t AddInactive(phInst* instance) override;                      // [7] @ 0x822C5798
    void RemoveAt(uint32_t levelIndex) override;                          // [8] @ 0x822C58B0
    void Remove(phInst* instance) override;                               // [9] @ 0x822C5898
    void RemoveAll() override;                                            // [10] @ 0x822C4D78
    void UpdateLocation(uint32_t levelIndex) override;                    // [11] @ 0x822C5998
    bool HasRoomForActive(uint32_t count) const override;                 // [12] @ 0x822C4E08
    void SetKeepNodes(bool keepNodes) override;                           // [13] @ 0x822C60B0
    phInst* GetInstance(uint32_t levelIndex) const override;              // [14] @ 0x822C4D68
    uint32_t FirstActive() override;                                      // [15] @ 0x822C61B8
    uint32_t NextActive() override;                                       // [16] @ 0x822C61D0
    void Unfreeze() override;                                             // [18] @ 0x822C6208
    bool Activate(uint32_t levelIndex, phCollider* collider, uint32_t unused) override;  // [19] @ 0x822C60B8
    bool Deactivate(uint32_t levelIndex) override;                        // [20] @ 0x822C6138
    bool TestPoint(const phVec4* point, phSegmentHit* hit, const phInst* ignored, uint32_t typeFlags,
                   uint32_t includeFlags, uint8_t stateFlags) override;   // [21] @ 0x822C85F0
    bool TestSegment(const phSegment* segment, phSegmentHit* hit, const phInst* ignored, uint32_t typeFlags,
                     uint32_t includeFlags, uint8_t stateFlags) override; // [22] @ 0x822C76E8
    int TestSegmentBothWays(const phSegment* segment, phSegmentHit* enter, phSegmentHit* exit,
                            const phInst* ignored, uint32_t typeFlags, uint32_t includeFlags,
                            uint8_t stateFlags) override;                 // [23] @ 0x822C7A38
    bool TestSegments(int count, const uint32_t* segments, const phVec4* center, float radius,
                      const phMat44* box, uint32_t* hits, const phInst* ignored, uint32_t typeFlags,
                      uint32_t includeFlags, uint8_t stateFlags) override;  // [24] @ 0x822C7E78
    bool TestSphere(const phVec4* center, float radius, phSegmentHit* hit, const phInst* ignored,
                    uint32_t typeFlags, uint32_t includeFlags, uint8_t stateFlags) override;  // [25] @ 0x822C8880
    bool TestCapsule(const phVec4& start, const phVec4& end, float radius, phSegmentHit* hit,
                     const phInst* ignored, uint32_t typeFlags, uint32_t includeFlags, uint8_t stateFlags,
                     uint8_t boundFlag) override;                         // [26] @ 0x822C5030
    bool TestInstance(phInst* instance, phSegmentHit* hit, const phInst* ignored, uint32_t typeFlags,
                      uint32_t includeFlags, uint8_t stateFlags) override;  // [27] @ 0x822C8B50
    uint16_t FirstNear(phLevelIterator* iterator) override;               // [28] @ 0x822C72D0
    uint16_t NextNear(phLevelIterator* iterator) override;                // [29] @ 0x822C7350
    void OnReservedAfterNextNear() override {}                            // [30] @ 0x8240E6D0, shared code

    phLevelEntry* Entry(uint32_t levelIndex) const { return &phGuestPtr<phLevelEntry>(m_pEntries)[levelIndex]; }
    phLevelNode* Node(uint32_t node) const { return &phGuestPtr<phLevelNode>(m_pNodes)[node]; }

    void SetExtents(const phVec4* min, const phVec4* max);                // @ 0x822C5430
    void UpdateRadius(uint32_t levelIndex, float previousRadius);         // @ 0x822C5D78

    // Octree
    void     InsertIntoTree(uint16_t levelIndex, float radius, const phVec4* center);       // @ 0x822C6218
    void     RemoveFromTree(uint16_t levelIndex, float radius);                             // @ 0x822C62F8
    uint32_t FindParentAround(uint32_t node, const phVec4* center, float radius, uint32_t stateFlag);  // @ 0x822C63A0
    uint32_t FindSmallestChild(uint32_t node, const phVec4* center, float radius, uint32_t stateFlag,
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

    bool FindDeepestCapsuleHit(const phVec4& start, const phVec4& direction, float length, float radius,
                               phSegmentHit* hit, const phInst* ignored, uint32_t typeFlags, uint32_t includeFlags,
                               uint8_t stateFlags, uint8_t boundFlag);    // @ 0x822C82B8

    int32_t  m_nextActive;            // +0x24 — position of slots 15 and 16
    uint8_t  m_keepNodes = 0;         // +0x28 — do not split or merge nodes
    uint8_t  m_paddingAfterKeepNodes[7];
    phVec4   m_min = {};              // +0x30
    phVec4   m_max = {};              // +0x40
    float    m_halfWidth = 0.0f;      // +0x50 — of the root
    int32_t  m_splitCount = 5;        // +0x54 — small instances in an octant that make it a node
    int32_t  m_mergeCount = 4;        // +0x58 — a leaf with no more instances is merged into its parent
    uint32_t m_pEntries = 0;          // +0x5C — phLevelEntry[]
    uint32_t m_pFreeIndices = 0;      // +0x60 — uint16_t[]
    uint32_t m_pActiveColliders = 0;  // +0x64 — phCollider*[], in the order of m_pActiveIndices
    uint32_t m_pActiveIndices = 0;    // +0x68 — uint16_t[], ascending
    uint16_t m_maxNodes = 0;          // +0x6C
    uint16_t m_nodeCount = 0;         // +0x6E — used entries of m_pFreeNodes
    uint32_t m_pNodes = 0;            // +0x70 — phLevelNode[], the first is the root
    uint32_t m_pFreeNodes = 0;        // +0x74 — uint16_t[]
};
PH_CHECK_OFFSET32(phLevelBase, m_isFrozen, 0x0D);
PH_CHECK_OFFSET32(phLevelBase, m_pStates, 0x1C);
PH_CHECK_OFFSET32(phLevelNew, m_nextActive, 0x24);
PH_CHECK_OFFSET32(phLevelNew, m_keepNodes, 0x28);
PH_CHECK_OFFSET32(phLevelNew, m_halfWidth, 0x50);
PH_CHECK_OFFSET32(phLevelNew, m_pNodes, 0x70);
static_assert(sizeof(void*) != 4 || sizeof(phLevelNew) == 0x80, "phLevelNew");

inline phLevelNew* phLevel_Current() {
    return g_pPhLevel;
}

// ── Shared by the level's files ──────────────────────────────────────────────

inline const phArchetype* phLevel_GetArchetype(const phInst* instance) {
    return instance->Archetype();
}
inline phBound* phLevel_GetBound(const phInst* instance) {
    return instance->Bound();
}
inline const phMat44* phLevel_GetMatrix(const phInst* instance) {
    return &instance->m_matrix;
}
/** World position of the bound's centroid. */
inline phVec4 phLevel_GetCenter(const phInst* instance) {
    const phVec4& offset = phLevel_GetBound(instance)->m_centroidOffset;
    phVec4 center = phTransformPoint(*phLevel_GetMatrix(instance), offset);
    center.w = offset.x;  // not used
    return center;
}

/** True if instances of `node` can be near the shape. */
bool phLevelIterator_AcceptsNode(const phLevelNode* node, const phLevelIterator* iterator);  // @ 0x822C73E8

/** True if the segment from `start` to `end` touches the box around the origin. */
bool phBox_TouchesSegment(const phVec4* start, const phVec4* end, const phVec4* halfSize);  // @ 0x8223E648

} // namespace rage
