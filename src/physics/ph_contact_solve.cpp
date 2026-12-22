/**
 * ph_contact_solve.cpp — the two times that a step solves the contacts: Solve for
 * the velocities, SolvePushes for the penetration that is left.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_contact_solver.hpp"

#include "../rage/misc/rage_misc.hpp"
#include "ph_collider_math.hpp"
#include "ph_heap.hpp"

struct pongPhysInst;

extern "C" void nop_8240E6D0(const char* message, ...);                // @ 0x8240E6D0
bool phSimulator_ActivateFor(void* context, pongPhysInst* instance);  // @ 0x822D5400
int32_t phPointConstraint_GetImpact(rage::phPointConstraint* constraint, float invTimeStep,
                                    rage::phImpact* out);             // @ 0x822D7C90

extern void*    lbl_825F5BD4;            // @ 0x825F5BD4  contact groups of g_phSimulatorPtr
extern "C" uint32_t g_savedHeaps[8];     // @ 0x825EBCC0  heaps of the thread that others replace for a while
extern "C" int32_t  g_savedHeapCount;    // @ 0x825EBCE0

uint8_t g_phUseContactSweeps = 0;        // @ 0x8260659B
float   g_phLimitSlack = 0.03f;          // @ 0x825C48E4
uint32_t g_unk825CFFF4 = 0;              // @ 0x825CFFF4  no writer found; not 0 makes Solve repeat without end

namespace rage {

namespace {

const phVec4 kZero = {0.0f, 0.0f, 0.0f, 0.0f};

const float kVelocityOverRelaxation = 1.78f;
const int   kSweepCount = 16;
const int   kIterationsPerBlock = 16;
const int   kIterationsPerBlockAgain = 4;

phVec4 Splat(float value) {
    return {value, value, value, value};
}

/** Later allocations of the thread come from `start`, one after the other, and are never freed. */
void UseMiniheap(uint32_t start, uint32_t size) {
    g_miniheap.current = start;
    g_miniheap.start = start;
    g_miniheap.end = start + size;
    uint32_t& heap = phGuestPtr<uint32_t>(g_sda_base[0])[1];
    g_savedHeaps[g_savedHeapCount++] = heap;
    heap = AddressOf(&g_miniheapAllocator);
}

void RestoreHeap() {
    phGuestPtr<uint32_t>(g_sda_base[0])[1] = g_savedHeaps[--g_savedHeapCount];
}

template <class T> uint32_t AllocateArray(uint32_t count) {
    return AddressOf(phHeap_Allocate(phHeap_ArraySize(count, sizeof(T))));
}

template <class Row> void AllocateRows(phGuestArray<Row>* rows, uint32_t count) {
    rows->m_pData = count != 0 ? AddressOf(phSweepRows_Allocate<Row>(count)) : 0;
    rows->m_capacity = static_cast<uint16_t>(count);
}

template <class T> void AllocatePlain(phGuestArray<T>* array, uint32_t count) {
    array->m_pData = count != 0 ? AllocateArray<T>(count) : 0;
    array->m_capacity = static_cast<uint16_t>(count);
}

void SolveLargestFirst(phConstraintSolver& rows, int32_t iterationsPerBlock) {
    phConstraintSolver::SolveLargestFirst(
        rows.m_count, phGuestPtr<float>(rows.m_pMatrix), phGuestPtr<float>(rows.m_pRightSide),
        phGuestPtr<int32_t>(rows.m_pRowKind), phGuestPtr<float>(rows.m_pFriction), phGuestPtr<float>(rows.m_pSolution),
        phGuestPtr<float>(rows.m_pBlockInverses), phGuestPtr<float>(rows.m_pWorkSolution),
        phGuestPtr<float>(rows.m_pWorkVelocity), 1e-4f, 1e-5f, iterationsPerBlock);
}

