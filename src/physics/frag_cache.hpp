/**
 * frag_cache.hpp — what breakable objects (rage::fragInst) need while they are
 * in motion: an own archetype and bound, joints, damage per child.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * There is a fixed number of entries. An instance that needs one gets a free
 * entry or takes over that of an instance that is not in view.
 *
 * The image has no names for these classes; those here are inferred.
 */
#pragma once

#include "frag_heap.hpp"
#include "ph_archetype.hpp"
#include "ph_inst.hpp"
#include "ph_bound_layout.hpp"
#include "rage/data/bit_set.hpp"

namespace rage {

struct fragCacheEntry;
struct fragSkeletonLayout;
struct fragState;
struct fragTypeGroupLayout;
struct fragTypeLayout;
struct phImpact;
struct phImpactList;
struct phImpulseReport;
struct phSimulator;

/** A hit, as fragInst sees it. */
struct fragCollision {
    phVec4   m_position;      // +0x00
    phVec4   m_normal;        // +0x10  towards this instance
    phVec4   m_velocity;      // +0x20  along the normal, relative to the other instance
    float    m_speed;         // +0x30
    float    m_damage;        // +0x34
    int32_t  m_part;          // +0x38
    int32_t  m_element;       // +0x3C
    uint32_t m_pOtherInst;    // +0x40  phInst; may be null
    int32_t  m_otherPart;     // +0x44
    int32_t  m_otherElement;  // +0x48
};

/** A group that would break off, 0xFF for the whole object, and scratch memory. */
struct fragBreak {
    uint8_t m_group;            // +0x00
    uint8_t m_paddingAfterGroup[3];         // +0x01
    float   m_groupForces[63];  // +0x04  the callers have 0x200 bytes, twice of this
};

/** rage::fragInst [vtable @ 0x82032D2C]: an instance of an object that can break. */
struct fragInst : phInstBreakable {
    enum Flags : uint32_t {
        kIsAdded               = 1 << 0,  // see Add
        kMovesFreely           = 1 << 1,  // else it stays in place until a hit is hard enough
        kRemovedWithCacheEntry = 1 << 2,
    };

    uint32_t m_flags;         // +0x50
    uint32_t m_pCacheEntry;   // +0x54
    fragListLinks m_links;    // +0x58  in the list of the type's holder
    float    m_damageHealth;  // +0x60  without a cache entry; not above 0 when damaged
    uint8_t  m_paddingAfterDamageHealth[0x0C];   // +0x64
    phVec4   m_viewCenter;    // +0x70  sphere that is compared with the view
    float    m_viewRadius;    // +0x80
    uint8_t  m_paddingAfterViewRadius[0x0C];   // +0x84
    uint32_t m_pType;         // +0x90  fragType
    uint32_t m_pTypeStub;     // +0x94  if set, the type at its +0x18 counts instead
    uint32_t m_cacheKey;      // +0x98  of the instance in fragCache::m_pMap
    uint8_t  m_paddingAfterCacheKey[4];      // +0x9C
    uint32_t m_packedEulers;  // +0xA0  at the start, see fragPackEulers
    uint8_t  m_paddingAfterPackedEulers[0x0C];   // +0xA4
    phVec4   m_startPosition; // +0xB0
    uint32_t m_userData;       // +0xC0  what the manager returned for the instance
    uint8_t  m_paddingAfterUserData[0x0C];   // +0xC4

    fragListLinks* GetLinks() { return &m_links; }

