/**
 * ph_simulator.cpp — rage::phSimulator: the colliders of active instances and
 * the step of the simulation.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * What the impacts do is in ph_simulator_impacts.cpp.
 */

#include "ph_collider.hpp"
#include "ph_contact_groups.hpp"
#include "ph_field_access.hpp"
#include "ph_heap.hpp"
#include "ph_physics.hpp"

#include "game/ball/pong_ball_internal.hpp"

void rage_2C00(void* pool);     // frees the memory of a pool @ 0x82122C00
extern void* lbl_825F5BD4;      // @ 0x825F5BD4  contact groups of g_phSimulatorPtr

struct phImpactListLayout;
void phImpactList_Constructor(phImpactListLayout* list);  // @ 0x822943E8
bool phImpactList_SortByBoundType(phImpactListLayout* list);  // @ 0x82294600
void phImpactList_Reverse(phImpactListLayout* list, int firstImpact);  // @ 0x82294650

/** The work memory of the contact solver, on the stack of PostUpdate. */
struct phContactProblem {
    alignas(16) uint8_t m_memory[0x11820];
};
void phJoint3Dof_FBF0(rage::phContactGroups* contacts, float timeStep, phContactProblem* problem);  // @ 0x822CFBF0
void phSimulator_08E8(rage::phContactGroups* contacts, float timeStep, phContactProblem* problem);  // @ 0x822D08E8

namespace rage {

namespace {

const uint32_t kSimulatorVtable = 0x8205976C;
const uint32_t kColliderVtable = 0x82059C3C;
const uint32_t kSleepVtable = 0x8203327C;

const uint32_t kMaxTests = 0x78;   // entries of each list of extra tests

enum phLevelStateMask {
    TEST_ACTIVE_AND_INACTIVE = 3,
    TEST_ALL = 7,
};

/** Argument of level slots 28 and 29, which visit the instances near a sphere. */
struct phSphereQuery {
    phVec4   m_centre;            // +0x00
    float    m_radius;            // +0x10
    uint8_t  _pad14[0x1C];
    int32_t  m_unk30;             // +0x30
    int32_t  m_unk34;             // +0x34
    int32_t  m_unk38;             // +0x38
    uint32_t m_stateMask;         // +0x3C — bit n: visit instances of phLevelState n
    uint16_t m_levelIndex;        // +0x40 — the current one
};
PH_CHECK_OFFSET(phSphereQuery, m_stateMask, 0x3C);

uint32_t FirstActive(void* level) {
    return phGuestVCall<15, uint32_t>(level);
}
uint32_t NextActive(void* level) {
    return phGuestVCall<16, uint32_t>(level);
}

bool IsAtRest(const phCollider* collider) {
    const phSleep* sleep = phGuestPtr<const phSleep>(collider->m_pSleep);
    return sleep != nullptr && (sleep->m_state == phSleep::HELD || sleep->m_state == phSleep::ASLEEP);
}

const phArchetype* Archetype(const void* instance) {
    return phGuestPtr<const phArchetype>(FieldAt<uint32_t>(instance, 0x04));
}

void GetBoundSphere(const void* instance, phVec4* centre, float* radius) {
    const phBoundLayout* bound = phGuestPtr<const phBoundLayout>(Archetype(instance)->m_pBound);
    *centre = phTransformPoint(FieldAt<phMat44>(instance, 0x10), bound->m_centroidOffset);
    centre->w = bound->m_centroidOffset.x;  // not used
    *radius = bound->m_radiusAboutCentroid;
}

bool CanCollide(const phArchetype* a, const phArchetype* b) {
    return (a->m_typeFlags & b->m_includeFlags) != 0 && (a->m_includeFlags & b->m_typeFlags) != 0;
}

bool Contains(const uint16_t* list, uint32_t count, uint32_t levelIndex) {
    for (uint16_t i = 0; i < count; i++) {
        if (list[i] == levelIndex) {
            return true;
        }
    }
    return false;
}

/** Position of a collider in the simulator's array, -1 for one of an instance's own. */
int32_t ColliderIndex(const phSimulator* simulator, const phCollider* collider) {
    const int32_t offset = static_cast<int32_t>(AddressOf(collider) - simulator->m_pColliders);
    const int32_t index = offset / static_cast<int32_t>(sizeof(phCollider));
    return index >= 0 && index < simulator->m_maxColliders ? index : -1;
}

void ReturnCollider(phSimulator* simulator, const phCollider* collider) {
    const int32_t index = ColliderIndex(simulator, collider);
    if (index >= 0) {
        phGuestPtr<uint16_t>(simulator->m_pFreeColliders)[--simulator->m_colliderCount] = static_cast<uint16_t>(index);
    }
}

template <class... Args> uint32_t Invoke(const phFunctor& functor, Args... args) {
    typedef uint32_t (*Function)(const phFunctor*, Args...);
    return reinterpret_cast<Function>(static_cast<uintptr_t>(functor.m_pInvoke))(&functor, args...);
}

bool AcceptsTest(const phSimulator* simulator, phInst* instance, phImpactList* impacts) {
    return (Invoke(simulator->m_acceptCollision, instance, impacts) & 0xFF) != 0;
}

/** Slot 6 of an entry of m_pEntries; without one the test is accepted. */
bool EntryAcceptsTest(void* entry, phImpactList* impacts, void* otherEntry) {
    return entry == nullptr || (phGuestVCall<6, uint32_t>(entry, impacts, otherEntry) & 0xFF) != 0;
}

/** Whether slot 2, the matrix of the last step, is another one than the current. */
bool HasLastMatrix(phInst* instance) {
    return phGuestVCall<2, uint32_t>(instance) != AddressOf(instance) + 0x10;
}

phImpactListLayout* AsLayout(phImpactList* impacts) {
    return reinterpret_cast<phImpactListLayout*>(impacts);
}
pongImpactList* AsPong(phImpactList* impacts) {
    return reinterpret_cast<pongImpactList*>(impacts);
}
pongPhysInst* AsPong(phInst* instance) {
    return reinterpret_cast<pongPhysInst*>(instance);
}
pongPhysCollider* AsPong(phCollider* collider) {
    return reinterpret_cast<pongPhysCollider*>(collider);
}

} // namespace

} // namespace rage

