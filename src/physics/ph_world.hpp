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
#include "ph_level.hpp"

namespace rage { struct phSimulator; }
extern rage::phSimulator* g_phSimulatorPtr;  // @ 0x825F5BD0  the current phSimulator

namespace rage {
struct phCollider;
struct phContact;
struct phInst;
class phInstBehavior;

// ── Impacts between two objects ──────────────────────────────────────────────
//
// The same memory as pongImpactList in the ball code. Side 0 is object A.
struct phImpact {
    uint32_t m_kind;              // +0x00 — what m_element means
    int32_t  m_element[2];        // +0x04 — polygon, edge or material part
    int32_t  m_part[2];           // +0x0C — part of a composite bound
    uint8_t  m_paddingAfterPart[0x0C];
    phVec4   m_position[2];       // +0x20 — contact point on A and on B
    phVec4   m_normal;            // +0x40
    float    m_depth;             // +0x50
    float    m_friction;          // +0x54
    float    m_restitution;       // +0x58
    uint8_t  m_isContact;         // +0x5C — left to the contact solver, or a duplicate of another impact
    phVec4   m_impulse;           // +0x60 — on A; a force if m_isContact is set
    phVec4   m_push[2];           // +0x70 — separates the objects
    phVec4   m_relativeVelocity;  // +0x90
    uint32_t m_pInst[2];          // +0xA0 — phInst*, 32-bit addresses
    uint8_t  m_paddingAfterInst[0x08];
};
PH_CHECK_OFFSET(phImpact, m_position, 0x20);
PH_CHECK_OFFSET(phImpact, m_impulse, 0x60);
static_assert(sizeof(phImpact) == 0xB0, "phImpact");

struct phImpactList {
    int32_t  m_count;             // +0x0000
    int32_t  m_firstOfPair;       // +0x0004 — first impact of the parts that are being tested
    uint8_t  m_isMoving;          // +0x0008 — false if both objects are nearly still
    uint8_t  m_paddingAfterIsMoving[7];
    phImpact m_impacts[96];       // +0x0010
    uint32_t m_pMatrix[2];        // +0x4210
    uint8_t  m_paddingAfterMatrix[8];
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

// ── Level states (the level itself is in ph_level.hpp) ─────────────────────────────────────────────────────────────
/** Low three bits of the level's state byte for an instance. */
enum phLevelState : uint32_t {
    PH_LEVEL_ACTIVE   = 0,  // has a collider
    PH_LEVEL_INACTIVE = 1,  // gets one when hit
    PH_LEVEL_FIXED    = 2,
    PH_LEVEL_UNUSED   = 3,  // no instance has this level index
};
const uint32_t kInvalidLevelIndex = 0xFFFF;

inline uint32_t phLevel_GetState(const phLevelBase* level, uint32_t levelIndex) {
    return level->State(levelIndex);
}
/** Collider of an active instance, else null. */
inline phCollider* phLevel_GetCollider(const phLevelBase* level, uint32_t levelIndex) {
    if (phLevel_GetState(level, levelIndex) != PH_LEVEL_ACTIVE) {
        return nullptr;
    }
    return level->GetCollider(levelIndex);
}

// ── rage::phSimulator  [vtable @ 0x8205976C] ─────────────────────────────────
/** Function with an optional object; m_pInvoke(functor, arguments...) calls it. */
struct phFunctor {
    uint32_t m_pFunction;         // +0x00
    uint32_t m_functionRest;      // +0x04  room for a pointer to a member function
    uint32_t m_pObject;           // +0x08
    uint32_t m_pInvoke;           // +0x0C
};

/**
 * What m_pInvoke is for a plain function: calls it with the arguments. The original has one copy for each number of
 * arguments: 0x8217F120 for one, 0x8225EB38 for two, 0x822C4CF0 for three and 0x822C0370 for four.
 */
template <class R, class... Args> R phFunctor_InvokeFunction(const phFunctor* functor, Args... args) {
    return reinterpret_cast<R (*)(Args...)>(phGuestPtr(functor->m_pFunction))(args...);
}

/** Functor of a plain function. The original leaves m_functionRest as it is. */
template <class R, class... Args> phFunctor phMakeFunctor(R (*function)(Args...)) {
    return {phGuestAddress(reinterpret_cast<const void*>(function)), 0, 0,
            phGuestAddress(reinterpret_cast<const void*>(&phFunctor_InvokeFunction<R, Args...>))};
}

struct phContactGroups;

/** Tells an instance the impulses that it got, and goes through them; argument of phSimulator::m_onImpulses. */
struct phImpulseReport {
    uint32_t m_ppContacts;        // +0x00 — phContact*[m_count], if they come from the contact solver
    uint32_t m_pImpacts;          // +0x04 — phImpactList, if they were applied at once
    uint32_t m_pInst;             // +0x08
    int32_t  m_index;             // +0x0C — 0 at the start
    int32_t  m_count;             // +0x10 — contacts or impacts

