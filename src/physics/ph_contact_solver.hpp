/**
 * ph_contact_solver.hpp — the equations for the impulses at the contacts of one
 * group, and the two ways to solve them. Private to src/physics.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The dense way fills a phConstraintSolver with the response of every contact
 * to every other one. The other way, phContactSweeps, keeps only the response
 * of each contact to itself and moves copies of the objects. The game never
 * turns it on: nothing writes g_phUseContactSweeps.
 *
 * In both, impulses act on the first object along the axes of the contact
 * (normal and two tangents), and the solution has the sign turned.
 */
#pragma once

#include "ph_articulated_collider.hpp"
#include "ph_constraint_solver.hpp"
#include "ph_contact_groups.hpp"
#include "ph_field_access.hpp"
#include "ph_heap.hpp"

extern "C" void* rage_Alloc(uint32_t byteCount);  // operator new @ 0x820DEC88

namespace rage {

/** Copy of the motion of an object without joints. */
struct phSolverBody {
    phVec4  m_velocity;     // +0x00
    phVec4  m_angVelocity;  // +0x10
    phVec4  m_invMass;      // +0x20
    phMat44 m_invInertia;   // +0x30
};
static_assert(sizeof(phSolverBody) == 0x70, "phSolverBody");

// ── Rows of phContactSweeps ──────────────────────────────────────────────────
//
// Contact, for one with friction; Hold, for one without limits; Link, where the
// first object is a link of an articulated body; LinkPair, where both are.

/** Start of every row. */
struct phSweepRow {
    enum { ROOM_STEP = 16 };  // by which full arrays grow

    phVec4   m_impulse;     // +0x00 — with the sign turned
    phVec4   m_target;      // +0x10 — relative velocity to reach
    uint16_t m_size;        // +0x20 — bytes of the row
    uint8_t  _pad22[2];
    uint32_t m_pObject[2];  // +0x24 — phSolverBody, or phArticulatedCollider where the row is for a link
    uint8_t  _pad2C[4];

    phSolverBody*          Body(int side) const { return phGuestPtr<phSolverBody>(m_pObject[side]); }
    phArticulatedCollider* Collider(int side) const { return phGuestPtr<phArticulatedCollider>(m_pObject[side]); }
};
static_assert(sizeof(phSweepRow) == 0x30, "phSweepRow");

/** A row for three directions: the axes of the contact. */
struct phHoldRow : phSweepRow {
    phMat44 m_invResponse;  // +0x30 — impulse for a change of the relative velocity
    phMat44 m_arms[2];      // +0x70 — moment of the impulse along each axis, in columns
    phMat44 m_axes;         // +0xF0 — of the contact, in columns

    /** Makes the arms of one object, and the axes. @ 0x822CE680 */
    void SetArm(int side, const phVec4* point, const phVec4* center, const phMat44* axes);
    /** The same for a contact that only turns: no axes, and the moment is the impulse. @ 0x822CE7C8 */
    void SetAngular(int side);

    phVec4 GetVelocity() const;                       // @ 0x822D6E88
    void Apply(const phVec4* impulse);                // @ 0x822D7008
    void GetResponse(phMat44* out) const;             // @ 0x822D9398
    void Solve();                                     // @ 0x822D76B0
    void Copy(const phHoldRow& other);                // @ 0x822D61C8
};
static_assert(sizeof(phHoldRow) == 0x130, "phHoldRow");

struct phContactRow : phHoldRow {
    phVec4 m_normalResponse;  // +0x130 — velocity along the normal for impulses, relative to that for the normal one
    phVec4 m_friction;        // +0x140 — splat

    void LimitImpulse(phVec4* impulse) const;         // @ 0x822D71D8
    void Solve(const phVec4* relaxation);             // @ 0x822D72F0
};
static_assert(sizeof(phContactRow) == 0x150, "phContactRow");

/** Contact without friction, solved along the normal only. The original reads no m_size here. */
struct phNormalRow : phSweepRow {
    phVec4 m_arm[2];        // +0x30 — contact point relative to the centre of mass
    phVec4 m_normal;        // +0x50
    phVec4 m_invResponse;   // +0x60 — negative

    void UpdateResponse();                            // @ 0x822D9670
    void Apply(const phVec4* impulse);                // @ 0x822D7420
    void Solve();                                     // @ 0x822D7578
};
static_assert(sizeof(phNormalRow) == 0x70, "phNormalRow");

struct phLinkContactRow : phContactRow {
    phVec4  m_position;     // +0x150 — contact point relative to the collider's position
    int32_t m_part;         // +0x160
    uint8_t _pad164[0x0C];