    // frag_inst.cpp
    fragInst();                                                                      // @ 0x8211D220
    /** For an instance in a resource. @ 0x8211D3B8 */
    explicit fragInst(const ResourceMap& map);
    ~fragInst() override;                                                            // [0]  @ 0x8211D368
    void Reset();                                                                    // @ 0x8211F060
    void SetLinksFromPose();                                                         // @ 0x8211FCD0
    int32_t GetType() const override { return 3; }                                   // [1]  shared
    bool IsFragInst() const override { return true; }                                // [7]  shared
    bool CanBreak(bool isHit) const override;                                        // [8]  @ 0x8211EC48
    void ApplyForce(const phVec4* force, const phVec4* position, int32_t part) override;  // [11] @ 0x821210A8
    /** Marks the cache entry as used in this frame. */
    bool AcceptsImpacts(const phImpactList* impacts) override;                       // [22] @ 0x8211DDB8
    void PoseWasChanged() override;                                                  // [28] @ 0x8211F2A0
    // frag_inst_activate.cpp
    phInst* PrepareForActivation(uint32_t* outCollider, const phImpactList* impacts, const phImpact* impact,
                                 const phContact* contacts) override;                // [30] @ 0x82120120
    virtual bool GetReservedBeforeActivate() const { return false; }                 // [39] shared; no caller found, purpose unknown
    virtual void Activate(phSimulator* simulator);                                   // [40] @ 0x82121088
    /** Puts the instance into the world. */
    virtual bool Add(bool checkMap);                                                 // [41] @ 0x8211D0E0
    virtual void Remove();                                                           // [42] @ 0x8211ECC0
    virtual fragCacheEntry* PutIntoCache();                                          // [43] @ 0x8211EFC0
    /** The cache does not take the entry away from such an instance. */
    virtual bool NeedsCacheEntry() const;                                            // [44] @ 0x821212B0
    /** Always -1 in the game. For any other value CreateArticulatedBody, its only known caller, makes no body. */
    virtual int32_t GetArticulationBlocker() const { return -1; }                    // [45] shared; named by its use
    virtual void HasMoved();                                                         // [46] @ 0x82121530
    /** Sets the matrices of the parts in the cache from the skeleton. */
    virtual void PlaceParts();                                                       // [47] @ 0x8211FAC8
    virtual void AddToLevel();                                                       // [48] @ 0x82121138
    virtual void OnReservedAfterAddToLevel() {}                                      // [49] shared; no caller found, purpose unknown
    virtual void OnReservedBeforeReset() {}                                          // [50] shared; no caller found, purpose unknown
    /** When it loses its cache entry, before it gets the archetype of its type back. */
    virtual void BeforeReset() {}                                                    // [51] shared
    virtual void AfterReset();                                                       // [52] @ 0x82121488
    virtual fragSkeletonLayout* GetSkeleton() const;                                 // [53] @ 0x821214E0
    virtual void OnReservedBeforeBreak() {}                                          // [54] shared; no caller found, purpose unknown
    /** Parts broke off; they belong to the other instance now. */
    virtual void OnBreak(const uint32_t* /*childBits*/, fragInst* /*parts*/) {}      // [55] shared
    virtual void OnCollision(const fragCollision* collision);                        // [56] @ 0x8211E3F0
    virtual void NoCacheEntryWasFree() const;                                        // [57] @ 0x8211FA00
    /** Before the new instance is added. */
    virtual void PartsBrokeOff(fragInst* /*parts*/) {}                               // [58] shared

    // frag_inst_damage.cpp
    void OnImpulses(phImpulseReport* report) override;                               // [26] @ 0x8211DDF8
    bool WouldBreak(const phVec4* impulses, float* outShare, fragBreak* outBreak) override;  // [34] @ 0x8211D760