/** Memory for the rows of the sweeps. The dense system allocates its own. */
void AllocateSweeps(phContactGroups* contacts, phContact* first, phContactProblem* problem) {
    const uint32_t count = problem->m_contactCount;
    phContactSweeps* sweeps = static_cast<phContactSweeps*>(phHeap_Allocate(sizeof(phContactSweeps)));
    if (sweeps != nullptr) {
        *sweeps = phContactSweeps();
    }
    problem->m_pSweeps = AddressOf(sweeps);
    problem->m_pArticulatedCounts = AllocateArray<uint16_t>(count);

    int32_t oneCount = 0;
    int32_t twoCount = 0;
    problem->m_colliderCount = 0;
    phContactGroups_CountArticulated(contacts, first, &problem->m_colliderCount, &oneCount, &twoCount,
                                     problem->m_pColliders, phGuestPtr<uint16_t>(problem->m_pArticulatedCounts));
    problem->m_limitCount = 0;
    for (int32_t i = 0; i < problem->m_colliderCount; i++) {
        problem->m_limitCount += phGuestVCall<47, int32_t>(problem->Collider(i));  // UpdateDofs
    }

    const int32_t rowCount = count * 3 + problem->m_limitCount;
    if (sweeps->m_bodies.m_capacity != 0) {
        return;
    }
    const uint32_t bodyCount = count * 2 + 1;
    const uint32_t holdCount = static_cast<int32_t>(count) / 2;
    AllocatePlain(&sweeps->m_bodies, bodyCount);
    AllocateRows(&sweeps->m_holds, holdCount);
    AllocateRows(&sweeps->m_contacts, count - twoCount - oneCount);
    AllocateRows(&sweeps->m_normals, count);
    AllocateRows(&sweeps->m_linkContacts, oneCount);
    phLinkPairRows_Allocate(&sweeps->m_linkPairs, twoCount);
    AllocateRows(&sweeps->m_linkHolds, holdCount);
    for (uint32_t i = 0; sweeps->m_linkHolds.m_pData != 0 && i < holdCount; i++) {
        sweeps->m_linkHolds[i].m_isAngular = 0;
    }
    AllocateRows(&sweeps->m_limits, problem->m_limitCount);
    AllocatePlain(&sweeps->m_bodyIndices, bodyCount);
    problem->m_rows.m_pSolution = AllocateArray<float>(rowCount);
    problem->m_rows.m_pRowKind = AllocateArray<int32_t>(rowCount);
}

void SolveVelocities(phContactGroups* contacts, phContact* first, int32_t count, float timeStep, float invTimeStep,
                     phContactProblem* problem, bool isNew) {
    if (problem->m_pSweeps != 0) {
        phContactGroups_BuildSweeps(contacts, first, count, timeStep, invTimeStep, problem);
        problem->Sweeps()->Solve(kSweepCount, kVelocityOverRelaxation);
        phContactProblem_StoreSweeps(first, problem, false);
    } else {
        phContactGroups_BuildRows(contacts, first, count, timeStep, invTimeStep, problem, isNew);
        SolveLargestFirst(problem->m_rows, isNew ? kIterationsPerBlock : kIterationsPerBlockAgain);
    }
}

} // namespace

/**
 * phContactGroups::Solve (phJoint3Dof_FBF0) @ 0x822CFBF0 | size: 0xCF8
 *
 * Adds a contact for each point constraint, drops the contacts that were not
 * found again, and gives the objects the impulses that stop them. `problems`
 * has one entry for each group and stays valid for SolvePushes, though its
 * arrays are in m_pWorkMemory.
 */