    // ph_simulator_impacts.cpp
    bool     IsAtEnd() const;          // @ 0x8211CF90
    uint32_t GetOtherInst() const;     // @ 0x8211CFB0
    float    GetDepth() const;         // @ 0x8211D010

    // The current one, seen from m_pInst. Inlined in the original.
    const phContact* Contact() const { return phGuestPtr<const phContact>(phGuestPtr<const uint32_t>(m_ppContacts)[m_index]); }
    const phImpact*  Impact() const { return &phGuestPtr<const phImpactList>(m_pImpacts)->m_impacts[m_index]; }
};

struct phSimulator {
    uint32_t  m_pLevel;           // +0x04 — phLevelNew
    uint32_t  m_pContacts;        // +0x08 — phContactGroups
    uint8_t   m_checksSleep;      // +0x0C — enables the first pass of PreUpdate
    uint8_t   m_skipsPreUpdate;   // +0x0D — cleared by FindCollisions
    int32_t   m_maxColliders;     // +0x10
    int32_t   m_colliderCount;    // +0x14
    uint32_t  m_pColliders;       // +0x18 — phCollider[m_maxColliders]
    uint32_t  m_pColliderFlags;   // +0x1C — bytes; bit 0: stays active when it comes to rest
    uint32_t  m_pSleeps;          // +0x20 — phSleep[m_maxColliders]
    uint32_t  m_pFreeColliders;   // +0x24 — uint16_t indices, used from m_colliderCount on
    uint32_t  m_pEntries;         // +0x28 — phInstBehavior*[m_entryCapacity], 32-bit addresses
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

    phSimulator();                                                     // @ 0x822C1328
    virtual ~phSimulator();                                            // [0] @ 0x822C14A0 (body 0x822C14F0)
    virtual bool Update(float timeStep);                               // [1] @ 0x822C4C18
    virtual void ReportImpulses(const phImpactList* impacts);          // [2] @ 0x822C4228
    virtual bool PreUpdate(float timeStep);                            // [3] @ 0x822C1D18
    virtual void FindCollisions();                                     // [4] @ 0x822C1F00
    virtual void PostUpdate(float timeStep);                           // [5] @ 0x822C4308
    virtual void ProcessImpacts(phImpactList* impacts);                // [6] @ 0x822C3128
    virtual void ReportImpacts(phImpactList* impacts);                 // [7] @ 0x822C40C0

    void  Init(phLevelNew* level, int32_t maxColliders);               // @ 0x822C1638

    void  AddInstance(phInst* instance, uint32_t stays);               // @ 0x822C4660
    void  AddCollider(phCollider* collider);                           // @ 0x822C4800
    void  RemoveInstance(uint32_t levelIndex);                         // @ 0x822C48A8
    /** The behavior of the instance with this level index, or null. */
    phInstBehavior* FindEntry(uint32_t levelIndex) const;              // @ 0x822C1C60
    void  AddEntry(phInstBehavior* entry) { phGuestPtr<uint32_t>(m_pEntries)[m_entryCount++] = phGuestAddress(entry); }
    bool  IsRefused(uint32_t levelIndex) const;                        // inlined
    phCollider* Activate(uint16_t levelIndex, uint32_t unused, uint32_t hitContext, uint32_t impact, uint32_t contact);  // @ 0x822C4980
    phCollider* HitInstance(void* hitContext, phInst* instance);       // @ 0x822C3B80
    void  Deactivate(uint32_t levelIndex);                             // @ 0x822C4B60
    bool  TestInactive(uint16_t levelIndex);                           // @ 0x822C1B98
    void  RemoveEntry(const phInstBehavior* entry);                              // @ 0x822C1C00

