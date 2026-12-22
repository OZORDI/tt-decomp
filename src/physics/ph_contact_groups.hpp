/**
 * ph_contact_groups.hpp — contacts of a simulation step, sorted into groups of
 * objects that touch, and the point constraints between objects.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The two classes have no names in the binary; phContact and phContactGroups
 * describe what they do.
 */
#pragma once

#include <stdint.h>

#include "ph_bound_layout.hpp"
#include "ph_world.hpp"

namespace rage {

/** One contact, side 0 being an object with a collider. */
struct phContact {
    enum Type {
        TYPE_IMPACT = 0,   // the objects bounce apart
        TYPE_HOLD = 1,     // the points stay together: no friction limit, and it may pull
        TYPE_ANGULAR = 3,  // like TYPE_HOLD for the rotation of the objects
    };

    uint32_t m_pNext;             // +0x00
    uint32_t m_pPrevious;         // +0x04
    uint32_t m_pInst[2];          // +0x08 — phInst; the second may be 0
    phVec4   m_position[2];       // +0x10
    phVec4   m_normal;            // +0x30
    phVec4   m_impulse;           // +0x40
    phVec4   m_relativeVelocity;  // +0x50
    int32_t  m_part[2];           // +0x60
    int32_t  m_element[2];        // +0x68
    uint32_t m_kind;              // +0x70 — phImpact::m_kind
    float    m_friction;          // +0x74
    float    m_restitution;       // +0x78
    float    m_depth;             // +0x7C
    int32_t  m_type;              // +0x80 — argument of phContactGroups::Add
    uint8_t  m_isCurrent;         // +0x84 — made or found again in this step
    uint8_t  _pad85[0x0B];

    void Init(void* instanceA, void* instanceB, const phImpact* impact, int32_t type);         // @ 0x822DE868
    bool UpdateIfSame(const phImpact* impact, const void* instanceA, const void* instanceB);  // @ 0x822DEDC0
    bool IsAngular() const;                                                                    // @ 0x822CE660
    void ApplyImpulse() const;                                                                 // @ 0x822DEB40
    void ApplyPush(float timeStep, const phVec4* push) const;                                  // @ 0x822DEC28

    phCollider* FirstCollider() const;                                                         // @ 0x822DE7C0
    phCollider* SecondCollider() const;                                                        // @ 0x822DE810
    phContact*  Next() const { return phGuestPtr<phContact>(m_pNext); }
};
static_assert(sizeof(phContact) == 0x90, "phContact");

/** Holds a point of one object to a point of another, or to a fixed one. */
struct phPointConstraint {
    uint32_t m_pInst[2];          // +0x00 — the first is null while it is in the pool, where this is the next one
    uint8_t  m_unk08[8];
    phVec4   m_unk10;             // +0x10 — starts as an identity quaternion, as the next
    phVec4   m_unk20;             // +0x20
    phVec4   m_localPoint;        // +0x30 — in the first object (of its part 0 if it is a composite)
    phVec4   m_target;            // +0x40
    phVec4   m_unk50;             // +0x50 — copies of m_target at first
    phVec4   m_unk60;             // +0x60
    float    m_length;            // +0x70 — from the point to the target at first
    float    m_unk74;             // +0x74 — 0.6
    float    m_unk78;             // +0x78 — 60
    float    m_unk7C[4];          // +0x7C
    int32_t  m_unk8C;             // +0x8C
    int32_t  m_unk90;             // +0x90
    int32_t  m_unk94;             // +0x94 — 1
    int32_t  m_unk98;             // +0x98
    uint8_t  m_unk9C;             // +0x9C — 1
    uint8_t  m_unk9D;             // +0x9D
    uint8_t  _pad9E[2];
    int32_t  m_unkA0;             // +0xA0 — -1 from AddPointConstraint
};
PH_CHECK_OFFSET(phPointConstraint, m_localPoint, 0x30);
PH_CHECK_OFFSET(phPointConstraint, m_unkA0, 0xA0);

/** Header of the memory for the point constraints; free ones form a list. */
struct phConstraintPool {
    uint8_t  m_unk00[6];
    uint16_t m_freeCount;         // +0x06
    uint8_t  m_unk08[4];
    uint32_t m_pFree;             // +0x0C
};

struct phContactProblem;

struct phContactGroups {
    enum {
        MAX_PARTS = 0x80,
        MAX_CONTACTS = 0x800,
        MAX_GROUPS = 0x200,
        MAX_CONTACTS_PER_GROUP = 0xFF,
        WORK_MEMORY_SIZE = 0x19000,
    };