void phContactGroups::Solve(float timeStep, phContactProblem* problems) {
    const float invTimeStep = 1.0f / timeStep;
    for (int32_t i = 0; i < m_constraintCount; i++) {
        phPointConstraint* constraint =
            phGuestPtr<phPointConstraint>(phGuestPtr<uint32_t>(m_pConstraints)[i]);
        phImpact impact;
        const int32_t type = phPointConstraint_GetImpact(constraint, invTimeStep, &impact);
        if (type != 0) {
            Add(phGuestPtr(constraint->m_pInst[0]), phGuestPtr(constraint->m_pInst[1]), &impact, type);
        }
    }
    if (m_addedCount == 0) {
        return;
    }

    UseMiniheap(m_pWorkMemory, m_workMemorySize);
    for (int32_t i = 0; i < m_groupCount; i++) {
        for (phContact* contact = Group(i); contact != nullptr;) {
            phContact* next = contact->Next();
            if (!contact->m_isCurrent) {
                Unlink(contact, i);
                Free(contact);
            }
            contact = next;
        }
    }
    RemoveEmptyGroups();

    for (int32_t i = 0; i < m_groupCount; i++) {
        phGuestPtr<int32_t>(m_pGroupNumbers)[i] = i;
        phContactProblem* problem = &problems[i];
        problem->m_firstContact = i > 0 ? problems[i - 1].m_firstContact + GroupSizes()[i - 1] : 0;
        problem->m_timeStep = timeStep;
        problem->m_invTimeStep = invTimeStep;
        problem->m_pContacts = Groups()[i];
        problem->m_pSweeps = 0;
        problem->m_contactCount = GroupSizes()[i];
        problem->m_pAxes = AllocateArray<phMat44>(problem->m_contactCount);
        if (g_phUseContactSweeps) {
            AllocateSweeps(this, Group(i), problem);
        }
    }

    for (int32_t i = 0; i < m_groupCount; i++) {
        phContactProblem* problem = &problems[i];
        g_phOverRelax = 0;
        SolveVelocities(static_cast<phContactGroups*>(lbl_825F5BD4), phGuestPtr<phContact>(problem->m_pContacts),
                        problem->m_contactCount, problem->m_timeStep, problem->m_invTimeStep, problem, true);
    }
    for (int32_t i = 0; i < m_groupCount; i++) {
        while (ApplySolution(i, &problems[i])) {
            SolveVelocities(this, Group(i), GroupSizes()[i], timeStep, invTimeStep, &problems[i], false);
        }
    }
    RestoreHeap();
}

/** Puts a contact, already taken from its group, into the free list. Part of Solve. */
void phContactGroups::Free(phContact* contact) {
    contact->m_pNext = 0;
    contact->m_pPrevious = 0;
    for (int side = 0; side < 2; side++) {
        contact->m_pInst[side] = 0;
        contact->m_position[side] = kZero;
        contact->m_part[side] = 0;
        contact->m_element[side] = 0;
    }
    contact->m_normal = kZero;
    contact->m_impulse = kZero;
    contact->m_kind = 0;
    contact->m_friction = 0.0f;
    contact->m_restitution = 0.0f;
    contact->m_depth = 0.0f;
    contact->m_type = 0;
    contact->m_isCurrent = 0;
    if (m_pFreeContacts != 0) {
        contact->m_pNext = m_pFreeContacts;
        phGuestPtr<phContact>(m_pFreeContacts)->m_pPrevious = AddressOf(contact);
    }
    m_pFreeContacts = AddressOf(contact);
}

/** Part of Solve. */
void phContactGroups::RemoveEmptyGroups() {
    for (int32_t i = 0; i < m_groupCount; i++) {
        if (GroupSizes()[i] != 0) {
            continue;
        }
        m_groupCount--;
        for (int32_t j = i; j < m_groupCount; j++) {
            GroupSizes()[j] = GroupSizes()[j + 1];
            Groups()[j] = Groups()[j + 1];
        }
        GroupSizes()[m_groupCount] = 0;
        Groups()[m_groupCount] = 0;
        i--;
    }
}

// ── Applying the impulses ────────────────────────────────────────────────────

/**
 * phContactGroups::ApplySolution (atSingleton_4680_2h) @ 0x822D4680 | size: 0x4CC
 *
 * Gives the solution to the objects, unless some of them break: then only those
 * get impulses, and the result is true because the group has to be solved again.
 */