    phVec4 GetVelocity() const;                       // @ 0x822D97D0
    void Apply(const phVec4* impulse);                // @ 0x822D9920
    void SetResponse(const phMat44* linkResponse);    // @ 0x822D9A98
    void Solve();                                     // @ 0x822D7788
};
static_assert(sizeof(phLinkContactRow) == 0x170, "phLinkContactRow");

struct phLinkPairRow : phContactRow {
    phVec4  m_position[2];  // +0x150
    int32_t m_part[2];      // +0x170
    uint8_t _pad178[8];

    phVec4 GetVelocity() const;                       // @ 0x822D9CB0
    void Apply(const phVec4* impulse);                // @ 0x822D9DB8
    void Solve();                                     // @ 0x822D7898
};
static_assert(sizeof(phLinkPairRow) == 0x180, "phLinkPairRow");

struct phLinkHoldRow : phHoldRow {
    phVec4  m_position;     // +0x130
    int32_t m_part;         // +0x140
    uint8_t m_isAngular;    // +0x144
    uint8_t _pad145[0x0B];

    phVec4 GetVelocity() const;                       // @ 0x822DA120
    void Apply(const phVec4* impulse);                // @ 0x822DA2D0
    void SetResponse(const phMat44* linkResponse);    // @ 0x822DA470
    void Solve();                                     // @ 0x822D7AC8
};
static_assert(sizeof(phLinkHoldRow) == 0x150, "phLinkHoldRow");

/** Limit of a joint. */
struct phLimitRow : phSweepRow {
    phVec4  m_unk30[2];     // +0x30
    phVec4  m_response;     // +0x50
    phVec4  m_invResponse;  // +0x60 — negative
    int32_t m_dof;          // +0x70 — index for phArticulatedCollider
    uint8_t _pad74[0x0C];

    void Solve();                                     // @ 0x822D79A8
};
static_assert(sizeof(phLimitRow) == 0x80, "phLimitRow");

/** Solves one row after the other, again and again (Gauss-Seidel). */
struct phContactSweeps {
    phGuestArray<phContactRow>     m_contacts;      // +0x00
    phGuestArray<phHoldRow>        m_holds;         // +0x08
    phGuestArray<phNormalRow>      m_normals;       // +0x10
    phGuestArray<phLinkContactRow> m_linkContacts;  // +0x18
    phGuestArray<phLinkPairRow>    m_linkPairs;     // +0x20
    phGuestArray<phLinkHoldRow>    m_linkHolds;     // +0x28
    phGuestArray<phLimitRow>       m_limits;        // +0x30
    phGuestArray<phSolverBody>     m_bodies;        // +0x38
    phGuestArray<int32_t>          m_bodyIndices;   // +0x40 — level index of each body; the first body does not move

    void ClearRows();                                 // @ 0x822CE858
    void ClearImpulses();                             // @ 0x822D9EC0
    void Solve(int unused, float relaxation);         // @ 0x822DA678
};
static_assert(sizeof(phContactSweeps) == 0x48, "phContactSweeps");

void phLink_AddImpulseAt(const phArticulatedCollider* collider, int32_t part, const phVec4* position,
                         const phVec4* impulse);           // @ 0x822D7BA8
void phLink_GetVelocityAt(const phArticulatedCollider* collider, int32_t part, const phVec4* position,
                          phVec4* out);                    // @ 0x822D7C08

/** Memory for `count` rows, whose m_size is set. */
template <class Row> Row* phSweepRows_Allocate(uint32_t count) {
    Row* rows = static_cast<Row*>(rage_Alloc(phHeap_ArraySize(count, sizeof(Row))));
    if (rows != nullptr) {
        for (int32_t i = 0; i < static_cast<int32_t>(count); i++) {
            rows[i].m_size = sizeof(Row);
        }
    }
    return rows;
}

phLinkContactRow* phLinkContactRows_Append(phGuestArray<phLinkContactRow>* rows);           // @ 0x822D5BC0
void              phLinkPairRows_Allocate(phGuestArray<phLinkPairRow>* rows, uint32_t count);  // @ 0x822D5D48
phLinkPairRow*    phLinkPairRows_Append(phGuestArray<phLinkPairRow>* rows);                 // @ 0x822D5E28
phLimitRow*       phLimitRows_Append(phGuestArray<phLimitRow>* rows);                       // @ 0x822D6008

// ── The problem of one group ─────────────────────────────────────────────────

/** One for each group, in memory of phSimulator::PostUpdate. Rows: three per contact, then one per joint limit. */
struct phContactProblem {
    enum { MAX_COLLIDERS = 12 };