    uint32_t m_pContacts;         // +0x00 — phContact[MAX_CONTACTS]
    uint32_t m_pGroups;           // +0x04 — first contact of each group; sorted by the first object's index
    uint32_t m_pSorted[2];        // +0x08 — phContact*[MAX_CONTACTS], group after group; each group sorted by the
                                  //         address of the first and of the second object
    uint32_t m_pFreeContacts;     // +0x10
    uint32_t m_pLastContact;      // +0x14 — where Add starts to search
    int32_t  m_lastGroup;         // +0x18
    uint32_t m_pGroupSizes;       // +0x1C
    int32_t  m_groupCount;        // +0x20
    uint32_t m_pGroupNumbers;     // +0x24 — int32_t[MAX_GROUPS]; Solve writes the index of each group
    uint32_t m_pWorkMemory;       // +0x28
    uint32_t m_workMemorySize;    // +0x2C
    int32_t  m_addedCount;        // +0x30 — contacts added in this step
    uint8_t  m_unk34[4];
    uint32_t m_pConstraintPool;   // +0x38 — phConstraintPool, may be null
    uint32_t m_pConstraints;      // +0x3C — the active phPointConstraint*
    int32_t  m_constraintCount;   // +0x40

    phContactGroups* Construct();                                       // @ 0x822CE940
    void       Clear();                                                 // @ 0x822CEB48

    phContact* TakeContact();                                           // @ 0x822D54D0
    int32_t    FindGroup(const void* instance) const;                   // @ 0x822D55A0
    bool       Insert(phContact* contact, int32_t group);               // @ 0x822D5648
    phContact* Add(void* instanceA, void* instanceB, const phImpact* impact, int32_t type);  // @ 0x822D5710
    bool       ReplaceInstance(const void* instance, int32_t part, void* newInstance, int32_t newPart);  // @ 0x822D5A80

    bool               ReleaseConstraint(phPointConstraint* constraint);  // @ 0x822D4B50
    phPointConstraint* TakeConstraint();                                // @ 0x822D4BD8
    phPointConstraint* AddPointConstraint(const phVec4* target, const phVec4* point, void* instance, int32_t part,
                                          float unknown);               // @ 0x822D4D08

    void Solve(float timeStep, phContactProblem* problems);             // @ 0x822CFBF0
    void SolvePushes(float timeStep, phContactProblem* problems);       // @ 0x822D08E8

    uint32_t* Groups() const { return phGuestPtr<uint32_t>(m_pGroups); }
    int32_t*  GroupSizes() const { return phGuestPtr<int32_t>(m_pGroupSizes); }
    uint32_t* Sorted(int side) const { return phGuestPtr<uint32_t>(m_pSorted[side]); }
    phContact* Group(int32_t group) const { return phGuestPtr<phContact>(Groups()[group]); }

private:
    void Unlink(phContact* contact, int32_t group);

    bool    ApplySolution(int32_t group, phContactProblem* problem);    // @ 0x822D4680
    static void ReportImpulses(const phFunctor& functor, const uint32_t* sorted, int32_t count, int side);
    static void ApplyImpulseTo(const phContact& contact, uint32_t instance, phCollider* collider, const phVec4& impulse);
    void    Free(phContact* contact);
    void    RemoveEmptyGroups();
    bool    BreakInstances(phContact* first, phVec4* impulses);         // @ 0x822D4E10
    int32_t CollectImpulses(phContact* first, const phVec4* impulses, uint32_t* instances,
                            phVec4 (*partImpulses)[MAX_PARTS]);         // @ 0x822D51B8
};
/** Takes a contact out of its group. The original has this code in every caller. */
inline void phContactGroups::Unlink(phContact* contact, int32_t group) {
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

PH_CHECK_OFFSET(phContactGroups, m_addedCount, 0x30);
PH_CHECK_OFFSET(phContactGroups, m_constraintCount, 0x40);

/** Position of a world point relative to an instance, or to its part if the bound is a composite. */
void phInst_ToPartSpace(void* unused, const phVec4* point, const void* instance, int32_t part, phVec4* out);  // @ 0x822D8D88

} // namespace rage