bool phContactGroups::ApplySolution(int32_t group, phContactProblem* problem) {
    phContact* first = Group(group);
    const int32_t count = GroupSizes()[group];
    const float* solution = phGuestPtr<float>(problem->m_rows.m_pSolution);

    alignas(16) phVec4 impulses[MAX_CONTACTS_PER_GROUP + 1];
    phContact* contact = first;
    for (int32_t i = 0; i < count; i++) {
        const phVec4 along = {solution[i * 3], solution[i * 3 + 1], solution[i * 3 + 2], 0.0f};
        impulses[i] = contact->m_type == phContact::TYPE_ANGULAR ? along : phToWorld(*problem->Axes(i), along);
        if (contact->m_type == phContact::TYPE_IMPACT) {
            impulses[i] = impulses[i] * problem->m_impulseScale;
        }
        contact->m_impulse = impulses[i];
        contact = contact->Next();
    }

    const bool didBreak = BreakInstances(first, impulses);
    if (!didBreak) {
        const phFunctor onImpulses = static_cast<phSimulator*>(g_phSimulatorPtr)->m_onImpulses;
        for (int side = 0; side < 2; side++) {
            ReportImpulses(onImpulses, Sorted(side) + problem->m_firstContact, count, side);
        }
        contact = first;
        for (int32_t i = 0; i < count; i++) {
            phContact* next = contact->Next();
            if (contact->m_isCurrent) {
                contact->ApplyImpulse();
                next = contact->Next();
            } else {
                Unlink(contact, group);
            }
            contact = next;
        }
    }

    if ((!didBreak || g_unk825CFFF4 != 0) && problem->m_limitCount > 0) {
        int32_t row = count * 3;
        for (int32_t i = 0; i < problem->m_colliderCount; i++) {
            phArticulatedCollider* collider = problem->Collider(i);
            const int32_t dofCount = phGuestVCall<46, int32_t>(collider);  // GetDofCount
            for (int32_t dof = 0; dof < dofCount; dof++) {
                phGuestVCall<58>(collider, dof, -phGuestPtr<float>(problem->m_rows.m_pSolution)[row++]);  // ApplyLimitImpulse
            }
        }
    }
    return didBreak || g_unk825CFFF4 != 0;
}

/** Tells each instance of one side its contacts, which follow each other in `sorted`. Part of ApplySolution. */
void phContactGroups::ReportImpulses(const phFunctor& functor, const uint32_t* sorted, int32_t count, int side) {
    typedef void (*Invoke)(const phFunctor*, phImpulseReport*);
    const Invoke invoke = reinterpret_cast<Invoke>(static_cast<uintptr_t>(functor.m_pInvoke));

    uint32_t instance = phGuestPtr<phContact>(sorted[0])->m_pInst[side];
    int32_t start = 0;
    for (int32_t i = 1; i < count; i++) {
        const uint32_t next = phGuestPtr<phContact>(sorted[i])->m_pInst[side];
        if (next != instance) {
            phImpulseReport report = {AddressOf(&sorted[start]), 0, instance, 0, i - start};
            invoke(&functor, &report);
            instance = next;
            start = i;
        }
    }
    phImpulseReport report = {AddressOf(&sorted[start]), 0, instance, 0, count > 1 ? count - start : 1};
    invoke(&functor, &report);
}

/**
 * phContactGroups::BreakInstances (pongBallInstance_4E10_h) @ 0x822D4E10 | size: 0x3A8
 *
 * Breaks, one after the other, the instances that the impulses are too strong
 * for. An instance gets the part of the impulses that breaks it, and so do the
 * objects that touch it. The result tells whether any broke.
 */