    // frag_inst_break.cpp; a group is given by its address, 0xFF is none
    void  SpreadForce(float force, float* groupForces, const fragState* state, uint8_t group, int levels,
                      const fragTypeLayout* type);                                   // @ 0x8211D4C8
    float GetForceOnObject(float force, uint8_t group, const fragState* state,
                           const fragTypeLayout* type) const;                        // @ 0x8211D678
    void  BreakOff(uint32_t* outEntries, const uint8_t* group);                      // @ 0x82120A98
    void  BreakPart(const uint8_t* group) override;                                  // [35] @ 0x82120880
    int32_t BreakAtImpact(phImpactList* impacts, uint32_t* insts, int32_t* instCount, uint32_t* outInsts,
                          phImpact* oneImpact, const uint8_t* group) override;       // [36] @ 0x82120408

private:
    void PlayBreakEvents(const fragTypeLayout* type, const fragTypeGroupLayout* group, uint32_t partInst);
};
PH_CHECK_OFFSET32(fragInst, m_viewCenter, 0x70);
static_assert(sizeof(void*) != 4 || sizeof(fragInst) == 0xD0, "fragInst");

/** rage::fragTypeStub, which stands for a type that may not be loaded; only what is used here. */
struct fragTypeStubLayout {
    uint8_t  m_skippedBeforeType[0x18];              // +0x00  not described here
    uint32_t m_pType;                    // +0x18  fragType
    uint8_t  m_skippedBeforeInstances[0x20];              // +0x1C  not described here
    fragList<fragInst> m_instances;  // +0x3C
};

/** What is left of an object, and in what shape it is. */
struct fragState {
    uint32_t m_pDamageHealth;         // +0x00  float per child, not above 0 when damaged
    uint32_t m_pMissingGroups;        // +0x04  BitSetLayout
    uint32_t m_pMissingChildren;      // +0x08  BitSetLayout
    uint32_t m_pMatrices;             // +0x0C  phMat44 per child, in the object
    uint32_t m_pLastMatrices;         // +0x10  one step before
    uint32_t m_pReservedMatrices[2];  // +0x14  phMat44 per child, for some types, purpose unknown
    uint32_t m_pSkeleton;             // +0x1C  AnimSkeleton
    uint32_t m_pBody;                 // +0x20  phArticulatedBody
    uint32_t m_pCollider;             // +0x24  phArticulatedCollider
    uint32_t m_pConstraints[3];       // +0x28  phPointConstraint
    uint32_t m_pEventPlayers;         // +0x34  evtPlayer* per child
    uint32_t m_pRope;                 // +0x38  phRope, a behaviour of the simulator

    bool IsMissing(int child) const { return phGuestPtr<const BitSetLayout>(m_pMissingChildren)->Test(child); }
    bool IsDamaged(int child) const { return phGuestPtr<const float>(m_pDamageHealth)[child] <= 0.0f; }

    /** Mass of the children that are left. @ 0x82127340 */
    static float GetMass(const void* unusedObject, const void* type, const fragState* state);
};
static_assert(sizeof(fragState) == 0x3C, "fragState");

/** AnimBone (rage/animation/anim_frame.hpp) with 32-bit pointers; the part that is used here. */
struct fragBoneLayout {
    /** See AnimBone. A bone does not turn about an axis with a limit if both limits are the same. */
    enum Flags : uint32_t {
        kTurnsAboutX = 1 << 1,
        kTurnsAboutY = 1 << 2,
        kTurnsAboutZ = 1 << 3,
        kLimitsX     = 1 << 4,
        kLimitsY     = 1 << 5,
        kLimitsZ     = 1 << 6,
    };

    uint32_t m_pName;        // +0x00
    uint32_t m_flags;        // +0x04
    uint8_t m_skippedBeforeRestPosition[0x48];   // +0x08  not described here
    phVec4  m_restPosition;  // +0x50
    uint8_t m_skippedBeforeLowEulers[0x40];   // +0x60  not described here
    phVec4  m_lowEulers;     // +0xA0
    phVec4  m_highEulers;    // +0xB0
};
static_assert(sizeof(fragBoneLayout) == 0xC0, "fragBoneLayout");

/** The part of AnimSkeleton (rage/animation/anim_frame.hpp) that is used here, with 32-bit pointers. */
struct fragSkeletonLayout {
    static constexpr uint32_t kSize = 0x28;
    static constexpr uint32_t kLocalBoneSize = 0x50;

    uint32_t m_reservedAtStart;           // +0x00  purpose unknown
    uint32_t m_pData;           // +0x04  AnimSkeletonData
    uint32_t m_pRootTransform;  // +0x08  phMat44
    uint32_t m_pLocalBones;     // +0x0C  each starts with its matrix
    uint32_t m_skippedBeforeBoneMatrices;           // +0x10  not described here
    uint32_t m_pBoneMatrices;   // +0x14  phMat44[]

