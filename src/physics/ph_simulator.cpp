/**
 * ph_simulator.cpp — rage::phSimulator: the colliders of active instances and
 * the step of the simulation.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * What the impacts do is in ph_simulator_impacts.cpp.
 */

#include "ph_collider.hpp"
#include "ph_contact_solver.hpp"
#include "ph_field_access.hpp"
#include "ph_heap.hpp"
#include "ph_level.hpp"
#include "ph_physics.hpp"

#include "game/ball/pong_ball_internal.hpp"
#include "rage/at_pool.hpp"

extern void* g_phContactGroupsPtr;      // @ 0x825F5BD4  contact groups of g_phSimulatorPtr

struct phImpactListLayout;
void phImpactList_Constructor(phImpactListLayout* list);  // @ 0x822943E8
bool phImpactList_SortByBoundType(phImpactListLayout* list);  // @ 0x82294600
void phImpactList_Reverse(phImpactListLayout* list, int firstImpact);  // @ 0x82294650

namespace rage {

// ph_simulator_impacts.cpp
void phInst_OnImpacts(void* instance, phImpactList* impacts, void* other);                  // @ 0x822C1B20
void phInst_OnImpulses(const phImpulseReport* event);                                       // @ 0x822C1B30
void phFunctor_InvokeOnImpulses(const phFunctor* functor, const phImpulseReport* event);    // @ 0x822C4D10

namespace {

const uint32_t kMaxTests = 0x78;   // entries of each list of extra tests

enum phLevelStateMask {
    TEST_ACTIVE_AND_INACTIVE = 3,
    TEST_ALL = 7,
};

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

/** Calls slot 20 of the instance. @ 0x822C1B10 | size: 0x10 */
bool phInst_AcceptCollision(phInst* instance, phImpactList* impacts) {
    return phGuestVCall<20, bool>(instance, impacts);
}

/** Calls slot 22 of the instance. @ 0x82412D90 | size: 0x10 */
bool phInst_AcceptImpacts(phInst* instance, phImpactList* impacts) {
    return phGuestVCall<22, bool>(instance, impacts);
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

/** phSimulator::phSimulator (atSingleton_1328_2h) @ 0x822C1328 | size: 0x174 */
phSimulator::phSimulator() {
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

    m_acceptCollision = phMakeFunctor(&phInst_AcceptCollision);
    m_acceptImpacts = phMakeFunctor(&phInst_AcceptImpacts);
    m_onImpacts = phMakeFunctor(&phInst_OnImpacts);
    m_onImpulses = phMakeFunctor(&phInst_OnImpulses);
    m_onImpulses.m_pInvoke = phGuestAddress(reinterpret_cast<const void*>(&phFunctor_InvokeOnImpulses));
}

/** phSimulator::Init (cmOperatorCtor_1638_w) @ 0x822C1638 | size: 0x360 */
void phSimulator::Init(phLevelNew* level, int32_t maxColliders) {
    m_pLevel = AddressOf(level);
    m_maxColliders = maxColliders;

    // The array has its length in front.
    const uint32_t size = phHeap_ArraySize(maxColliders, sizeof(phCollider));
    int32_t* block = phGuestPtr<int32_t>(phHeap_Allocate(size > 0xFFFFFFEF ? 0xFFFFFFFF : size + 0x10));
    phCollider* colliders = nullptr;
    if (block != nullptr) {
        block[0] = maxColliders;
        colliders = reinterpret_cast<phCollider*>(block + 4);
        for (int32_t i = 0; i < maxColliders; i++) {
            colliders[i].Construct();
        }
    }
    m_pColliders = AddressOf(colliders);
    m_pColliderFlags = phHeap_Allocate(m_maxColliders);

    m_pSleeps = AddressOf(new phSleep[m_maxColliders]);
    m_pFreeColliders = phHeap_Allocate(phHeap_ArraySize(m_maxColliders, 2));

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
            sleep->Activate();
        }
    }

    m_colliderCount = 0;
    m_checksSleep = 1;
    m_pFirstTests = phHeap_Allocate(kMaxTests * 2);
    m_firstTestCount = 0;
    m_pInactiveTests = phHeap_Allocate(kMaxTests * 2);
    m_inactiveTestCount = 0;
    m_pEntries = phHeap_Allocate(m_entryCapacity * 4);