bool phContactGroups::BreakInstances(phContact* first, phVec4* impulses) {
    enum { MAX_INSTANCES = 64, MAX_BREAKS = 32, BREAK_INFO_SIZE = 0x200 };
    alignas(16) phVec4 partImpulses[MAX_INSTANCES][MAX_PARTS];
    alignas(16) uint8_t breakInfos[2][BREAK_INFO_SIZE];
    uint32_t instances[MAX_INSTANCES];

    bool didBreak = false;
    for (int breakCount = 0;; ) {
        const int32_t instanceCount = CollectImpulses(first, impulses, instances, partImpulses);

        // The one that needs the smallest part of its impulses to break.
        uint8_t* bestInfo = breakInfos[0];
        uint8_t* info = breakInfos[1];
        uint32_t best = 0;
        float bestPart = 1.0f;
        for (int32_t i = 0; i < instanceCount; i++) {
            float part;
            if (phGuestVCall<34, bool>(phGuestPtr(instances[i]), &partImpulses[i][0], &part, info) && part < bestPart) {
                uint8_t* freeInfo = bestInfo;
                bestInfo = info;
                info = freeInfo;
                bestPart = part;
                best = instances[i];
            }
        }
        if (best == 0) {
            return didBreak;
        }

        void* instance = phGuestPtr(best);
        phCollider* collider =
            static_cast<phSimulator*>(g_phSimulatorPtr)->GetCollider(FieldAt<uint16_t>(instance, 0x08));
        const phVec4* impulse = impulses;
        for (phContact* contact = first; contact != nullptr; contact = contact->Next(), impulse++) {
            const bool isFirst = best == contact->m_pInst[0];
            if (!isFirst && best != contact->m_pInst[1]) {
                continue;
            }
            const phVec4 breaking = *impulse * bestPart;
            ApplyImpulseTo(*contact, best, collider, breaking);
            const int other = isFirst ? 1 : 0;
            phCollider* otherCollider = phContact_GetCollider(*contact, other);
            if (contact->m_pInst[other] != 0) {
                ApplyImpulseTo(*contact, contact->m_pInst[other], otherCollider, kZero - breaking);
            }
        }
        phGuestVCall<35>(instance, bestInfo);
        if (++breakCount > MAX_BREAKS) {
            nop_8240E6D0("Too many recurses breaking objects in phSimulator::DoCollision()");
            return didBreak;
        }
        didBreak = true;
    }
}

/** Part of BreakInstances. */
void phContactGroups::ApplyImpulseTo(const phContact& contact, uint32_t instance, phCollider* collider,
                                     const phVec4& impulse) {
    const phVec4 position = phContact_PositionOn(contact, instance);
    if (collider != nullptr) {
        collider->ApplyImpulseNow(&impulse, &position);
    } else {
        phGuestVCall<14>(phGuestPtr(instance), &impulse, &position, contact.m_part[instance == contact.m_pInst[0] ? 0 : 1]);
    }
}

/**
 * phContactGroups::CollectImpulses (pongBallInstance_51B8_fw) @ 0x822D51B8 | size: 0x248
 *
 * Lists the instances that may break (their slot 8) and adds up the impulses on
 * each part of them. Returns how many there are.
 *
 * The impulse of a contact counts for its second object with the sign turned
 * only where that object is new to the list.
 */
int32_t phContactGroups::CollectImpulses(phContact* first, const phVec4* impulses, uint32_t* instances,
                                         phVec4 (*partImpulses)[MAX_PARTS]) {
    int32_t instanceCount = 0;
    for (phContact* contact = first; contact != nullptr; contact = contact->Next(), impulses++) {
        for (int side = 0; side < 2; side++) {
            void* instance = phGuestPtr(contact->m_pInst[side]);
            const bool isActive =
                instance != nullptr && phSimulator_ActivateFor(first, static_cast<pongPhysInst*>(instance));
            if (side == 1 && instance == nullptr) {
                continue;
            }
            if (!phGuestVCall<8, bool>(instance, isActive)) {
                continue;
            }
            int32_t index = 0;
            while (index < instanceCount && instances[index] != contact->m_pInst[side]) {
                index++;
            }
            phVec4* parts = partImpulses[index];
            const int32_t part = contact->m_part[side];
            if (index < instanceCount) {
                parts[part] = parts[part] + *impulses;
                continue;
            }
            for (int32_t i = 0; i < MAX_PARTS; i++) {
                parts[i] = kZero;
            }
            parts[part] = side == 0 ? *impulses : kZero - *impulses;
            instances[instanceCount++] = contact->m_pInst[side];
        }
    }
    return instanceCount;
}