    // Of the data
    int BoneCount() const { return FieldAt<uint16_t>(phGuestPtr(m_pData), 0xC); }
    const fragBoneLayout* BoneData() const { return phGuestPtr<const fragBoneLayout>(FieldAt<uint32_t>(phGuestPtr(m_pData), 0)); }
    const int32_t* Parents() const { return phGuestPtr<const int32_t>(FieldAt<uint32_t>(phGuestPtr(m_pData), 4)); }
    /** Whether the bones have rotations before and after the animated one. */
    bool HasExtraRotations() const { return (FieldAt<uint32_t>(phGuestPtr(m_pData), 0x14) & 8) == 0; }

    phMat44* Bones() const { return phGuestPtr<phMat44>(m_pBoneMatrices); }
    phMat44* LocalMatrix(int bone) const { return phGuestPtr<phMat44>(m_pLocalBones + bone * kLocalBoneSize); }
};

struct fragCacheEntry {
    enum Flags : uint32_t {
        kIsCreated   = 1 << 0,
        kIsRequested = 1 << 1,  // Create has not run yet
    };
    static constexpr uint16_t kWholeObject = 0xFF;

    fragList<fragPage> m_pages;            // +0x000
    uint32_t        m_lastFrame;           // +0x00C  in which it was given out
    uint32_t        m_flags;               // +0x010
    uint8_t         m_paddingAfterFlags[0x0C];        // +0x014
    phArchetypeDamp m_archetype;           // +0x020
    fragInst  m_ownInst;             // +0x0E0  for parts that have broken off
    uint32_t        m_pBound;              // +0x1B0  phBoundComposite
    uint32_t        m_pInst;               // +0x1B4  the user, fragInst; can be m_ownInst
    uint32_t        m_pPose;               // +0x1B8  arguments of Create, kept if there is no type yet
    uint16_t        m_group;               // +0x1BC
    uint8_t         m_paddingAfterGroup[2];           // +0x1BE
    fragListLinks   m_links;               // +0x1C0  in the cache
    fragState       m_state;               // +0x1C8
    uint8_t         m_paddingAfterState[0x0C];        // +0x204

    fragCacheEntry();  // @ 0x82126F60

    fragListLinks* GetLinks() { return &m_links; }
    fragInst* Inst() const { return phGuestPtr<fragInst>(m_pInst); }

    /** Takes everything away from the instance that uses the entry. @ 0x82127808 */
    void Release();

    /** Gives the archetype this mass, and the inertia of the children that are left. @ 0x821270F0 */
    void SetMass(float mass);

    /** Whether more than one child of the type is left. @ 0x82127BD8 */
    bool HasTwoChildren(const fragTypeLayout* type) const;

    /** Whether more than one child is on a bone that can turn. @ 0x82127C48 */
    bool HasTurningChildren() const;

    /** Takes out children and groups; bits as in fragState. Returns the mass that is left. @ 0x821273E8 */
    float RemoveParts(const uint32_t* childBits, const uint32_t* groupBits);

    // ── frag_cache_setup.cpp ────────────────────────────────────────────────

    /**
     * Gives the entry to an instance, or without one to its own instance, which
     * gets the type and the matrix. The rest are the arguments of Create. @ 0x8212A700
     */
    void SetUser(uint32_t typeStub, uint32_t type, const phMat44* matrix, fragInst* inst, uint16_t group,
                 const fragSkeletonLayout* pose, const fragState* from);

    /**
     * Makes all parts, if that was requested. Only the parts of `group` remain, or
     * all for kWholeObject. The state is that of another object, or else new; `pose`
     * is used if there is no such object. @ 0x8212A808
     */
    void Create(uint16_t group, const fragSkeletonLayout* pose, const fragState* from);

