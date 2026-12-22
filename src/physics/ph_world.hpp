/**
 * ph_world.hpp — level, simulator, sleep and material manager declarations.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Include "ph_physics.hpp" for every physics class.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ph_bound_layout.hpp"
#include "ph_field_access.hpp"

namespace rage {
struct phCollider;
struct phContact;
struct phInst;

// ── rage::phLevelBase  [vtable @ 0x82059F24] ─────────────────────────────────
struct phLevelBase {
    void**      vtable;           // +0x00
};

// ── rage::phLevelNew  [vtable @ 0x82059894] ──────────────────────────────────
//
// Physics world / level. Manages collision pairs, object placement,
// and broadphase/narrowphase dispatch.
struct phLevelNew {
    void**      vtable;           // +0x00

    uint8_t     m_bInitialized;   // +0x0004  R:1
    uint32_t    m_pBodyAFlags;    // +0x0008  R:1  — body A flags
    uint32_t    m_nLevelCapacity; // +0x000c  R:2  — level capacity
    uint8_t     m_nLevelDirty;    // +0x000d  W:2  — dirty flag
    uint16_t    m_nObjects;       // +0x000e  R:6  — object count
    uint16_t    m_nStaticObjects; // +0x0010  R:3  — static object count
    uint16_t    m_nActivePairs;   // +0x0012  R:4 W:4
    uint16_t    m_nDynamicPairs;  // +0x0014  R:2 W:2  — dynamic pair count
    uint16_t    m_nCollisionPairs;// +0x0016  R:4 W:4
    uint16_t    m_nProcessedPairs;// +0x0018  R:10 W:4  — most-read counter
    uint16_t    m_nPendingPairs;  // +0x001a  R:1  — pending pair count
    uint32_t    m_pColliderArray;  // +0x001c  R:14 W:1 — collider object array (most-read ptr)
    uint32_t    m_pBroadphase;     // +0x0020  R:4 W:1  — broadphase structure ptr
    uint32_t    m_pNarrowphase;    // +0x0024  R:3 W:1  — narrowphase data ptr
    uint32_t    m_pConstraintArray;// +0x0028  R:8 W:1  — constraint array ptr
    uint32_t    m_pAABBMin;        // +0x0030  R:5      — world AABB minimum (vec4 at +0x30)
    uint8_t     _pad0x0034[28];
    uint32_t    m_fAABBMaxX;       // +0x0050  R:2      — world AABB max X (part of vec4 at +0x40)
    uint32_t    m_fAABBMaxY;       // +0x0054  R:1      — world AABB max Y
    uint32_t    m_fAABBMaxZ;       // +0x0058  R:2      — world AABB max Z
    uint32_t    m_pInstArray;      // +0x005c  R:21 W:2 — phInst array ptr (heavily read)
    uint32_t    m_pInstBounds;     // +0x0060  R:6 W:2  — inst bounds array ptr
    uint32_t    m_pInstTransforms; // +0x0064  R:5 W:2  — inst transform array ptr
    uint32_t    m_pInstFlags;      // +0x0068  R:7 W:2  — inst flag array ptr
    uint16_t    m_nInstCount;      // +0x006c  R:4 W:1  — instance count
    uint16_t    m_broadphaseCount; // +0x006e  R:2 W:3  — broadphase pair count
    uint32_t    m_pSimulator;      // +0x0070  R:23 W:2 — simulator ptr (most-read)
    uint32_t    m_pGravity;        // +0x0074  R:4 W:2  — gravity vector ptr

    virtual ~phLevelNew();                        // [0] @ 0x822DE2E0
    virtual void vfn_2();                         // [2] @ 0x822C50D8
    virtual void vfn_3();                         // [3] @ 0x822C5390
    virtual void vfn_4();                         // [4] @ 0x822C5638
    virtual void vfn_5();                         // [5] @ 0x822C5528
    virtual void vfn_6();                         // [6] @ 0x822C5698
    virtual void vfn_7();                         // [7] @ 0x822C5798
    virtual void vfn_8();                         // [8] @ 0x822C58B0
    virtual void vfn_9();                         // [9] @ 0x822C5898
    virtual void vfn_10();                        // [10] @ 0x822C4D78
    virtual void vfn_11();                        // [11] @ 0x822C5998
    virtual void vfn_12();                        // [12] @ 0x822C4E08
    virtual void vfn_13();                        // [13] @ 0x822C60B0
    virtual void vfn_14();                        // [14] @ 0x822C4D68
    virtual void vfn_15();                        // [15] @ 0x822C61B8
    virtual void vfn_16();                        // [16] @ 0x822C61D0
    virtual void vfn_17();                        // [17] @ 0x822DE3B8
    virtual void vfn_18();                        // [18] @ 0x822C6208
    virtual void vfn_19();                        // [19] @ 0x822C60B8
    virtual void vfn_20();                        // [20] @ 0x822C6138
    virtual void vfn_21();                        // [21] @ 0x822C85F0
    virtual void vfn_22();                        // [22] @ 0x822C76E8
    virtual void vfn_23();                        // [23] @ 0x822C7A38
    virtual void vfn_24();                        // [24] @ 0x822C7E78
    virtual void vfn_25();                        // [25] @ 0x822C8880
    virtual void vfn_26();                        // [26] @ 0x822C5030
    virtual void vfn_27();                        // [27] @ 0x822C8B50
    virtual void vfn_28();                        // [28] @ 0x822C72D0
    virtual void vfn_29();                        // [29] @ 0x822C7350
};

// ── rage::phMaterialMgr  [vtable @ 0x8204EA3C] ───────────────────────────────
struct phMaterialMgr {
    void**      vtable;           // +0x00

    virtual ~phMaterialMgr();                     // [0] @ 0x82228BE8
    virtual void vfn_7();                         // [7] @ 0x82410900
    virtual void vfn_14();                        // [14] @ 0x824109A0
    virtual void vfn_15();                        // [15] @ 0x82410AF0
};

// ── Impacts between two objects ──────────────────────────────────────────────
//
// The same memory as pongImpactList in the ball code. Side 0 is object A.
struct phImpact {
    uint32_t m_kind;              // +0x00 — what m_element means
    int32_t  m_element[2];        // +0x04 — polygon, edge or material part
    int32_t  m_part[2];           // +0x0C — part of a composite bound
    uint8_t  m_unk14[0x0C];
    phVec4   m_position[2];       // +0x20 — contact point on A and on B
    phVec4   m_normal;            // +0x40
    float    m_depth;             // +0x50
    float    m_friction;          // +0x54
    float    m_restitution;       // +0x58
    uint8_t  m_isContact;         // +0x5C — left to the contact solver, or a duplicate of another impact
    uint8_t  _pad5D[3];
    phVec4   m_impulse;           // +0x60 — on A; a force if m_isContact is set
    phVec4   m_push[2];           // +0x70 — separates the objects
    phVec4   m_relativeVelocity;  // +0x90
    uint32_t m_pInst[2];          // +0xA0 — phInst*, 32-bit addresses
    uint8_t  m_unkA8[0x08];
};
PH_CHECK_OFFSET(phImpact, m_position, 0x20);
PH_CHECK_OFFSET(phImpact, m_impulse, 0x60);
static_assert(sizeof(phImpact) == 0xB0, "phImpact");

struct phImpactList {
    int32_t  m_count;             // +0x0000
    int32_t  m_firstOfPair;       // +0x0004 — first impact of the parts that are being tested
    uint8_t  m_isMoving;          // +0x0008 — false if both objects are nearly still
    uint8_t  _pad0009[7];
    phImpact m_impacts[96];       // +0x0010
    uint32_t m_pMatrix[2];        // +0x4210
    uint8_t  m_unk4218[8];
    phMat44  m_lastMatrix[2];     // +0x4220
    uint32_t m_pBound[2];         // +0x42A0
    uint32_t m_pCollider[2];      // +0x42A8 — 0 without one
    uint32_t m_pInst[2];          // +0x42B0 — overrides the impacts' when set

    static bool TestPair(void* unused, bool unusedFlag);          // @ 0x822CD950
    void ComputePushes();                                         // @ 0x822CDC98
    void Apply(uint32_t, uint32_t, uint32_t, bool);               // @ 0x822CDF20
    void ApplyScaledImpulses(const phInst* instance, float scale);  // @ 0x822CE140
    void GetInvMassMatrix(const phImpact* impact, phMat44* out, bool first, uint32_t unused) const;  // @ 0x822CD848

    /** Instance of side A or B: the list's own or that of the last impact. */
    uint32_t LastInst(int side) const { return m_pInst[side] != 0 ? m_pInst[side] : m_impacts[m_count - 1].m_pInst[side]; }
};
PH_CHECK_OFFSET(phImpactList, m_pMatrix, 0x4210);
PH_CHECK_OFFSET(phImpactList, m_pBound, 0x42A0);
static_assert(sizeof(phImpactList) == 0x42B8, "phImpactList");