// ── Pushing apart ────────────────────────────────────────────────────────────

namespace {

/** Half of `excess`, between 0 and `most`; this much is left for later steps. */
float PartToLeave(float excess, float limit, float most) {
    float part = excess * 0.5f;
    if (part - limit >= 0.0f) {
        part = most;
    }
    return part <= 0.0f ? 0.0f : part;
}

/** Speed along the normal that moves the objects apart. */
float ContactPushSpeed(const phContact& contact, float invTimeStep) {
    const float excess = contact.m_depth - g_phNearlyStillDistance;
    return -((excess - PartToLeave(excess, g_phNearlyStillDistance, g_phNearlyStillDistance)) * invTimeStep);
}

/** The same for a joint beyond its limit. */
float LimitPushSpeed(phArticulatedCollider* collider, int32_t dof, float invTimeStep) {
    const float excess = phGuestVCall<60, float>(collider, dof) - g_phLimitSlack;  // GetDofRange
    const float push = excess - PartToLeave(excess, g_phLimitSlack, 0.03f);
    return -phGuestVCall<62, float>(collider, dof) - push * invTimeStep;           // GetLimitSpeed
}

phVec4 HoldPushVelocity(const phContact& contact, const phVec4& normal, float invTimeStep) {
    return normal * -(contact.m_depth * invTimeStep);
}

bool IsHold(const phContact& contact) {
    return contact.m_type == phContact::TYPE_ANGULAR || contact.m_type == phContact::TYPE_HOLD;
}

void SetHoldRowKinds(int32_t* rowKind, int32_t row, int32_t oldRow) {
    rowKind[row] = PH_ROW_BILATERAL;
    rowKind[row + 1] = oldRow;
    rowKind[row + 2] = oldRow + 1;
}

/** Reduces the dense system to the normals of the contacts and gives it new right sides. */
int32_t PreparePushRows(phContact* first, int32_t count, phContactProblem* problem, float invTimeStep) {
    phConstraintSolver& rows = problem->m_rows;
    rows.RemoveFrictionRows(count, problem->m_limitCount);

    int32_t holdCount = 0;
    int32_t row = 0;
    const phContact* contact = first;
    for (int32_t i = 0; i < count; i++) {
        float* rightSide = phGuestPtr<float>(rows.m_pRightSide);
        int32_t* rowKind = phGuestPtr<int32_t>(rows.m_pRowKind);
        if (rowKind[i * 3] == PH_ROW_UNILATERAL) {
            rightSide[row] = ContactPushSpeed(*contact, invTimeStep);
            rowKind[row] = PH_ROW_UNILATERAL;
            row++;
        } else {
            if (contact->m_type == phContact::TYPE_ANGULAR) {
                const phVec4 velocity = HoldPushVelocity(*contact, contact->m_normal, invTimeStep);
                rightSide[row] = velocity.x;
                rightSide[row + 1] = velocity.y;
                rightSide[row + 2] = velocity.z;
            } else {
                const phMat44& axes = *problem->Axes(i);
                const phVec4 velocity = HoldPushVelocity(*contact, axes.row[0], invTimeStep);
                rightSide[row] = phDot3(velocity, axes.row[0]);
                rightSide[row + 1] = phDot3(velocity, axes.row[1]);
                rightSide[row + 2] = phDot3(velocity, axes.row[2]);
            }
            SetHoldRowKinds(rowKind, row, row);
            row += 3;
            holdCount++;
        }
        contact = contact->Next();
    }

    if (problem->m_limitCount > 0) {
        row = holdCount * 2 + count;
        for (int32_t i = 0; i < problem->m_colliderCount; i++) {
            phArticulatedCollider* collider = problem->Collider(i);
            const int32_t dofCount = phGuestVCall<46, int32_t>(collider);  // GetDofCount
            for (int32_t dof = 0; dof < dofCount; dof++, row++) {
                const float speed = LimitPushSpeed(collider, dof, invTimeStep);
                phGuestPtr<float>(rows.m_pRightSide)[row] = speed;
                phGuestPtr<int32_t>(rows.m_pRowKind)[row] = PH_ROW_UNILATERAL;
            }
        }
    }
    for (int32_t i = 0; i < problem->m_colliderCount; i++) {
        phGuestVCall<63>(problem->Collider(i));  // SaveVelocities
    }
    return holdCount;
}

bool IsArticulatedSide(const phContact& contact, int side) {
    phCollider* collider = phContact_GetCollider(contact, side);
    return collider != nullptr && phCollider_IsArticulated(collider);
}

phVec4 CenterOfSide(const phContact& contact, int side) {
    if (contact.m_pInst[side] == 0) {
        return kZero;
    }
    const phCollider* collider = phContact_GetCollider(contact, side);
    return collider != nullptr ? collider->m_matrix.row[3] : kZero;
}

/** The body that an address belongs to. For an articulated collider the result means nothing; the original has this. */
uint32_t BodyAddress(const phContactSweeps& sweeps, uint32_t address) {
    const uint32_t bodies = sweeps.m_bodies.m_pData;
    const int32_t index = static_cast<int32_t>(address - bodies) / static_cast<int32_t>(sizeof(phSolverBody));
    return bodies + static_cast<uint32_t>(index) * sizeof(phSolverBody);
}

/** Replaces the contacts of the sweeps by rows for their normals, and gives all rows new targets. */
void PreparePushSweeps(phContact* first, int32_t count, phContactProblem* problem, float invTimeStep) {
    phContactSweeps& sweeps = *problem->Sweeps();
    int32_t row = 0;
    int32_t oldRow = 0;
    int contactCount = 0;
    int linkContactCount = 0;
    int linkPairCount = 0;
    int holdCount = 0;
    int linkHoldCount = 0;

    const phContact* contact = first;
    for (int32_t i = 0; i < count; i++) {
        const bool isLink = IsArticulatedSide(*contact, 0);
        const bool isOtherLink = IsArticulatedSide(*contact, 1);
        if (IsHold(*contact)) {
            // Rows for two links are not among those of the sweeps.
            if (!isLink || !isOtherLink) {
                const phVec4 normal = contact->m_type == phContact::TYPE_ANGULAR
                                          ? contact->m_normal
                                          : phToLocal(*problem->Axes(i), contact->m_normal);
                phHoldRow& hold = isLink || isOtherLink ? sweeps.m_linkHolds[linkHoldCount++] : sweeps.m_holds[holdCount++];
                hold.m_target = kZero - HoldPushVelocity(*contact, normal, invTimeStep);
            }
            SetHoldRowKinds(phGuestPtr<int32_t>(problem->m_rows.m_pRowKind), row, oldRow);
            row += 3;
            oldRow += 3;
        } else {
            phNormalRow& normalRow = sweeps.m_normals[sweeps.m_normals.m_count++];
            const float speed = ContactPushSpeed(*contact, invTimeStep);
            for (int side = 0; side < 2; side++) {
                normalRow.m_arm[side] = contact->m_position[side] - CenterOfSide(*contact, side);
            }
            normalRow.m_normal = contact->m_normal;

            const phSweepRow* source;
            if (isLink && isOtherLink) {
                source = &sweeps.m_linkPairs[linkPairCount++];
            } else if (isLink || isOtherLink) {
                source = &sweeps.m_linkContacts[linkContactCount++];
            } else {
                source = &sweeps.m_contacts[contactCount++];
            }
            normalRow.m_pObject[0] = BodyAddress(sweeps, source->m_pObject[0]);
            normalRow.m_pObject[1] = BodyAddress(sweeps, source->m_pObject[1]);
            normalRow.UpdateResponse();
            normalRow.m_target = Splat(-speed);
            phGuestPtr<int32_t>(problem->m_rows.m_pRowKind)[row] = PH_ROW_UNILATERAL;
            row++;
            oldRow++;
        }
        contact = contact->Next();
    }

    if (problem->m_limitCount > 0) {
        int32_t limitIndex = 0;
        for (int32_t i = 0; i < problem->m_colliderCount; i++) {
            phArticulatedCollider* collider = problem->Collider(i);
            const int32_t dofCount = phGuestVCall<46, int32_t>(collider);  // GetDofCount
            for (int32_t dof = 0; dof < dofCount; dof++) {
                sweeps.m_limits[limitIndex++].m_target = Splat(-LimitPushSpeed(collider, dof, invTimeStep));
                phGuestPtr<int32_t>(problem->m_rows.m_pRowKind)[oldRow++] = PH_ROW_UNILATERAL;
            }
        }
    }

    for (int i = 0; i < sweeps.m_bodies.m_count; i++) {
        sweeps.m_bodies[i].m_angVelocity = kZero;
        sweeps.m_bodies[i].m_velocity = kZero;
    }
    for (int32_t i = 0; i < problem->m_colliderCount; i++) {
        phGuestVCall<63>(problem->Collider(i));  // SaveVelocities
        phGuestVCall<3>(problem->Collider(i));   // ClearLinkVelocities
    }
    if (sweeps.m_contacts.m_capacity == 0) {
        sweeps.m_contacts.m_pData = 0;
    }
    sweeps.m_contacts.m_count = 0;
}

} // namespace