extern rage::phImpactList g_pairBroadphaseScratch;  // @ 0x825CBCF0

namespace rage {

// ── Construction ─────────────────────────────────────────────────────────────

/** phSimulator::Construct (atSingleton_1328_2h) @ 0x822C1328 | size: 0x174 */
phSimulator* phSimulator::Construct() {
    m_pVtable = kSimulatorVtable;
    m_pLevel = 0;
    m_pContacts = 0;
    m_checksSleep = 1;
    m_skipsPreUpdate = 1;
    m_maxColliders = 0;
    m_colliderCount = 0;
    m_pColliders = 0;
    m_pColliderFlags = 0;
    m_pSleeps = 0;
    m_pFreeColliders = 0;
    m_pEntries = 0;
    m_entryCount = 0;
    m_entryCapacity = 0;
    m_firstTestCount = 0;
    m_pFirstTests = 0;
    m_inactiveTestCount = 0;
    m_pInactiveTests = 0;

    // The second word is not initialised in the original. The functions call
    // instance slots 20, 21, 24 and 26.
    const phFunctor acceptCollision = {0x822C1B10, 0, 0, 0x8225EB38};
    const phFunctor acceptImpacts = {0x82412D90, 0, 0, 0x8225EB38};
    const phFunctor onImpacts = {0x822C1B20, 0, 0, 0x822C4CF0};
    const phFunctor onBreak = {0x822C1B30, 0, 0, 0x822C4D10};
    m_acceptCollision = acceptCollision;
    m_acceptImpacts = acceptImpacts;
    m_onImpacts = onImpacts;
    m_onImpulses = onBreak;
    return this;
}

/** phSimulator::Init (cmOperatorCtor_1638_w) @ 0x822C1638 | size: 0x360 */
void phSimulator::Init(void* level, int32_t maxColliders) {
    m_pLevel = AddressOf(level);
    m_maxColliders = maxColliders;

    // Both arrays have their length in front.
    const uint32_t size = phHeap_ArraySize(maxColliders, sizeof(phCollider));
    int32_t* block = static_cast<int32_t*>(phHeap_Allocate(size > 0xFFFFFFEF ? 0xFFFFFFFF : size + 0x10));
    phCollider* colliders = nullptr;
    if (block != nullptr) {
        block[0] = maxColliders;
        colliders = reinterpret_cast<phCollider*>(block + 4);
        for (int32_t i = 0; i < maxColliders; i++) {
            colliders[i].Construct();
        }
    }
    m_pColliders = AddressOf(colliders);
    m_pColliderFlags = AddressOf(phHeap_Allocate(m_maxColliders));

    const int32_t sleepCount = m_maxColliders;
    const uint32_t sleepSize = phHeap_ArraySize(sleepCount, sizeof(phSleep));
    block = static_cast<int32_t*>(phHeap_Allocate(sleepSize > 0xFFFFFFFB ? 0xFFFFFFFF : sleepSize + 4));
    phSleep* sleeps = nullptr;
    if (block != nullptr) {
        block[0] = sleepCount;
        sleeps = reinterpret_cast<phSleep*>(block + 1);
        for (int32_t i = 0; i < sleepCount; i++) {
            sleeps[i].m_pVtable = kSleepVtable;
            sleeps[i].m_pCollider = 0;
        }
    }
    m_pSleeps = AddressOf(sleeps);
    m_pFreeColliders = AddressOf(phHeap_Allocate(phHeap_ArraySize(m_maxColliders, 2)));

    for (int32_t i = 0; i < m_maxColliders; i++) {
        phGuestPtr<uint16_t>(m_pFreeColliders)[i] = static_cast<uint16_t>(i);
        phCollider* collider = phGuestPtr<phCollider>(m_pColliders) + i;
        phSleep* sleep = phGuestPtr<phSleep>(m_pSleeps) + i;
        collider->m_pInstance = 0;
        phGuestVCall<1>(collider);  // Reset
        collider->m_pSleep = AddressOf(sleep);
        phGuestPtr<uint8_t>(m_pColliderFlags)[i] = 0;
        sleep->m_pCollider = AddressOf(phGuestPtr<phCollider>(m_pColliders) + i);
        if (sleep->m_pCollider != 0) {
            sleep->m_stillSteps = 13;
            sleep->m_heldSteps = 18;
            sleep->m_neverDeactivates = 0;
            phGuestVCall<1>(sleep);  // Activate
        }
    }

    m_colliderCount = 0;
    m_checksSleep = 1;
    m_pFirstTests = AddressOf(phHeap_Allocate(kMaxTests * 2));
    m_firstTestCount = 0;
    m_pInactiveTests = AddressOf(phHeap_Allocate(kMaxTests * 2));
    m_inactiveTestCount = 0;
    m_pEntries = AddressOf(phHeap_Allocate(m_entryCapacity * 4));

    phContactGroups* contacts = static_cast<phContactGroups*>(phHeap_Allocate(sizeof(phContactGroups)));
    if (contacts != nullptr) {
        contacts = contacts->Construct();
    }
    m_pContacts = AddressOf(contacts);
    if (g_phSimulatorPtr == this) {
        lbl_825F5BD4 = contacts;
    }
}

/** phSimulator::Destruct @ 0x822C14F0 | size: 0x144 */
void phSimulator::Destruct() {
    m_pVtable = kSimulatorVtable;
    rage_free(phGuestPtr(m_pEntries));
    rage_free(phGuestPtr(m_pInactiveTests));
    rage_free(phGuestPtr(m_pFirstTests));

    phContactGroups* contacts = Contacts();
    if (contacts != nullptr) {
        rage_free(phGuestPtr(contacts->m_pConstraints));
        void* pool = phGuestPtr(contacts->m_pConstraintPool);
        if (pool != nullptr) {
            rage_2C00(pool);
            rage_free(pool);
        }
        rage_free(phGuestPtr(contacts->m_pWorkMemory));
        if (contacts->m_pContacts != 0) {
            rage_free(phGuestPtr(contacts->m_pContacts - 0x10));
        }
        rage_free(phGuestPtr(contacts->m_pSorted[0]));
        rage_free(phGuestPtr(contacts->m_pSorted[1]));
        rage_free(phGuestPtr(contacts->m_pGroups));
        rage_free(phGuestPtr(contacts->m_pGroupNumbers));
        rage_free(phGuestPtr(contacts->m_pGroupSizes));
        rage_free(contacts);
    }

    rage_free(phGuestPtr(m_pFreeColliders));
    if (m_pSleeps != 0) {
        int32_t* block = phGuestPtr<int32_t>(m_pSleeps) - 1;
        if (block[0] != 0) {
            phGuestVCall<0>(phGuestPtr(m_pSleeps), 3);
        } else {
            rage_free(block);
        }
    }
    rage_free(phGuestPtr(m_pColliderFlags));
    if (m_pColliders != 0) {
        int32_t* block = phGuestPtr<int32_t>(m_pColliders) - 4;
        if (block[0] != 0) {
            phGuestVCall<0>(phGuestPtr(m_pColliders), 3);
        } else {
            rage_free(block);
        }
    }
}

/** phSimulator::ScalarDestructor @ 0x822C14A0 | size: 0x50 | slot 0 */
phSimulator* phSimulator::ScalarDestructor(uint32_t flags) {
    Destruct();
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

// ── Instances ────────────────────────────────────────────────────────────────

/**
 * phSimulator::AddInstance (cmOperatorCtor_4660_w) @ 0x822C4660 | size: 0x19C
 *
 * Adds an instance to the level as an active one. Slot 30 of the instance may
 * name a collider of its own, or refuse; then it is added as an inactive one.
 */
void phSimulator::AddInstance(phInst* instance, uint32_t stays) {
    uint32_t ownCollider = 0;
    void* added = phGuestVCall<30, void*>(instance, &ownCollider, 0, 0, 0);
    if (added == nullptr) {
        phGuestVCall<7>(Level(), instance);
        return;
    }

    phCollider* collider = phGuestPtr<phCollider>(ownCollider);
    const bool isFromArray = collider == nullptr;
    if (isFromArray) {
        const uint16_t index = phGuestPtr<uint16_t>(m_pFreeColliders)[m_colliderCount];
        collider = phGuestPtr<phCollider>(m_pColliders) + index;
        phSleep* sleep = phGuestPtr<phSleep>(collider->m_pSleep);
        sleep->m_stillSteps = 13;
        sleep->m_heldSteps = 18;
        sleep->m_neverDeactivates = 0;
        phGuestVCall<1>(sleep);  // Activate
        phGuestPtr<uint8_t>(m_pColliderFlags)[index] = (stays & 0xFF) != 0 ? 1 : 0;
        collider->m_pInstance = AddressOf(added);
        AsPong(collider)->Reset();
    }
    collider->m_lastMatrix = *phGuestVCall<2, const phMat44*>(added);

    const uint32_t levelIndex = phGuestVCall<5, uint32_t>(Level(), added, collider, 1);
    if (levelIndex != kInvalidLevelIndex && isFromArray) {
        m_colliderCount++;
    }
}

/** phSimulator::AddCollider (4800) @ 0x822C4800 | size: 0xA8 — an instance that comes with its collider */
void phSimulator::AddCollider(phCollider* collider) {
    uint32_t unused = 0;
    void* instance = phGuestPtr(collider->m_pInstance);
    void* added = phGuestVCall<30, void*>(instance, &unused, 0, 0, 0);
    if (added != nullptr) {
        phGuestVCall<5>(Level(), added, collider, 1);
    } else {
        phGuestVCall<7>(Level(), phGuestPtr(collider->m_pInstance));
    }
}

/** phSimulator::RemoveInstance (48A8) @ 0x822C48A8 | size: 0xD8 */
void phSimulator::RemoveInstance(uint32_t levelIndex) {
    const phCollider* collider = GetCollider(levelIndex);
    if (collider != nullptr) {
        ReturnCollider(this, collider);
    }
    phGuestVCall<8>(Level(), levelIndex);
}

/** phSimulator::Deactivate (game_4B60) @ 0x822C4B60 | size: 0xB4 — takes the collider of an active instance away */
void phSimulator::Deactivate(uint32_t levelIndex) {
    const phCollider* collider = phGuestVCall<4, const phCollider*>(Level(), levelIndex);
    void* instance = phGuestPtr(collider->m_pInstance);
    ReturnCollider(this, collider);
    phGuestVCall<20>(Level(), levelIndex);
    phGuestVCall<18>(instance);
}

/** phSimulator::TestInactive (game_1B98_h) @ 0x822C1B98 | size: 0x64 — in the next step; false if that is not possible */
bool phSimulator::TestInactive(uint16_t levelIndex) {
    if (m_inactiveTestCount >= kMaxTests || phLevel_GetState(Level(), levelIndex) != PH_LEVEL_INACTIVE) {
        return false;
    }
    phGuestPtr<uint16_t>(m_pInactiveTests)[m_inactiveTestCount++] = levelIndex;
    return true;
}

/** phSimulator::RemoveEntry (1C00) @ 0x822C1C00 | size: 0x60 */
void phSimulator::RemoveEntry(const void* entry) {
    uint32_t* entries = phGuestPtr<uint32_t>(m_pEntries);
    for (int i = 0; i < m_entryCount; i++) {
        if (entries[i] == AddressOf(entry)) {
            entries[i] = entries[--m_entryCount];
            return;
        }
    }
}

// ── The step ─────────────────────────────────────────────────────────────────

/**
 * phSimulator::Update @ 0x822C4C18 | size: 0x80 | slot 1
 *
 * One step. Returns the result of PreUpdate.
 */
uint32_t phSimulator::Update(float timeStep) {
    const uint32_t result = phGuestVCall<3, uint32_t>(this, timeStep);  // PreUpdate
    phGuestVCall<4>(this);                                              // FindCollisions
    phGuestVCall<5>(this, timeStep);                                    // PostUpdate
    return result;
}

/**
 * phSimulator::PreUpdate @ 0x822C1D18 | size: 0x1E4 | slot 3
 *
 * Wakes the colliders that are no longer still and moves the awake ones (slot
 * 5). Returns 1 if the step was skipped.
 */
uint32_t phSimulator::PreUpdate(float timeStep) {
    phGuestVCall<17>(Level());
    if (m_skipsPreUpdate) {
        return 1;
    }

    if (m_checksSleep) {
        for (uint32_t index = FirstActive(Level()); index != kInvalidLevelIndex; index = NextActive(Level())) {
            const phCollider* collider = phGuestVCall<4, const phCollider*>(Level(), index);
            if (IsAtRest(collider) &&
                !(phGuestVCall<2, uint32_t>(phGuestPtr(collider->m_pSleep), timeStep) & 0xFF)) {  // IsStill
                phGuestVCall<1>(phGuestPtr(collider->m_pSleep));                                  // Activate
            }
        }
    }

    for (uint32_t index = FirstActive(Level()); index != kInvalidLevelIndex; index = NextActive(Level())) {
        phCollider* collider = phGuestVCall<4, phCollider*>(Level(), index);
        const phSleep* sleep = phGuestPtr<const phSleep>(collider->m_pSleep);
        if (sleep == nullptr || sleep->m_state == phSleep::MOVING) {
            phGuestVCall<5>(collider, timeStep);
        }
        phGuestVCall<11>(Level(), index);
    }
    return 0;
}

/** phSimulator_1CB0_p45 @ 0x822C1CB0 | size: 0x68 — calls slot 5 of every entry */
void phSimulator_1CB0_p45(phSimulator* simulator, float timeStep) {
    for (int i = 0; i < simulator->m_entryCount; i++) {
        phGuestVCall<5>(phGuestPtr(phGuestPtr<uint32_t>(simulator->m_pEntries)[i]), timeStep);
    }
}

/** phSimulator::FindCollisions @ 0x822C1F00 | size: 0x9C | slot 4 */
void phSimulator::FindCollisions() {
    m_skipsPreUpdate = 0;
    TestActive();
    if (m_firstTestCount != 0 || m_inactiveTestCount != 0) {
        phImpactList impacts;  // the tests do not use it
        AsPong(&impacts)->Clear();
        phImpactList_Constructor(AsLayout(&impacts));
        if (m_firstTestCount != 0) {
            TestFirstTests(&impacts);
        }
        if (m_inactiveTestCount != 0) {
            TestInactiveTests(&impacts);
        }
    }
}

/**
 * phSimulator::PostUpdate @ 0x822C4308 | size: 0x358 | slot 5
 *
 * Solves the contacts, applies the forces and moves the instances of the
 * colliders that are awake. Instances whose collider fell asleep lose it.
 */
void phSimulator::PostUpdate(float timeStep) {
    phContactProblem problem;
    phJoint3Dof_FBF0(Contacts(), timeStep, &problem);

    for (uint32_t index = FirstActive(Level()); index != kInvalidLevelIndex; index = NextActive(Level())) {
        phCollider* collider = GetCollider(index);
        phSleep* sleep = phGuestPtr<phSleep>(collider->m_pSleep);
        if (sleep != nullptr) {
            const int32_t slot = ColliderIndex(this, collider);
            const bool stays = slot >= 0 && (phGuestPtr<uint8_t>(m_pColliderFlags)[slot] & 1) != 0;
            if (!stays) {
                sleep->Update(timeStep);
                if (sleep->m_state == phSleep::ASLEEP && !sleep->m_neverDeactivates &&
                    ColliderIndex(this, collider) >= 0) {
                    Deactivate(index);
                    continue;
                }
            }
            if (sleep->m_state != phSleep::MOVING) {
                continue;
            }
        }
        phGuestVCall<8>(collider, timeStep);  // ApplyForces
    }

    phSimulator_08E8(Contacts(), timeStep, &problem);

    for (uint32_t index = FirstActive(Level()); index != kInvalidLevelIndex; index = NextActive(Level())) {
        phCollider* collider = GetCollider(index);
        const phSleep* sleep = phGuestPtr<const phSleep>(collider->m_pSleep);
        if (sleep == nullptr || sleep->m_state == phSleep::MOVING) {
            phGuestVCall<11>(collider);  // MoveInstance
            phGuestVCall<11>(Level(), index);
        }
    }

    phContactGroups* contacts = Contacts();
    contacts->m_addedCount = 0;
    for (int32_t group = 0; group < contacts->m_groupCount; group++) {
        for (phContact* contact = contacts->Group(group); contact != nullptr;
             contact = phGuestPtr<phContact>(contact->m_pNext)) {
            contact->m_isCurrent = 0;
        }
    }
    contacts->m_lastGroup = 0;
    contacts->m_pLastContact = contacts->Groups()[0];
    phGuestVCall<18>(Level());
}

// ── Collision tests ──────────────────────────────────────────────────────────

/**
 * phSimulator::GrowSphere (phBoundCapsule_1288) @ 0x822C1288 | size: 0xA0
 *
 * Makes the sphere of a moving object contain that of the last step too. The
 * first argument is not used.
 */
void phSimulator::GrowSphere(void* /*unused*/, const void* instance, const phCollider* collider, float* radius,
                             phVec4* centre) {
    const phVec4 move = FieldAt<phVec4>(instance, 0x40) - collider->m_lastMatrix.row[3];
    *radius += sqrtf(phDot3(move, move)) * 0.5f;
    *centre = *centre - move * 0.5f;
}

/**
 * phSimulator::TestActive @ 0x822C26E0 | size: 0x424
 *
 * Tests each awake instance against those near it. Of two awake ones only the
 * one with the lower level index does the test.
 */
void phSimulator::TestActive() {
    phGuestVCall<13>(Level(), 1);
    phSphereQuery query;
    query.m_unk34 = -1;
    query.m_unk30 = -1;
    query.m_unk38 = -1;
    query.m_stateMask = TEST_ALL;

    for (uint32_t index = FirstActive(Level()); index != kInvalidLevelIndex; index = NextActive(Level())) {
        const phCollider* collider = GetCollider(index);
        if (IsAtRest(collider)) {
            continue;
        }
        phInst* instance = phGuestPtr<phInst>(collider->m_pInstance);
        const uint32_t instanceIndex = FieldAt<uint16_t>(instance, 0x08);
        phVec4 centre;
        float radius;
        GetBoundSphere(instance, &centre, &radius);
        GrowSphere(this, instance, collider, &radius, &centre);

        query.m_centre = centre;
        query.m_unk30 = 0;
        query.m_radius = radius;
        for (uint32_t other = query.m_levelIndex = phGuestVCall<28, uint16_t>(Level(), &query);
             other != kInvalidLevelIndex; other = query.m_levelIndex = phGuestVCall<29, uint16_t>(Level(), &query)) {
            const bool isActive = phLevel_GetState(Level(), other) == PH_LEVEL_ACTIVE;
            const phCollider* otherCollider = nullptr;
            if (isActive) {
                otherCollider = phGuestVCall<4, const phCollider*>(Level(), other);
                if (!IsAtRest(otherCollider) && other <= instanceIndex) {
                    continue;
                }
            }
            phInst* otherInstance = phGuestVCall<14, phInst*>(Level(), other);
            if (!CanCollide(Archetype(otherInstance), Archetype(instance))) {
                continue;
            }
            phVec4 otherCentre;
            float otherRadius;
            GetBoundSphere(otherInstance, &otherCentre, &otherRadius);
            if (isActive) {
                GrowSphere(this, otherInstance, otherCollider, &otherRadius, &otherCentre);
            }
            const phVec4 difference = centre - otherCentre;
            const float distance = otherRadius + radius;
            if (phDot3(difference, difference) < distance * distance) {
                DoCollision(instance, otherInstance);
            }
        }
    }
    phGuestVCall<13>(Level(), 0);
}

/**
 * Tests the instances of a list against those near them that are not awake:
 * the awake ones do the test themselves. Two instances of the list are tested
 * once. The code of the next two functions.
 */
static void TestListed(phSimulator* simulator, const uint32_t* listAddress, const uint32_t* count, uint32_t stateMask) {
    phSphereQuery query;
    query.m_unk30 = -1;
    query.m_unk34 = -1;
    query.m_unk38 = -1;
    query.m_stateMask = stateMask;

    for (uint16_t i = 0; i < *count; i++) {
        void* level = simulator->Level();
        const uint32_t index = phGuestPtr<const uint16_t>(*listAddress)[i];
        phInst* instance = phGuestVCall<14, phInst*>(level, index);
        if (instance == nullptr) {
            continue;
        }
        const phArchetype* archetype = Archetype(instance);
        const uint32_t includeFlags = archetype->m_includeFlags;
        const uint32_t typeFlags = archetype->m_typeFlags;
        GetBoundSphere(instance, &query.m_centre, &query.m_radius);
        query.m_unk30 = 0;

        for (uint32_t other = query.m_levelIndex = phGuestVCall<28, uint16_t>(simulator->Level(), &query);
             other != kInvalidLevelIndex;
             other = query.m_levelIndex = phGuestVCall<29, uint16_t>(simulator->Level(), &query)) {
            if (other == index || (other > index && Contains(phGuestPtr<const uint16_t>(*listAddress), *count, other))) {
                continue;
            }
            if (phLevel_GetState(simulator->Level(), other) == PH_LEVEL_ACTIVE &&
                (simulator->GetCollider(other)->m_pSleep == 0 || !IsAtRest(simulator->GetCollider(other)))) {
                continue;
            }
            phInst* otherInstance = phGuestVCall<14, phInst*>(simulator->Level(), other);
            const phArchetype* otherArchetype = Archetype(otherInstance);
            if ((otherArchetype->m_typeFlags & includeFlags) != 0 && (otherArchetype->m_includeFlags & typeFlags) != 0) {
                simulator->DoCollision(instance, otherInstance);
            }
        }
    }
}

/** phSimulator::TestFirstTests (pongBallInstance_2B08_fw) @ 0x822C2B08 | size: 0x310 — the argument is not used */
void phSimulator::TestFirstTests(phImpactList* /*impacts*/) {
    TestListed(this, &m_pFirstTests, reinterpret_cast<const uint32_t*>(&m_firstTestCount), TEST_ACTIVE_AND_INACTIVE);
    m_firstTestCount = 0;
}

/** phSimulator::TestInactiveTests (pongBallInstance_2E18_fw) @ 0x822C2E18 | size: 0x310 — the argument is not used */
void phSimulator::TestInactiveTests(phImpactList* /*impacts*/) {
    TestListed(this, &m_pInactiveTests, &m_inactiveTestCount, TEST_ALL);
    m_inactiveTestCount = 0;
}

/**
 * phSimulator::DoCollision (pongBallInstance_1FA0) @ 0x822C1FA0 | size: 0x740
 *
 * Finds the impacts between two instances and processes them (slot 6). The name
 * is from a debug string of a function that is called from here. If a callback
 * refuses the test, impacts that it has put into the list are processed.
 */
void phSimulator::DoCollision(phInst* a, phInst* b) {
    void* level = Level();
    void* entryA = phSimulator_FindEntry(this, FieldAt<uint16_t>(a, 0x08));
    void* entryB = phSimulator_FindEntry(this, FieldAt<uint16_t>(b, 0x08));

    // The first is the one that is more active. The entries are not exchanged.
    uint32_t stateA = phLevel_GetState(level, FieldAt<uint16_t>(a, 0x08));
    uint32_t stateB = phLevel_GetState(level, FieldAt<uint16_t>(b, 0x08));
    if (stateA > stateB) {
        phInst* const first = b;
        b = a;
        a = first;
        const uint32_t firstState = stateB;
        stateB = stateA;
        stateA = firstState;
    }

    phImpactList& list = g_pairBroadphaseScratch;
    if (stateB >= PH_LEVEL_FIXED) {
        AsPong(&list)->Clear();
    }
    phCollider* colliderA = stateA == PH_LEVEL_ACTIVE ? GetCollider(FieldAt<uint16_t>(a, 0x08)) : nullptr;
    bool isSwapped = false;
    if (stateB == PH_LEVEL_ACTIVE) {
        phCollider* colliderB = GetCollider(FieldAt<uint16_t>(b, 0x08));
        pongImpactList_SetTwoColliders(&list, AsPong(colliderA), AsPong(colliderB));
        list.m_isMoving = !(colliderA->m_isNearlyStill && colliderB->m_isNearlyStill);
    } else if (stateB == PH_LEVEL_INACTIVE) {
        if (colliderA != nullptr) {
            pongImpactList_SetColliderAndInstance(&list, AsPong(colliderA), AsPong(b));
        } else {
            AsPong(&list)->Clear();
            const uint8_t typeA = phGuestPtr<const phBoundLayout>(Archetype(a)->m_pBound)->m_type;
            const uint8_t typeB = phGuestPtr<const phBoundLayout>(Archetype(b)->m_pBound)->m_type;
            pongImpactList_SetFirstInstance(&list, AsPong(typeA < typeB ? b : a));
            pongImpactList_SetSecondInstance(&list, AsPong(typeA < typeB ? a : b));
        }
    } else {
        if (colliderA != nullptr) {
            const phInst* instance = phGuestPtr<phInst>(colliderA->m_pInstance);
            list.m_pCollider[1] = AddressOf(colliderA);
            list.m_pInst[1] = colliderA->m_pInstance;
            list.m_pBound[1] = Archetype(instance)->m_pBound;
            list.m_pMatrix[1] = colliderA->m_pInstance + 0x10;
            list.m_lastMatrix[1] = colliderA->m_lastMatrix;
        } else {
            pongImpactList_SetSecondInstance(&list, AsPong(a));
        }
        list.m_isMoving = HasLastMatrix(a) || (colliderA != nullptr && !colliderA->m_isNearlyStill);
        pongImpactList_SetFirstInstance(&list, AsPong(b));
        isSwapped = phImpactList_SortByBoundType(AsLayout(&list));
    }

    if (!AcceptsTest(this, a, &list) || !AcceptsTest(this, b, &list) || !EntryAcceptsTest(entryA, &list, entryB) ||
        !EntryAcceptsTest(entryB, &list, entryA)) {
        if (list.m_count > 0) {
            phGuestVCall<6>(this, &list);  // ProcessImpacts
        }
        return;
    }

    if (stateB == PH_LEVEL_INACTIVE) {
        list.m_isMoving =
            HasLastMatrix(a) || HasLastMatrix(b) || (colliderA != nullptr && !colliderA->m_isNearlyStill);
    }
    const bool isHit = phImpactList::TestPair(&list, true);
    if (isSwapped) {
        phImpactList_Reverse(AsLayout(&list), 0);
    }
    if (isHit) {
        phGuestVCall<6>(this, &list);  // ProcessImpacts
    }
}

} // namespace rage