// ── Level states ─────────────────────────────────────────────────────────────
/** Low three bits of the level's state byte for an instance. */
enum phLevelState : uint32_t {
    PH_LEVEL_ACTIVE   = 0,  // has a collider
    PH_LEVEL_INACTIVE = 1,  // gets one when hit
    PH_LEVEL_FIXED    = 2,
};
const uint32_t kInvalidLevelIndex = 0xFFFF;

inline uint32_t phLevel_GetState(const void* level, uint32_t levelIndex) {
    return phGuestPtr<const uint8_t>(FieldAt<uint32_t>(level, 0x1C))[levelIndex] & 7;
}
/** Collider of an active instance, else null. */
inline phCollider* phLevel_GetCollider(void* level, uint32_t levelIndex) {
    if (phLevel_GetState(level, levelIndex) != PH_LEVEL_ACTIVE) {
        return nullptr;
    }
    return phGuestVCall<4, phCollider*>(level, levelIndex);
}

// ── rage::phSimulator  [vtable @ 0x8205976C] ─────────────────────────────────
/** Function with an optional object; m_pInvoke(functor, arguments...) calls it. */
struct phFunctor {
    uint32_t m_pFunction;         // +0x00
    uint32_t m_unk04;             // +0x04
    uint32_t m_pObject;           // +0x08
    uint32_t m_pInvoke;           // +0x0C
};