/**
 * phContactGroups::SolvePushes (phSimulator_08E8) @ 0x822D08E8 | size: 0x1020
 *
 * Moves the objects of each group apart, and the joints back into their limits.
 * A part of the penetration is left.
 */
void phContactGroups::SolvePushes(float timeStep, phContactProblem* problems) {
    if (m_addedCount == 0) {
        return;
    }
    const float invTimeStep = 1.0f / timeStep;
    for (int32_t group = 0; group < m_groupCount; group++) {
        const int32_t count = GroupSizes()[group];
        if (count == 0) {
            continue;
        }
        phContactProblem* problem = &problems[group];
        phContact* first = Group(group);
        int32_t holdCount = 0;  // stays 0 with sweeps, even where there are such rows; so does the original
        if (problem->m_pSweeps == 0) {
            holdCount = PreparePushRows(first, count, problem, invTimeStep);
            SolveLargestFirst(problem->m_rows, kIterationsPerBlock);
        } else {
            PreparePushSweeps(first, count, problem, invTimeStep);
            problem->Sweeps()->Solve(kSweepCount, 1.0f);
            phContactProblem_StoreSweeps(first, problem, true);
        }

        int32_t row = 0;
        const phContact* contact = first;
        for (int32_t i = 0; i < count; i++) {
            const float* solution = phGuestPtr<float>(problem->m_rows.m_pSolution) + row;
            const phMat44& axes = *problem->Axes(i);
            phVec4 push = axes.row[0] * solution[0];
            if (phGuestPtr<int32_t>(problem->m_rows.m_pRowKind)[row] == PH_ROW_UNILATERAL) {
                row++;
            } else {
                push = push + axes.row[1] * solution[1];
                push = push + axes.row[2] * solution[2];
                row += 3;
            }
            contact->ApplyPush(timeStep, &push);
            contact = contact->Next();
        }

        if (problem->m_limitCount > 0) {
            row = holdCount * 2 + count;
            for (int32_t i = 0; i < problem->m_colliderCount; i++) {
                phArticulatedCollider* collider = problem->Collider(i);
                const int32_t dofCount = phGuestVCall<46, int32_t>(collider);  // GetDofCount
                for (int32_t dof = 0; dof < dofCount; dof++) {
                    phGuestVCall<58>(collider, dof, -phGuestPtr<float>(problem->m_rows.m_pSolution)[row++]);  // ApplyLimitImpulse
                }
            }
        }
        for (int32_t i = 0; i < problem->m_colliderCount; i++) {
            phGuestVCall<64>(problem->Collider(i), timeStep);  // UpdateWithPush
        }
    }
}

} // namespace rage