    phContactGroups* contacts = phGuestPtr<phContactGroups>(phHeap_Allocate(sizeof(phContactGroups)));
    if (contacts != nullptr) {
        contacts = contacts->Construct();
    }
    m_pContacts = AddressOf(contacts);
    if (g_phSimulatorPtr == this) {
        g_phContactGroupsPtr = contacts;
    }
}

/** phSimulator::~phSimulator @ 0x822C14F0 | size: 0x144 */
phSimulator::~phSimulator() {
    rage_free(phGuestPtr(m_pEntries));
    rage_free(phGuestPtr(m_pInactiveTests));
    rage_free(phGuestPtr(m_pFirstTests));

    phContactGroups* contacts = Contacts();
    if (contacts != nullptr) {
        rage_free(phGuestPtr(contacts->m_pConstraints));
        atPoolBase* pool = phGuestPtr<atPoolBase>(contacts->m_pConstraintPool);
        if (pool != nullptr) {
            pool->~atPoolBase();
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
    delete[] phGuestPtr<phSleep>(m_pSleeps);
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

// ── Instances ────────────────────────────────────────────────────────────────

/**
 * phSimulator::AddInstance (cmOperatorCtor_4660_w) @ 0x822C4660 | size: 0x19C
 *
 * Adds an instance to the level as an active one. Slot 30 of the instance may
 * name a collider of its own, or refuse; then it is added as an inactive one.
 */
void phSimulator::AddInstance(phInst* instance, uint32_t stays) {
    uint32_t ownCollider = 0;
    phInst* added = phGuestVCall<30, phInst*>(instance, &ownCollider, 0, 0, 0);
    if (added == nullptr) {
        Level()->AddInactive(instance);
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
        sleep->Activate();
        phGuestPtr<uint8_t>(m_pColliderFlags)[index] = (stays & 0xFF) != 0 ? 1 : 0;
        collider->m_pInstance = AddressOf(added);
        AsPong(collider)->Reset();
    }
    collider->m_lastMatrix = *phGuestVCall<2, const phMat44*>(added);

    const uint32_t levelIndex = Level()->AddActive(added, collider, 1);
    if (levelIndex != kInvalidLevelIndex && isFromArray) {
        m_colliderCount++;
    }
}

/** phSimulator::AddCollider (4800) @ 0x822C4800 | size: 0xA8 — an instance that comes with its collider */
void phSimulator::AddCollider(phCollider* collider) {
    uint32_t unused = 0;
    void* instance = phGuestPtr(collider->m_pInstance);
    phInst* added = phGuestVCall<30, phInst*>(instance, &unused, 0, 0, 0);
    if (added != nullptr) {
        Level()->AddActive(added, collider, 1);
    } else {
        Level()->AddInactive(phGuestPtr<phInst>(collider->m_pInstance));
    }
}

/** phSimulator::RemoveInstance (48A8) @ 0x822C48A8 | size: 0xD8 */
void phSimulator::RemoveInstance(uint32_t levelIndex) {
    const phCollider* collider = GetCollider(levelIndex);
    if (collider != nullptr) {
        ReturnCollider(this, collider);
    }
    Level()->RemoveAt(levelIndex);
}

/**
 * phSimulator::FindEntry @ 0x822C1C60 | size: 0x50
 *
 * Entry of m_pEntries whose instance (at its +0x04) has the level index.
 */
void* phSimulator::FindEntry(uint32_t levelIndex) const {
    const uint32_t* entries = phGuestPtr<const uint32_t>(m_pEntries);
    const uint16_t count = m_entryCount;
    for (uint16_t i = 0; i < count; ++i) {
        void* entry = phGuestPtr(entries[i]);
        if (FieldAt<uint16_t>(PointerAt(entry, 0x04), 0x08) == levelIndex) {
            return entry;
        }
    }
    return nullptr;
}

/** Whether the entry of an instance refuses that it is hit. */
bool phSimulator::IsRefused(uint32_t levelIndex) const {
    void* entry = FindEntry(levelIndex);
    return entry != nullptr && !phGuestVCall<7, bool>(entry);
}

/**
 * phSimulator::Activate @ 0x822C4980 (was pongBallInstance_4980_g) | size: 0x1DC
 *
 * Gives an instance a collider and tells the level. Returns the collider, or
 * null if the level has no room, the instance's entry refuses or the instance
 * does (slot 30). An instance may name its own collider there; otherwise the
 * next free one is used. The last three arguments are 32-bit addresses.
 */
phCollider* phSimulator::Activate(uint16_t levelIndex, uint32_t /*unused*/, uint32_t hitContext, uint32_t unk1,
                                  uint32_t unk2) {
    const phLevelNew* level = Level();
    if (!level->HasRoomForActive(1)) {
        return nullptr;
    }
    phInst* instance = level->GetInstance(levelIndex);
    if (phSimulator_Current()->IsRefused(FieldAt<uint16_t>(instance, 0x08))) {
        return nullptr;
    }

    uint32_t ownCollider = 0;
    instance = phGuestVCall<30, phInst*>(instance, &ownCollider, hitContext, unk1, unk2);
    if (instance == nullptr) {
        return nullptr;
    }

    phCollider* collider = phGuestPtr<phCollider>(ownCollider);
    if (collider == nullptr) {
        const uint16_t next = phGuestPtr<uint16_t>(m_pFreeColliders)[m_colliderCount];
        collider = phGuestPtr<phCollider>(m_pColliders) + next;
        collider->m_pInstance = AddressOf(instance);
        AsPong(collider)->Reset();
        collider->m_lastMatrix = *phGuestVCall<2, const phMat44*>(instance);
        m_colliderCount++;

        phSleep* sleep = phGuestPtr<phSleep>(collider->m_pSleep);
        sleep->m_stillSteps = 13;
        sleep->m_heldSteps = 18;
        sleep->m_neverDeactivates = 0;
        sleep->Activate();
    }
    Level()->Activate(levelIndex, collider, 0);
    return collider;
}

/**
 * phSimulator::HitInstance @ 0x822C3B80 | size: 0xD8
 *
 * Collider of an instance that was hit; an inactive one is activated. Null for
 * other instances and for those that refuse.
 */
phCollider* phSimulator::HitInstance(void* hitContext, phInst* instance) {
    const uint16_t levelIndex = FieldAt<uint16_t>(instance, 0x08);
    if (Level()->State(levelIndex) != PH_LEVEL_INACTIVE) {
        return GetCollider(levelIndex);
    }
    if (IsRefused(levelIndex)) {
        return nullptr;
    }
    return Activate(levelIndex, 0, AddressOf(hitContext), 0, 0);
}

/** phSimulator::Deactivate (phSimulator_DeactivateInst) @ 0x822C4B60 (was game_4B60) | size: 0xB4 — takes the collider of an active instance away */
void phSimulator::Deactivate(uint32_t levelIndex) {
    const phCollider* collider = Level()->GetCollider(levelIndex);
    void* instance = phGuestPtr(collider->m_pInstance);
    ReturnCollider(this, collider);
    Level()->Deactivate(levelIndex);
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
bool phSimulator::Update(float timeStep) {
    const bool result = PreUpdate(timeStep);
    FindCollisions();
    PostUpdate(timeStep);
    return result;
}

/**
 * phSimulator::PreUpdate @ 0x822C1D18 | size: 0x1E4 | slot 3
 *
 * Wakes the colliders that are no longer still and moves the awake ones (slot
 * 5). Returns true if the step was skipped.
 */
bool phSimulator::PreUpdate(float timeStep) {
    Level()->Freeze();
    if (m_skipsPreUpdate) {
        return true;
    }

    if (m_checksSleep) {
        for (uint32_t index = Level()->FirstActive(); index != kInvalidLevelIndex; index = Level()->NextActive()) {
            const phCollider* collider = Level()->GetCollider(index);
            phSleep* sleep = phGuestPtr<phSleep>(collider->m_pSleep);
            if (IsAtRest(collider) && !sleep->IsStill(timeStep)) {
                sleep->Activate();
            }
        }
    }

    for (uint32_t index = Level()->FirstActive(); index != kInvalidLevelIndex; index = Level()->NextActive()) {
        phCollider* collider = Level()->GetCollider(index);
        const phSleep* sleep = phGuestPtr<const phSleep>(collider->m_pSleep);
        if (sleep == nullptr || sleep->m_state == phSleep::MOVING) {
            phGuestVCall<5>(collider, timeStep);
        }
        Level()->UpdateLocation(index);
    }
    return false;
}

/** phSimulator_UpdateInstances @ 0x822C1CB0 (was phSimulator_1CB0_p45) | size: 0x68 — calls slot 5 of every entry */
void phSimulator_UpdateInstances(phSimulator* simulator, float timeStep) {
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
    phContactProblem problems[phContactGroups::MAX_GROUPS];
    Contacts()->Solve(timeStep, problems);

    for (uint32_t index = Level()->FirstActive(); index != kInvalidLevelIndex; index = Level()->NextActive()) {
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

    Contacts()->SolvePushes(timeStep, problems);

    for (uint32_t index = Level()->FirstActive(); index != kInvalidLevelIndex; index = Level()->NextActive()) {
        phCollider* collider = GetCollider(index);
        const phSleep* sleep = phGuestPtr<const phSleep>(collider->m_pSleep);
        if (sleep == nullptr || sleep->m_state == phSleep::MOVING) {
            phGuestVCall<11>(collider);  // MoveInstance
            Level()->UpdateLocation(index);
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
    Level()->Unfreeze();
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
    alignas(16) const phVec4 move = FieldAt<phVec4>(instance, 0x40) - collider->m_lastMatrix.row[3];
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
    Level()->SetKeepNodes(true);
    phLevelIterator query;
    query.m_typeFlags = 0xFFFFFFFF;
    query.m_shape = -1;
    query.m_includeFlags = 0xFFFFFFFF;
    query.m_stateFlags = TEST_ALL;

    for (uint32_t index = Level()->FirstActive(); index != kInvalidLevelIndex; index = Level()->NextActive()) {
        const phCollider* collider = GetCollider(index);
        if (IsAtRest(collider)) {
            continue;
        }
        phInst* instance = phGuestPtr<phInst>(collider->m_pInstance);
        const uint32_t instanceIndex = FieldAt<uint16_t>(instance, 0x08);
        alignas(16) phVec4 centre;
        float radius;
        GetBoundSphere(instance, &centre, &radius);
        GrowSphere(this, instance, collider, &radius, &centre);

        query.m_start = centre;
        query.m_shape = PH_LEVEL_SPHERE;
        query.m_radius = radius;
        for (uint32_t other = query.m_levelIndex = Level()->FirstNear(&query);
             other != kInvalidLevelIndex; other = query.m_levelIndex = Level()->NextNear(&query)) {
            const bool isActive = phLevel_GetState(Level(), other) == PH_LEVEL_ACTIVE;
            const phCollider* otherCollider = nullptr;
            if (isActive) {
                otherCollider = Level()->GetCollider(other);
                if (!IsAtRest(otherCollider) && other <= instanceIndex) {
                    continue;
                }
            }
            phInst* otherInstance = Level()->GetInstance(other);
            if (!CanCollide(Archetype(otherInstance), Archetype(instance))) {
                continue;
            }
            alignas(16) phVec4 otherCentre;
            float otherRadius;
            GetBoundSphere(otherInstance, &otherCentre, &otherRadius);
            if (isActive) {
                GrowSphere(this, otherInstance, otherCollider, &otherRadius, &otherCentre);
            }
            alignas(16) const phVec4 difference = centre - otherCentre;
            const float distance = otherRadius + radius;
            if (phDot3(difference, difference) < distance * distance) {
                DoCollision(instance, otherInstance);
            }
        }
    }
    Level()->SetKeepNodes(false);
}

/**
 * Tests the instances of a list against those near them that are not awake:
 * the awake ones do the test themselves. Two instances of the list are tested
 * once. The code of the next two functions.
 */
static void TestListed(phSimulator* simulator, const uint32_t* listAddress, const uint32_t* count, uint32_t stateMask) {
    phLevelIterator query;
    query.m_shape = -1;
    query.m_typeFlags = 0xFFFFFFFF;
    query.m_includeFlags = 0xFFFFFFFF;
    query.m_stateFlags = stateMask;

    for (uint16_t i = 0; i < *count; i++) {
        const uint32_t index = phGuestPtr<const uint16_t>(*listAddress)[i];
        phInst* instance = simulator->Level()->GetInstance(index);
        if (instance == nullptr) {
            continue;
        }
        const phArchetype* archetype = Archetype(instance);
        const uint32_t includeFlags = archetype->m_includeFlags;
        const uint32_t typeFlags = archetype->m_typeFlags;
        GetBoundSphere(instance, &query.m_start, &query.m_radius);
        query.m_shape = PH_LEVEL_SPHERE;

        for (uint32_t other = query.m_levelIndex = simulator->Level()->FirstNear(&query);
             other != kInvalidLevelIndex;
             other = query.m_levelIndex = simulator->Level()->NextNear(&query)) {
            if (other == index || (other > index && Contains(phGuestPtr<const uint16_t>(*listAddress), *count, other))) {
                continue;
            }
            if (phLevel_GetState(simulator->Level(), other) == PH_LEVEL_ACTIVE &&
                (simulator->GetCollider(other)->m_pSleep == 0 || !IsAtRest(simulator->GetCollider(other)))) {
                continue;
            }
            phInst* otherInstance = simulator->Level()->GetInstance(other);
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
    const phLevelNew* level = Level();
    void* entryA = FindEntry(FieldAt<uint16_t>(a, 0x08));
    void* entryB = FindEntry(FieldAt<uint16_t>(b, 0x08));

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
            ProcessImpacts(&list);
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
        ProcessImpacts(&list);
    }
}

} // namespace rage
