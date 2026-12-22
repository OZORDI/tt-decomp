/**
 * ph_contact_groups.cpp — the contacts of a simulation step.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Each contact is in the list of a group; objects with a collider that touch
 * each other end up in one group, which is then solved as a whole.
 */

#include "ph_contact_groups.hpp"

#include "ph_collider.hpp"
#include "ph_collider_math.hpp"
#include "ph_field_access.hpp"
#include "ph_heap.hpp"

extern void* g_phSimulatorPtr;       // @ 0x825F5BD0
extern uint32_t g_playerManagerPtr;  // @ 0x826065E4  the physics level

namespace rage {

namespace {

const phVec4 kZero = {0.0f, 0.0f, 0.0f, 0.0f};

uint32_t LevelIndex(const void* instance) {
    return FieldAt<uint16_t>(instance, 0x08);
}

phCollider* ActiveCollider(uint32_t levelIndex) {
    return static_cast<phSimulator*>(g_phSimulatorPtr)->GetCollider(levelIndex);
}

void ClearContact(phContact* contact) {
    contact->m_pNext = 0;
    contact->m_pPrevious = 0;
    contact->m_pInst[0] = 0;
    contact->m_pInst[1] = 0;
    contact->m_position[0] = kZero;
    contact->m_position[1] = kZero;
    contact->m_normal = kZero;
    contact->m_impulse = kZero;
    contact->m_part[0] = 0;
    contact->m_part[1] = 0;
    contact->m_element[0] = 0;
    contact->m_element[1] = 0;
    contact->m_kind = 0;
    contact->m_friction = 0.0f;
    contact->m_restitution = 0.0f;
    contact->m_depth = 0.0f;
    contact->m_type = 0;
    contact->m_isCurrent = 0;
}

/** Sides of the impact are exchanged when the second object comes first. */
void CopyGeometry(phContact* contact, const phImpact* impact, bool isSwapped) {
    contact->m_position[0] = impact->m_position[isSwapped ? 1 : 0];
    contact->m_position[1] = impact->m_position[isSwapped ? 0 : 1];
    contact->m_normal = isSwapped ? kZero - impact->m_normal : impact->m_normal;
    contact->m_relativeVelocity = isSwapped ? kZero - impact->m_relativeVelocity : impact->m_relativeVelocity;
}

} // namespace

// ── phContact ────────────────────────────────────────────────────────────────

/**
 * phContact::Init @ 0x822DE868 | size: 0x220
 *
 * An object with a collider becomes side 0; of two, the one with the lower
 * level index.
 */
void phContact::Init(void* instanceA, void* instanceB, const phImpact* impact, int32_t type) {
    m_pNext = 0;
    m_pPrevious = 0;
    m_impulse = kZero;
    m_friction = impact->m_friction;
    m_restitution = impact->m_restitution;
    m_depth = impact->m_depth;
    m_isCurrent = 1;

    bool isSwapped = false;
    if (instanceB != nullptr && ActiveCollider(LevelIndex(instanceB)) != nullptr) {
        isSwapped = ActiveCollider(LevelIndex(instanceA)) == nullptr || LevelIndex(instanceA) >= LevelIndex(instanceB);
    }

    const int first = isSwapped ? 1 : 0;
    m_pInst[first] = AddressOf(instanceA);
    m_pInst[1 - first] = AddressOf(instanceB);
    CopyGeometry(this, impact, isSwapped);
    m_part[0] = impact->m_part[first];
    m_part[1] = impact->m_part[1 - first];
    m_element[0] = impact->m_element[first];
    m_element[1] = impact->m_element[1 - first];
    m_kind = impact->m_kind;
    m_type = type;
}

/**
 * phContact::UpdateIfSame @ 0x822DEDC0 | size: 0x1C8
 *
 * If the impact is between the same elements as this contact, takes its
 * geometry and material and returns true. The impulse is kept.
 */
bool phContact::UpdateIfSame(const phImpact* impact, const void* instanceA, const void* instanceB) {
    const uint32_t inst[2] = {AddressOf(instanceA), AddressOf(instanceB)};
    for (int first = 0; first < 2; first++) {
        const int second = 1 - first;
        if (m_pInst[0] == inst[first] && m_pInst[1] == inst[second] && m_part[0] == impact->m_part[first] &&
            m_part[1] == impact->m_part[second] && m_element[0] == impact->m_element[first] &&
            m_element[1] == impact->m_element[second] && m_kind == impact->m_kind) {
            m_friction = impact->m_friction;
            m_restitution = impact->m_restitution;
            m_depth = impact->m_depth;
            CopyGeometry(this, impact, first == 1);
            m_isCurrent = 1;
            return true;
        }
    }
    return false;
}

/** phContact::IsAngular (phJoint3Dof_E660_2h) @ 0x822CE660 | size: 0x1C */
bool phContact::IsAngular() const {
    return m_type == TYPE_ANGULAR;
}

/** phContact::FirstCollider (phJoint3Dof_E7C0_2h) @ 0x822DE7C0 | size: 0x4C | Null if the object is not active. */
phCollider* phContact::FirstCollider() const {
    return ActiveCollider(LevelIndex(phGuestPtr(m_pInst[0])));
}

/** phContact::SecondCollider (phJoint3Dof_E810_2hr) @ 0x822DE810 | size: 0x54 | Also null without a second object. */
phCollider* phContact::SecondCollider() const {
    return m_pInst[1] != 0 ? ActiveCollider(LevelIndex(phGuestPtr(m_pInst[1]))) : nullptr;
}

/**
 * phContact_ApplyImpulse (phJoint3Dof_EA88_2hr) @ 0x822DEA88 | size: 0xB4
 *
 * Gives the impulse to a collider, or to the instance if it has none. The
 * angular one goes to part 0 of the collider, whatever `part` is.
 */
void phContact_ApplyImpulse(const phContact* contact, phCollider* collider, void* instance, const phVec4* impulse,
                            const phVec4* point, int32_t part) {
    const bool isAngular = contact->m_type == phContact::TYPE_ANGULAR;
    if (collider != nullptr) {
        if (isAngular) {
            phGuestVCall<38>(collider, impulse, 0);  // ApplyAngImpulse
        } else {
            phGuestVCall<34>(collider, impulse, point, part, 0u);  // ApplyImpulse, without a push
        }
    } else if (isAngular) {
        phGuestVCall<12>(instance, impulse, point, part);
    } else {
        phGuestVCall<10>(instance, impulse, point, part, 0u);
    }
}

/** phContact::ApplyImpulse (phJoint3Dof_EB40) @ 0x822DEB40 | size: 0xE8 | Gives m_impulse to both objects. */
void phContact::ApplyImpulse() const {
    phContact_ApplyImpulse(this, ActiveCollider(LevelIndex(phGuestPtr(m_pInst[0]))), phGuestPtr(m_pInst[0]),
                           &m_impulse, &m_position[0], m_part[0]);
    if (m_pInst[1] != 0) {
        const phVec4 opposite = kZero - m_impulse;
        phContact_ApplyImpulse(this, SecondCollider(), phGuestPtr(m_pInst[1]), &opposite, &m_position[1], m_part[1]);
    }
}

/** phContact::ApplyPush (phSimulator_EC28_2h) @ 0x822DEC28 | size: 0x198 | Moves the objects that have a collider. */
void phContact::ApplyPush(float timeStep, const phVec4* push) const {
    const phVec4 opposite = kZero - *push;
    for (int side = 0; side < 2; side++) {
        if (side == 1 && m_pInst[1] == 0) {
            continue;
        }
        phCollider* collider = ActiveCollider(LevelIndex(phGuestPtr(m_pInst[side])));
        if (collider == nullptr) {
            continue;
        }
        const phVec4* applied = side == 0 ? push : &opposite;
        if (m_type == TYPE_ANGULAR) {
            phGuestVCall<37>(collider, timeStep, applied, m_part[side]);  // ApplyTurn
        } else {
            phGuestVCall<36>(collider, timeStep, applied, &m_position[side], m_part[side]);  // ApplyPush
        }
    }
}

// ── phContactGroups ──────────────────────────────────────────────────────────

/** phContactGroups::Construct (cmOperatorCtor_E940_w_E940_1) @ 0x822CE940 | size: 0x204 */
phContactGroups* phContactGroups::Construct() {
    m_workMemorySize = WORK_MEMORY_SIZE;

    // The array has its length in front, as every array with a constructor.
    uint32_t* block = static_cast<uint32_t*>(phHeap_Allocate(0x10 + MAX_CONTACTS * sizeof(phContact)));
    phContact* contacts = nullptr;
    if (block != nullptr) {
        block[0] = MAX_CONTACTS;
        contacts = reinterpret_cast<phContact*>(block + 4);
        for (int i = 0; i < MAX_CONTACTS; i++) {
            ClearContact(&contacts[i]);
        }
    }
    m_pContacts = AddressOf(contacts);
    m_pGroups = AddressOf(phHeap_Allocate(MAX_GROUPS * 4));
    m_pSorted[0] = AddressOf(phHeap_Allocate(0x2000));
    m_pSorted[1] = AddressOf(phHeap_Allocate(0x2000));
    m_pGroupSizes = AddressOf(phHeap_Allocate(MAX_GROUPS * 4));
    m_pGroupNumbers = AddressOf(phHeap_Allocate(0x800));
    m_pWorkMemory = AddressOf(phHeap_Allocate(m_workMemorySize));
    m_pConstraintPool = 0;
    m_pConstraints = 0;
    m_constraintCount = 0;
    Clear();
    return this;
}

/**
 * phContactGroups::Clear (phJoint3Dof_EB48_p45) @ 0x822CEB48 | size: 0x158
 *
 * Frees all contacts and moves the targets of the constraints to a fixed point
 * to where they are.
 */
void phContactGroups::Clear() {
    phContact* contacts = phGuestPtr<phContact>(m_pContacts);
    for (int i = 0; i < MAX_CONTACTS; i++) {
        ClearContact(&contacts[i]);
    }

    for (int i = 0; i < m_constraintCount; i++) {
        phPointConstraint* constraint = phGuestPtr<phPointConstraint>(phGuestPtr<uint32_t>(m_pConstraints)[i]);
        if (constraint->m_pInst[1] == 0) {
            constraint->m_target = constraint->m_unk60;
            constraint->m_unk50 = constraint->m_unk60;
        }
    }

    m_addedCount = 0;
    m_pFreeContacts = m_pContacts;
    for (int i = 1; i < MAX_CONTACTS; i++) {
        contacts[i - 1].m_pNext = AddressOf(&contacts[i]);
        contacts[i].m_pPrevious = AddressOf(&contacts[i - 1]);
    }

    m_groupCount = 0;
    m_pLastContact = 0;
    m_lastGroup = 0;
    for (int i = 0; i < MAX_GROUPS; i++) {
        Groups()[i] = 0;
        GroupSizes()[i] = 0;
    }
}

/** Takes a contact out of its group. A function of its own only here. */
void phContactGroups::Unlink(phContact* contact, int32_t group) {
    if (contact->m_pPrevious != 0) {
        phGuestPtr<phContact>(contact->m_pPrevious)->m_pNext = contact->m_pNext;
    } else {
        Groups()[group] = contact->m_pNext;
    }
    if (contact->m_pNext != 0) {
        phGuestPtr<phContact>(contact->m_pNext)->m_pPrevious = contact->m_pPrevious;
    }
    GroupSizes()[group]--;
}

/**
 * phContactGroups::TakeContact (phJoint3Dof_54D0_p39) @ 0x822D54D0 | size: 0xD0
 *
 * A free contact, or an old one. Null if all are in use in this step.
 */
phContact* phContactGroups::TakeContact() {
    if (m_pFreeContacts != 0) {
        phContact* contact = phGuestPtr<phContact>(m_pFreeContacts);
        m_pFreeContacts = contact->m_pNext;
        contact->m_pNext = 0;
        if (m_pFreeContacts != 0) {
            phGuestPtr<phContact>(m_pFreeContacts)->m_pPrevious = 0;
        }
        return contact;
    }

    for (int32_t group = 0; group < m_groupCount; group++) {
        for (phContact* contact = Group(group); contact != nullptr; contact = phGuestPtr<phContact>(contact->m_pNext)) {
            if (!contact->m_isCurrent) {
                Unlink(contact, group);
                return contact;
            }
        }
    }
    return nullptr;
}

/**
 * phContactGroups::FindGroup (phJoint3Dof_55A0_p39) @ 0x822D55A0 | size: 0xA4
 *
 * Group with a contact of the instance, or -1. A fixed instance does not
 * connect the objects that touch it, so it has no group.
 */
int32_t phContactGroups::FindGroup(const void* instance) const {
    if (phLevel_GetState(phGuestPtr(g_playerManagerPtr), LevelIndex(instance)) == PH_LEVEL_FIXED) {
        return -1;
    }
    const uint32_t address = AddressOf(instance);
    for (int32_t group = 0; group < m_groupCount; group++) {
        for (const phContact* contact = Group(group); contact != nullptr;
             contact = phGuestPtr<phContact>(contact->m_pNext)) {
            if (contact->m_pInst[0] == address || contact->m_pInst[1] == address) {
                return group;
            }
        }
    }
    return -1;
}

/**
 * phContactGroups::Insert (phJoint3Dof_5648_p39) @ 0x822D5648 | size: 0xC8
 *
 * Adds a contact to a group, which stays sorted by the level index of side 0.
 * False if the group is full.
 */
bool phContactGroups::Insert(phContact* contact, int32_t group) {
    if (GroupSizes()[group] >= MAX_CONTACTS_PER_GROUP) {
        return false;
    }

    const uint32_t head = Groups()[group];
    phContact* previous = nullptr;
    for (phContact* other = phGuestPtr<phContact>(head); other != nullptr;
         other = phGuestPtr<phContact>(other->m_pNext)) {
        if (LevelIndex(phGuestPtr(contact->m_pInst[0])) <= LevelIndex(phGuestPtr(other->m_pInst[0]))) {
            break;
        }
        previous = other;
    }

    const uint32_t next = previous != nullptr ? previous->m_pNext : head;
    contact->m_pPrevious = AddressOf(previous);
    contact->m_pNext = next;
    if (previous != nullptr) {
        previous->m_pNext = AddressOf(contact);
    } else {
        Groups()[group] = AddressOf(contact);
    }
    if (next != 0) {
        phGuestPtr<phContact>(next)->m_pPrevious = AddressOf(contact);
    }

    GroupSizes()[group]++;
    m_pLastContact = AddressOf(contact);
    m_lastGroup = group;
    return true;
}

/**
 * phContactGroups::Add (util_5710) @ 0x822D5710 | size: 0x370
 *
 * Adds the contact of an impact, or refreshes it if it is known, and joins the
 * groups of the two objects. The impact list is sorted, so the search goes on
 * from the last contact. Null without a collider or a free contact.
 */
phContact* phContactGroups::Add(void* instanceA, void* instanceB, const phImpact* impact, int32_t type) {
    // Side 0 of the contact, chosen as in phContact::Init.
    const uint32_t indexA = LevelIndex(instanceA);
    const phCollider* collider = ActiveCollider(indexA);
    uint32_t firstIndex = indexA;
    if (instanceB != nullptr && (collider == nullptr || LevelIndex(instanceB) < indexA)) {
        const phCollider* colliderB = ActiveCollider(LevelIndex(instanceB));
        if (collider == nullptr || colliderB != nullptr) {
            collider = colliderB;
            firstIndex = LevelIndex(instanceB);
        }
    }
    if (collider == nullptr) {
        return nullptr;
    }

    bool isIndexFound = false;
    int32_t group = -1;
    int32_t searchedGroup = m_lastGroup;
    for (phContact* contact = phGuestPtr<phContact>(m_pLastContact); contact != nullptr;) {
        if (LevelIndex(phGuestPtr(contact->m_pInst[0])) == firstIndex) {
            m_pLastContact = AddressOf(contact);
            m_lastGroup = searchedGroup;
            isIndexFound = true;
            group = searchedGroup;
            if (type == contact->m_type && contact->UpdateIfSame(impact, instanceA, instanceB)) {
                m_addedCount++;
                return contact;
            }
        } else if (isIndexFound) {
            break;
        } else if (group == -1 && contact->m_pInst[1] != 0 &&
                   LevelIndex(phGuestPtr(contact->m_pInst[1])) == firstIndex) {
            group = searchedGroup;
        }

        contact = phGuestPtr<phContact>(contact->m_pNext);
        if (contact == nullptr) {
            if (isIndexFound || ++searchedGroup >= m_groupCount) {
                break;
            }
            contact = Group(searchedGroup);
        }
    }

    phContact* contact = TakeContact();
    if (contact == nullptr) {
        return nullptr;
    }
    contact->Init(instanceA, instanceB, impact, type);
    m_addedCount++;

    const int32_t groupB = instanceB != nullptr ? FindGroup(instanceB) : -1;
    if (group == -1 && groupB == -1) {
        if (m_groupCount < MAX_GROUPS) {
            group = m_groupCount++;
            Groups()[group] = 0;
            GroupSizes()[group] = 0;
        }
        if (m_pLastContact == 0) {
            m_pLastContact = AddressOf(contact);
            m_lastGroup = group;
        }
    } else if (group == -1) {
        group = groupB;
    } else if (groupB != -1 && groupB != group && GroupSizes()[group] + GroupSizes()[groupB] <= MAX_CONTACTS_PER_GROUP) {
        for (phContact* moved = Group(groupB); moved != nullptr;) {
            phContact* next = phGuestPtr<phContact>(moved->m_pNext);
            Unlink(moved, groupB);
            Insert(moved, group);
            moved = next;
        }
    }
    Insert(contact, group);  // sic, also with group -1 when there are too many
    return contact;
}

/**
 * phContactGroups::ReplaceInstance (pongCreatureInst_5A80_wrh) @ 0x822D5A80 | size: 0x140
 *
 * Gives the contacts of one part of an instance to another instance, or drops
 * them if that is null. Only side 0 is looked at where both sides are the
 * instance. Returns whether other parts of it have contacts.
 */
bool phContactGroups::ReplaceInstance(const void* instance, int32_t part, void* newInstance, int32_t newPart) {
    bool hasOthers = false;
    const int32_t group = FindGroup(instance);
    if (group == -1) {
        return false;
    }
    for (phContact* contact = Group(group); contact != nullptr; contact = phGuestPtr<phContact>(contact->m_pNext)) {
        if (!contact->m_isCurrent) {
            continue;
        }
        int side;
        if (contact->m_pInst[0] == AddressOf(instance)) {
            side = 0;
        } else if (contact->m_pInst[1] == AddressOf(instance)) {
            side = 1;
        } else {
            continue;
        }
        if (contact->m_part[side] != part) {
            hasOthers = true;
            continue;
        }
        contact->m_pInst[side] = AddressOf(newInstance);
        contact->m_part[side] = newPart;
        if (newInstance == nullptr) {
            Unlink(contact, group);
        }
    }
    return hasOthers;
}

// ── Point constraints ────────────────────────────────────────────────────────

/**
 * phContactGroups::ReleaseConstraint (pongCreatureInst_4B50_w) @ 0x822D4B50 | size: 0x88
 *
 * Returns whether it was an active one.
 */
bool phContactGroups::ReleaseConstraint(phPointConstraint* constraint) {
    phConstraintPool* pool = phGuestPtr<phConstraintPool>(m_pConstraintPool);
    constraint->m_pInst[1] = 0;
    constraint->m_pInst[0] = pool->m_pFree;
    pool->m_pFree = AddressOf(constraint);
    pool->m_freeCount++;

    uint32_t* active = phGuestPtr<uint32_t>(m_pConstraints);
    for (int i = 0; i < m_constraintCount; i++) {
        if (active[i] == AddressOf(constraint)) {
            active[i] = active[--m_constraintCount];
            return true;
        }
    }
    return false;
}

/** phContactGroups::TakeConstraint (phPolytree_4BD8_2hr) @ 0x822D4BD8 | size: 0x12C — null if none is free */
phPointConstraint* phContactGroups::TakeConstraint() {
    phConstraintPool* pool = phGuestPtr<phConstraintPool>(m_pConstraintPool);
    if (pool == nullptr || pool->m_freeCount == 0) {
        return nullptr;
    }

    phPointConstraint* constraint = phGuestPtr<phPointConstraint>(pool->m_pFree);
    pool->m_freeCount--;
    pool->m_pFree = constraint->m_pInst[0];

    if (constraint != nullptr) {
        constraint->m_pInst[0] = 0;
        constraint->m_pInst[1] = 0;
        constraint->m_unk8C = 0;
        constraint->m_unk90 = 0;
        constraint->m_localPoint = kZero;
        constraint->m_target = kZero;
        constraint->m_unk50 = kZero;
        constraint->m_unk60 = kZero;
        constraint->m_unk94 = 1;
        constraint->m_unk78 = 60.0f;  // @ 0x825C4948
        constraint->m_unk98 = 0;
        constraint->m_unk74 = 0.6f;
        constraint->m_length = 0.0f;
        for (float& value : constraint->m_unk7C) {
            value = 0.0f;
        }
        constraint->m_unk10 = {0.0f, 0.0f, 0.0f, 1.0f};
        constraint->m_unk20 = {0.0f, 0.0f, 0.0f, 1.0f};
        constraint->m_unk9C = 1;
        constraint->m_unk9D = 0;
    }
    phGuestPtr<uint32_t>(m_pConstraints)[m_constraintCount++] = AddressOf(constraint);
    return constraint;
}

/**
 * phContactGroups::AddPointConstraint (phPolytree_4D08_2h) @ 0x822D4D08 | size: 0x104
 *
 * Holds a world point of an instance at its distance from a fixed target. The
 * part and the last argument are not used.
 */
phPointConstraint* phContactGroups::AddPointConstraint(const phVec4* target, const phVec4* point, void* instance,
                                                       int32_t /*part*/, float /*unknown*/) {
    phPointConstraint* constraint = TakeConstraint();
    if (constraint == nullptr) {
        return nullptr;
    }
    const phVec4 difference = *target - *point;
    constraint->m_pInst[0] = AddressOf(instance);
    constraint->m_unk8C = 0;
    phInst_ToPartSpace(constraint, point, instance, 0, &constraint->m_localPoint);
    constraint->m_pInst[1] = 0;
    constraint->m_length = sqrtf(phDot3(difference, difference));
    constraint->m_target = *target;
    constraint->m_unk90 = 0;
    constraint->m_unk50 = *target;
    constraint->m_unkA0 = -1;
    constraint->m_unk60 = *target;
    return constraint;
}

/** Point in the frame of a matrix; the w lane is a copy of y. */
static phVec4 PointToLocal(const phMat44& matrix, const phVec4& point) {
    phVec4 local = phToLocal(matrix, point - matrix.row[3]);
    local.w = local.y;
    return local;
}

/** phInst_ToPartSpace (phPolytree_8D88_2h) @ 0x822D8D88 | size: 0xA4 — the first argument is not used */
void phInst_ToPartSpace(void* /*unused*/, const phVec4* point, const void* instance, int32_t part, phVec4* out) {
    *out = PointToLocal(FieldAt<phMat44>(instance, 0x10), *point);

    const phBoundLayout* bound = static_cast<const phBoundLayout*>(PointerAt(PointerAt(instance, 0x04), 0x0C));
    if (bound->m_type == PH_BOUND_COMPOSITE) {
        const phBoundCompositeLayout* composite = static_cast<const phBoundCompositeLayout*>(bound);
        *out = PointToLocal(phGuestPtr<const phMat44>(composite->m_pChildMatrices)[part], *out);
    }
}

} // namespace rage