struct phContactGroups;

/** Tells an instance the impulses that it got; argument of phSimulator::m_onImpulses. */
struct phImpulseReport {
    uint32_t m_ppContacts;        // +0x00 — phContact*[m_count], if they come from the contact solver
    uint32_t m_pImpacts;          // +0x04 — phImpactList, if they were applied at once
    uint32_t m_pInst;             // +0x08
    uint32_t m_unk0C;             // +0x0C — always 0
    int32_t  m_count;             // +0x10 — contacts or impacts
};

/** Slots are called through m_pVtable, so the methods are declared non-virtual. */
struct phSimulator {
    uint32_t  m_pVtable;          // +0x00
    uint32_t  m_pLevel;           // +0x04 — phLevelNew
    uint32_t  m_pContacts;        // +0x08 — phContactGroups
    uint8_t   m_checksSleep;      // +0x0C — enables the first pass of PreUpdate
    uint8_t   m_skipsPreUpdate;   // +0x0D — cleared by FindCollisions
    uint8_t   _pad0E[2];
    int32_t   m_maxColliders;     // +0x10
    int32_t   m_colliderCount;    // +0x14
    uint32_t  m_pColliders;       // +0x18 — phCollider[m_maxColliders]
    uint32_t  m_pColliderFlags;   // +0x1C — bytes; bit 0: stays active when it comes to rest
    uint32_t  m_pSleeps;          // +0x20 — phSleep[m_maxColliders]
    uint32_t  m_pFreeColliders;   // +0x24 — uint16_t indices, used from m_colliderCount on
    uint32_t  m_pEntries;         // +0x28 — see phSimulator_FindEntry
    uint16_t  m_entryCount;       // +0x2C
    uint16_t  m_entryCapacity;    // +0x2E
    int32_t   m_firstTestCount;   // +0x30 — level indices to test once against active and inactive instances
    uint32_t  m_pFirstTests;      // +0x34
    uint32_t  m_inactiveTestCount;  // +0x38 — inactive instances to test once against all
    uint32_t  m_pInactiveTests;   // +0x3C
    phFunctor m_acceptCollision;  // +0x40 — (instance, impacts) before the test, false skips it
    phFunctor m_acceptImpacts;    // +0x50 — (instance, impacts) after the test, false drops it
    phFunctor m_onImpacts;        // +0x60 — (instance, impacts, other instance)
    phFunctor m_onImpulses;          // +0x70 — (phImpulseReport by value)

    phSimulator* Construct();                                          // @ 0x822C1328
    void  Init(void* level, int32_t maxColliders);                     // @ 0x822C1638
    void  Destruct();                                                  // @ 0x822C14F0