    phConstraintSolver m_rows;                   // +0x00
    uint32_t m_pColliders[MAX_COLLIDERS];        // +0x30 — the phArticulatedColliders of the group. The size is that of the gap
    uint32_t m_pAxes;                            // +0x60 — phMat44 for each contact: normal and two tangents
    float    m_impulseScale;                     // +0x64 — 1 plus the average restitution
    int32_t  m_limitCount;                       // +0x68
    int32_t  m_colliderCount;                    // +0x6C
    int32_t  m_firstContact;                     // +0x70 — in the sorted lists of phContactGroups
    uint32_t m_pContacts;                        // +0x74 — the first one
    int32_t  m_contactCount;                     // +0x78
    float    m_timeStep;                         // +0x7C
    float    m_invTimeStep;                      // +0x80
    uint32_t m_pSweeps;                          // +0x84 — phContactSweeps, or 0 for the dense way
    uint32_t m_pArticulatedCounts;               // +0x88 — uint16_t for each contact: objects that are articulated

    phMat44*         Axes(int contact) const { return phGuestPtr<phMat44>(m_pAxes) + contact; }
    phContactSweeps* Sweeps() const { return phGuestPtr<phContactSweeps>(m_pSweeps); }
    phArticulatedCollider* Collider(int index) const { return phGuestPtr<phArticulatedCollider>(m_pColliders[index]); }
};
PH_CHECK_OFFSET(phContactProblem, m_pAxes, 0x60);
static_assert(sizeof(phContactProblem) == 0x8C, "phContactProblem");

/** Fills the dense system. @ 0x822D1A58 */
void phContactGroups_BuildRows(phContactGroups* contacts, phContact* first, int32_t count, float timeStep,
                               float invTimeStep, phContactProblem* problem, bool isNew);
/** Fills the rows of the sweeps. @ 0x822D30E8 */
void phContactGroups_BuildSweeps(phContactGroups* contacts, phContact* first, int32_t count, float timeStep,
                                 float invTimeStep, phContactProblem* problem);
/** Lists the contacts by the first and by the second object. @ 0x822D1908 */
void phContactGroups_SortContacts(phContactGroups* contacts, phContact* first, int32_t count, phContactProblem* problem);
/** Lists the articulated colliders and counts the contacts with one and with two of them. @ 0x822D2C98 */
void phContactGroups_CountArticulated(phContactGroups* contacts, const phContact* first, int32_t* colliderCount,
                                      int32_t* oneCount, int32_t* twoCount, uint32_t* colliders, uint16_t* counts);
/** Copies the impulses of the sweeps to the solution. @ 0x822CF6A0 */
void phContactProblem_StoreSweeps(const phContact* first, phContactProblem* problem, bool isForPushes);

/** out = axesA * response * transpose(axesB), transposed. @ 0x822CECA0 */
void phResponse_ToContactAxes(const phMat44* response, const phMat44* axesA, const phMat44* axesB, phMat44* out);

} // namespace rage

extern void* g_phSimulatorPtr;              // @ 0x825F5BD0
extern void* g_pPhLevel;                    // @ 0x826065E4  the physics level
extern uint8_t  g_phUseContactSweeps;       // @ 0x8260659B
extern float    g_phNearlyStillDistance;    // @ 0x825C48E0  penetration that is left alone
extern float    g_phLimitSlack;             // @ 0x825C48E4  the same for joint limits

namespace rage {

/** Collider of side 0 or 1 of a contact, or null. The original has this code in most places. */
inline phCollider* phContact_GetCollider(const phContact& contact, int side) {
    const void* instance = phGuestPtr(contact.m_pInst[side]);
    if (side == 1 && instance == nullptr) {
        return nullptr;
    }
    return static_cast<phSimulator*>(g_phSimulatorPtr)->GetCollider(FieldAt<uint16_t>(instance, 0x08));
}

/** Side of the contact where the instance is hit, taking the parts into account if both sides are the same. */
inline phVec4 phContact_PositionOn(const phContact& contact, uint32_t instance) {
    const bool isFirst = instance == contact.m_pInst[0];
    const int32_t part = isFirst ? contact.m_part[0] : contact.m_part[1];
    return contact.m_position[isFirst && part == contact.m_part[0] ? 0 : 1];
}

inline bool phCollider_IsArticulated(void* collider) {
    return phGuestVCall<44, bool>(collider);
}

} // namespace rage