    void CreateDamage(const fragState* from);                                   // @ 0x82127D50
    void CreateBound(const fragState* from);                                    // @ 0x82127F38
    void SetPose(const fragState* from, const fragSkeletonLayout* pose);        // @ 0x82128200
    void InitArchetype(uint16_t group);                                         // @ 0x82128350
    void CreateRope();                                                          // @ 0x821286E0
    void CreateArticulatedBody(const fragState* from);                          // @ 0x821289B8  frag_cache_body.cpp
    void ConstrainRoot();                                                       // @ 0x8212A0B0  the same
    void CreateEventPlayers();                                                  // @ 0x8212A3B0
    void SetSelfCollision();                                                    // @ 0x8212A558
    void StartContinuousEvents();                                               // @ 0x8212AAF0
};
static_assert(sizeof(void*) != 4 || sizeof(fragCacheEntry) == 0x210, "fragCacheEntry");

/** Counts per key; each slot has a list. */
struct fragCacheMap {
    struct Node {
        uint32_t m_key;    // +0x00
        uint16_t m_count;  // +0x04  entries that have been made for the key
        uint32_t m_pNext;  // +0x08
    };

    uint32_t m_slotCount;   // +0x00  a power of two
    uint32_t m_count;       // +0x04
    uint32_t m_pSlots;      // +0x08  Node*[]
    uint32_t m_pFirstFree;  // +0x0C
    uint32_t m_pNodes;      // +0x10

    void  Init(uint32_t capacity);        // @ 0x82126648
    Node* Find(const uint32_t* key) const;  // @ 0x82121660
    Node* Add(uint32_t key);                // inlined in the original
    uint32_t SlotOf(uint32_t key) const;    // inlined in the original
};

inline uint32_t fragCacheMap::SlotOf(uint32_t key) const {
    uint32_t hash = (key << 12) + key;
    hash ^= hash >> 22;
    hash += hash << 4;
    hash ^= hash >> 9;
    hash += hash << 10;
    hash ^= hash >> 2;
    hash += hash << 7;
    hash ^= hash >> 12;
    return (hash == 0 ? 1 : hash) & (m_slotCount - 1);
}

inline fragCacheMap::Node* fragCacheMap::Add(uint32_t key) {
    uint32_t* slot = phGuestPtr<uint32_t>(m_pSlots) + SlotOf(key);
    Node* node = phGuestPtr<Node>(m_pFirstFree);
    m_pFirstFree = node->m_pNext;
    node->m_pNext = *slot;
    *slot = AddressOf(node);
    node->m_key = key;
    node->m_count = 0;
    m_count++;
    return node;
}

struct fragCache {
    uint32_t m_capacity;                 // +0x00
    uint32_t m_usedCount;                // +0x04  these come first in the list
    uint32_t m_frame;                    // +0x08
    fragList<fragCacheEntry> m_entries;  // +0x0C
    uint32_t m_pEntries;                 // +0x18  fragCacheEntry[]
    uint32_t m_pMap;                     // +0x1C  fragCacheMap

    /** Makes the entries; m_capacity has to be set. @ 0x82126148 */
    void Init();

    /** Above 0 if Acquire can give an entry; not the exact number then. @ 0x82126320 */
    int CountAvailable() const;

    /** Null if all entries are in use by instances that have to keep them. @ 0x821263B8 */
    fragCacheEntry* Acquire();
};
static_assert(sizeof(fragCache) == 0x20, "fragCache");

/**
 * Sets the bits of a group, of its children and of all groups in it, except for
 * the group `without`. @ 0x82126FF8
 */
void fragType_CollectGroup(const void* unused, const void* type, uint16_t group, uint32_t* childBits,
                           uint32_t* groupBits, uint16_t without);

/** Euler angles in 11, 11 and 10 bits. @ 0x8223F968 */
uint32_t fragPackEulers(const float* eulers);

/** The reverse of Matrix_GetEulersZYX. @ 0x8211CD58 */
void Matrix_FromEulersZYX(phMat44* matrix, const phVec4* eulers);

/** Gives the types that have it their own damping. @ 0x821192F8 */
void fragType_CopyDamping(const void* type, phArchetypeDamp* archetype);

}  // namespace rage