    phSimulator* ScalarDestructor(uint32_t flags);                     // [0] @ 0x822C14A0
    uint32_t Update(float timeStep);                                   // [1] @ 0x822C4C18
    void  ReportImpulses(const phImpactList* impacts);                    // [2] @ 0x822C4228
    uint32_t PreUpdate(float timeStep);                                // [3] @ 0x822C1D18
    void  FindCollisions();                                            // [4] @ 0x822C1F00
    void  PostUpdate(float timeStep);                                  // [5] @ 0x822C4308
    void  ProcessImpacts(phImpactList* impacts);                       // [6] @ 0x822C3128
    void  ReportImpacts(phImpactList* impacts);                        // [7] @ 0x822C40C0

    void  AddInstance(phInst* instance, uint32_t stays);               // @ 0x822C4660
    void  AddCollider(phCollider* collider);                           // @ 0x822C4800
    void  RemoveInstance(uint32_t levelIndex);                         // @ 0x822C48A8
    void  Deactivate(uint32_t levelIndex);                             // @ 0x822C4B60
    bool  TestInactive(uint16_t levelIndex);                           // @ 0x822C1B98
    void  RemoveEntry(const void* entry);                              // @ 0x822C1C00

    void  TestActive();                                                // @ 0x822C26E0
    void  TestFirstTests(phImpactList* impacts);                       // @ 0x822C2B08
    void  TestInactiveTests(phImpactList* impacts);                    // @ 0x822C2E18
    void  DoCollision(phInst* a, phInst* b);                           // @ 0x822C1FA0
    static void GrowSphere(void* unused, const void* instance, const phCollider* collider, float* radius,
                           phVec4* centre);                            // @ 0x822C1288

    void  SolveBreaking(phImpactList* impacts, const uint32_t* instances, int32_t instanceCount, phImpact* unused);  // @ 0x822C3688
    void  RecomputeImpulses(phImpactList* impacts, const uint32_t* instances, int32_t instanceCount);  // @ 0x822C39E8
    static void ComputeImpulse(void* unused, phImpactList* impacts, int32_t index, float scale);  // @ 0x822C3C58
    static int32_t SkipDuplicates(void* unused, phImpactList* impacts, int32_t activeCount);  // @ 0x822C3FA8

    // Named by the debug string "phSimulator::FindWeakestInst(): Maximum number
    // of breakable components %d exceeded: %d".
    phInst* FindWeakestInst(const phImpactList* impacts, const uint32_t* instances, int32_t instanceCount, float* outScore,
                            uint32_t unused, uint32_t* bestParts, uint32_t* scratchParts);  // @ 0x822C3800

    void* Level() const { return phGuestPtr(m_pLevel); }
    phContactGroups* Contacts() const { return phGuestPtr<phContactGroups>(m_pContacts); }
    phCollider* GetCollider(uint32_t levelIndex) const { return phLevel_GetCollider(Level(), levelIndex); }
};
PH_CHECK_OFFSET(phSimulator, m_pEntries, 0x28);
PH_CHECK_OFFSET(phSimulator, m_onImpulses, 0x70);

// ── rage::phSleep  [vtable @ 0x8203327C] ─────────────────────────────────────
/** Decides when a collider that hardly moves is put to rest. */
struct phSleep {
    enum State : uint32_t {
        HELD   = 0,  // was still for long enough: velocities are cleared, forces dropped
        MOVING = 1,
        ASLEEP = 2,  // the simulator may take the collider away
    };

    uint32_t m_pVtable;           // +0x00
    uint32_t m_state;             // +0x04
    uint32_t m_pCollider;         // +0x08
    int32_t  m_stillSteps;        // +0x0C — still steps while moving, held at 15; starts at 13
    int32_t  m_heldSteps;         // +0x10 — steps while held, asleep at 20; starts at 18
    uint8_t  m_neverDeactivates;  // +0x14
    uint8_t  _pad15[3];

    void* ArrayDestructor(uint32_t flags);  // [0] @ 0x822C1A50
    void  Activate();                       // [1] @ 0x822DD238
    bool  IsStill(float timeStep);          // [2] @ 0x822DD248
    void  Update(float timeStep);           // @ 0x822DD4E8
};
static_assert(sizeof(phSleep) == 0x18, "phSleep");

} // namespace rage