    void  TestActive();                                                // @ 0x822C26E0
    void  TestFirstTests(phImpactList* impacts);                       // @ 0x822C2B08
    void  TestInactiveTests(phImpactList* impacts);                    // @ 0x822C2E18
    void  DoCollision(phInst* a, phInst* b);                           // @ 0x822C1FA0
    static void GrowSphere(void* unused, const phInst* instance, const phCollider* collider, float* radius,
                           phVec4* center);                            // @ 0x822C1288

    void  SolveBreaking(phImpactList* impacts, const uint32_t* instances, int32_t instanceCount, phImpact* unused);  // @ 0x822C3688
    void  RecomputeImpulses(phImpactList* impacts, const uint32_t* instances, int32_t instanceCount);  // @ 0x822C39E8
    static void ComputeImpulse(void* unused, phImpactList* impacts, int32_t index, float scale);  // @ 0x822C3C58
    static int32_t SkipDuplicates(void* unused, phImpactList* impacts, int32_t activeCount);  // @ 0x822C3FA8

    // Named by the debug string "phSimulator::FindWeakestInst(): Maximum number
    // of breakable components %d exceeded: %d".
    phInst* FindWeakestInst(const phImpactList* impacts, const uint32_t* instances, int32_t instanceCount, float* outScore,
                            uint32_t unused, uint32_t* bestParts, uint32_t* scratchParts);  // @ 0x822C3800

    phLevelNew* Level() const { return phGuestPtr<phLevelNew>(m_pLevel); }
    phContactGroups* Contacts() const { return phGuestPtr<phContactGroups>(m_pContacts); }
    phCollider* GetCollider(uint32_t levelIndex) const { return phLevel_GetCollider(Level(), levelIndex); }
};
PH_CHECK_OFFSET32(phSimulator, m_pLevel, 0x04);
PH_CHECK_OFFSET32(phSimulator, m_pEntries, 0x28);
PH_CHECK_OFFSET32(phSimulator, m_onImpulses, 0x70);
static_assert(sizeof(void*) != 4 || sizeof(phSimulator) == 0x80, "phSimulator");

inline phSimulator* phSimulator_Current() {
    return g_phSimulatorPtr;
}

// ── rage::phSleep  [vtable @ 0x8203327C] ─────────────────────────────────────
/** Decides when a collider that hardly moves is put to rest. */
struct phSleep {
    enum State : uint32_t {
        HELD   = 0,  // was still for long enough: velocities are cleared, forces dropped
        MOVING = 1,
        ASLEEP = 2,  // the simulator may take the collider away
    };

    phSleep() = default;                // inlined in phSimulator::Init
    /** Leaves all but the collider unset if that is null. */
    explicit phSleep(phCollider* collider);  // @ 0x82126EF8
    virtual ~phSleep() = default;       // [0] @ 0x822C1A50
    virtual void Activate();            // [1] @ 0x822DD238
    virtual bool IsStill(float timeStep);  // [2] @ 0x822DD248

    void  Update(float timeStep);       // @ 0x822DD4E8

    uint32_t m_state;             // +0x04
    uint32_t m_pCollider = 0;     // +0x08
    int32_t  m_stillSteps;        // +0x0C — still steps while moving, held at 15; starts at 13
    int32_t  m_heldSteps;         // +0x10 — steps while held, asleep at 20; starts at 18
    uint8_t  m_neverDeactivates;  // +0x14
};
PH_CHECK_OFFSET32(phSleep, m_neverDeactivates, 0x14);
static_assert(sizeof(void*) != 4 || sizeof(phSleep) == 0x18, "phSleep");

} // namespace rage

extern float g_gravity[4];  // @ 0x825CBCE0  gravity, set by a static initialiser
extern rage::phImpactList g_pairBroadphaseScratch;  // @ 0x825CBCF0  pongImpactList; two identity matrices
