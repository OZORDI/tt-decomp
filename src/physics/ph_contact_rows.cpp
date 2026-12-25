/**
 * ph_contact_rows.cpp — rows of phContactSweeps: one contact or joint limit each,
 * solved against the copies of the two objects that it connects.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_contact_solver.hpp"

#include "../rage/animation/anim_math.hpp"
#include "ph_articulated_body.hpp"
#include "ph_collider_math.hpp"
#include "ph_field_access.hpp"
#include "ph_heap.hpp"

namespace rage {

namespace {

const phVec4 kZero = {0.0f, 0.0f, 0.0f, 0.0f};

// Directions of a contact.
const phVec4 kNormalAxis = {1.0f, 0.0f, 0.0f, 0.0f};      // @ 0x825D0010
const phVec4 kTangentialAxes = {0.0f, 1.0f, 1.0f, 0.0f};  // @ 0x825D0020

phVec4 Splat(float value) {
    return {value, value, value, value};
}

phVec4 Negate(const phVec4& v) {
    return kZero - v;
}

/** Turns three rows, w included, into columns and takes the first three of them. */
void Transpose(phMat44* matrix) {
    phTransposeRotation(matrix, *matrix);
}

/** Impulse that corrects the difference from the target velocity completely. */
phVec4 Correction(const phHoldRow& row, const phVec4& velocity) {
    return Negate(phToWorld(row.m_invResponse, velocity - row.m_target));
}

/** Body of `Solve` for the rows with friction. `correction` is the impulse that is wanted besides the present one. */
template <class Row> void SolveContact(Row* row, const phVec4& correction) {
    alignas(16) phVec4 total = correction - row->m_impulse;
    row->LimitImpulse(&total);
    alignas(16) const phVec4 change = total + row->m_impulse;
    row->Apply(&change);
    row->m_impulse = row->m_impulse - change;
}

template <class Row> void SolveHold(Row* row) {
    alignas(16) const phVec4 change = Correction(*row, row->GetVelocity());
    row->Apply(&change);
    row->m_impulse = row->m_impulse - change;
}

} // namespace

// ── Contacts of two objects without joints ───────────────────────────────────

/** phHoldRow::SetArm (phJoint3Dof_E680_2h) @ 0x822CE680 | size: 0x148 */
void phHoldRow::SetArm(int side, const phVec4* point, const phVec4* center, const phMat44* axes) {
    alignas(16) const phVec4 arm = *point - *center;
    for (int i = 0; i < 3; i++) {
        m_arms[side].row[i] = phCross3(arm, axes->row[i]);
    }
    Transpose(&m_arms[side]);
    m_axes = *axes;
    Transpose(&m_axes);
}

/** phHoldRow::SetAngular (phJoint3Dof_E7C8_2h) @ 0x822CE7C8 | size: 0x90 */
void phHoldRow::SetAngular(int side) {
    phMat44& arms = m_arms[side];
    for (int i = 0; i < 3; i++) {  // w stays
        arms.row[i].x = i == 0 ? 1.0f : 0.0f;
        arms.row[i].y = i == 1 ? 1.0f : 0.0f;
        arms.row[i].z = i == 2 ? 1.0f : 0.0f;
    }
    arms.row[3] = kZero;
    for (phVec4& row : m_axes.row) {
        row = kZero;
    }
}

/**
 * phHoldRow::GetVelocity (phSimulator_6E88_2h) @ 0x822D6E88 | size: 0x180
 * Velocity of the first object relative to the second along the axes.
 */
phVec4 phHoldRow::GetVelocity() const {
    const phSolverBody* a = Body(0);
    const phSolverBody* b = Body(1);
    return phToWorld(m_arms[0], a->m_angVelocity) - phToWorld(m_arms[1], b->m_angVelocity) +
           phToWorld(m_axes, a->m_velocity) - phToWorld(m_axes, b->m_velocity);
}

/** phHoldRow::Apply (phSimulator_7008_2h) @ 0x822D7008 | size: 0x1D0 */
void phHoldRow::Apply(const phVec4* impulse) {
    phSolverBody* a = Body(0);
    phSolverBody* b = Body(1);
    a->m_velocity = a->m_velocity + phToLocal(m_axes, phScale(*impulse, a->m_invMass));
    b->m_velocity = b->m_velocity - phToLocal(m_axes, phScale(*impulse, b->m_invMass));
    a->m_angVelocity = a->m_angVelocity + phToWorld(a->m_invInertia, phToLocal(m_arms[0], *impulse));
    b->m_angVelocity = b->m_angVelocity - phToWorld(b->m_invInertia, phToLocal(m_arms[1], *impulse));
}

/**
 * phHoldRow::GetResponse (phSimulator_9398) @ 0x822D9398 | size: 0x2D4
 * Change of the relative velocity for an impulse along each axis.
 */
void phHoldRow::GetResponse(phMat44* out) const {
    alignas(16) phMat44 moved[2] = {m_arms[0], m_arms[1]};
    Matrix_PreMultiply(&moved[0].row[0].x, &Body(0)->m_invInertia.row[0].x);
    Matrix_PreMultiply(&moved[1].row[0].x, &Body(1)->m_invInertia.row[0].x);

    // One matrix for both sides: phMatrix33_Multiply puts the old x of each row of the result into its w.
    alignas(16) phMat44 turning = {{g_phUnitAxes[0], g_phUnitAxes[1], g_phUnitAxes[2]}};
    for (int i = 0; i < 3; i++) {
        out->row[i] = phScale(g_phUnitAxes[i], Body(0)->m_invMass);
    }
    for (int side = 0; side < 2; side++) {
        alignas(16) phMat44 rows = m_arms[side];
        Transpose(&rows);
        phMatrix33_Multiply(&turning.row[0].x, &rows.row[0].x, &moved[side].row[0].x);
        for (int i = 0; i < 3; i++) {
            out->row[i] = out->row[i] + turning.row[i];
        }
    }
    for (int i = 0; i < 3; i++) {
        out->row[i] = out->row[i] + phScale(g_phUnitAxes[i], Body(1)->m_invMass);
    }
}

/** phHoldRow::Solve (phSimulator_76B0) @ 0x822D76B0 | size: 0xD4 */
void phHoldRow::Solve() {
    SolveHold(this);
}

/**
 * phContactRow::LimitImpulse (phSimulator_71D8_2h) @ 0x822D71D8 | size: 0x118
 *
 * Moves an impulse along the sliding direction onto the friction cone if it is
 * outside. There is no impulse if the objects would pull at each other.
 */
void phContactRow::LimitImpulse(phVec4* impulse) const {
    const float normal = phDot3(*impulse, m_normalResponse);
    alignas(16) const phVec4 tangential = phScale(*impulse, kTangentialAxes);
    const float length = phLengthFromSquare(phDot3(tangential, tangential));

    alignas(16) const phVec4 outward = tangential - phScale(kNormalAxis, m_friction * length);  // of the cone
    alignas(16) const phVec4 slide = *impulse - kNormalAxis * normal;
    const float excess = phDot3(outward, *impulse);
    const float back = excess > 0.0f ? phDivide3(phSplat(excess), phDot3(outward, slide)).x : 0.0f;
    *impulse = *impulse - slide * back;
    if (normal < 0.0f) {
        *impulse = kZero;
    }
    impulse->w = 0.0f;
}

/** phContactRow::Solve (phSimulator_72F0) @ 0x822D72F0 | size: 0x12C */
void phContactRow::Solve(const phVec4* relaxation) {
    SolveContact(this, phScale(Correction(*this, GetVelocity()), *relaxation));
}

// ── Contacts without friction ────────────────────────────────────────────────

/** phNormalRow::UpdateResponse (phSimulator_9670_2h) @ 0x822D9670 | size: 0x160 */
void phNormalRow::UpdateResponse() {
    float response = Body(0)->m_invMass.x + Body(1)->m_invMass.x;
    for (int side = 0; side < 2; side++) {
        alignas(16) const phVec4 moment = phCross3(m_arm[side], m_normal);
        response += phDot3(moment, phToWorld(Body(side)->m_invInertia, moment));
    }
    m_invResponse = kZero - phDivide3(phSplat(1.0f), response);
}

/** phNormalRow::Apply (phSimulator_7420_2hr) @ 0x822D7420 | size: 0x158 */
void phNormalRow::Apply(const phVec4* impulse) {
    alignas(16) const phVec4 vector = phScale(*impulse, m_normal);
    phSolverBody* a = Body(0);
    phSolverBody* b = Body(1);
    a->m_velocity = a->m_velocity + phScale(a->m_invMass, vector);
    b->m_velocity = b->m_velocity - phScale(b->m_invMass, vector);
    a->m_angVelocity = a->m_angVelocity + phToWorld(a->m_invInertia, phCross3(m_arm[0], vector));
    b->m_angVelocity = b->m_angVelocity - phToWorld(b->m_invInertia, phCross3(m_arm[1], vector));
}

/** phNormalRow::Solve (phSimulator_7578) @ 0x822D7578 | size: 0x134 */
void phNormalRow::Solve() {
    const phSolverBody* a = Body(0);
    const phSolverBody* b = Body(1);
    const float speed = phDot3(a->m_angVelocity, phCross3(m_arm[0], m_normal)) -
                        phDot3(b->m_angVelocity, phCross3(m_arm[1], m_normal)) + phDot3(a->m_velocity, m_normal) -
                        phDot3(b->m_velocity, m_normal);
    phVec4 change = phScale(Splat(speed) - m_target, m_invResponse);
    if (change.x - m_impulse.x < 0.0f) {
        change = m_impulse;
    }
    change.w = m_impulse.w;
    alignas(16) const phVec4 impulse = Splat(change.x);
    Apply(&impulse);
    m_impulse = m_impulse - change;
}

// ── Contacts of a link ───────────────────────────────────────────────────────

/** phLink_AddImpulseAt (phSimulator_7BA8) @ 0x822D7BA8 | size: 0x5C | `position` is relative to the collider's. */
void phLink_AddImpulseAt(const phArticulatedCollider* collider, int32_t part, const phVec4* position,
                         const phVec4* impulse) {
    alignas(16) const phLinkForce force = {*impulse, phCross3(*position, *impulse)};
    collider->Body()->AddTestImpulse(part, &force);
}

/** phLink_GetVelocityAt (phSimulator_7C08) @ 0x822D7C08 | size: 0x84 | After the impulses that were added. */
void phLink_GetVelocityAt(const phArticulatedCollider* collider, int32_t part, const phVec4* position, phVec4* out) {
    phArticulatedBody* body = collider->Body();
    body->PassTestImpulses(part);
    const phArticulatedLink* link = body->Link(part);
    const phSpatialVector motion = link->m_axisResponse[0] + link->m_motion;
    *out = phCross3(motion.m_angular, *position) + motion.m_linear;
}

namespace {

/** Velocity of the second object of a row for a link. */
phVec4 OtherVelocity(const phHoldRow& row) {
    return phToWorld(row.m_axes, row.Body(1)->m_velocity);
}

phVec4 OtherTurning(const phHoldRow& row) {
    return phToWorld(row.m_arms[1], row.Body(1)->m_angVelocity);
}

void ApplyToOther(phHoldRow* row, const phVec4& impulse) {
    phSolverBody* b = row->Body(1);
    b->m_velocity = b->m_velocity - phToLocal(row->m_axes, phScale(impulse, b->m_invMass));
    b->m_angVelocity = b->m_angVelocity - phToWorld(b->m_invInertia, phToLocal(row->m_arms[1], impulse));
}

/** m_invResponse = inverse of (linkResponse + that of the second object). */
void SumResponses(phHoldRow* row, const phMat44& linkResponse, const phVec4& invMass) {
    alignas(16) phMat44 moved = row->m_arms[1];
    Matrix_PreMultiply(&moved.row[0].x, &row->Body(1)->m_invInertia.row[0].x);
    alignas(16) phMat44 rows = row->m_arms[1];
    Transpose(&rows);
    alignas(16) phMat44 turning;
    phMatrix33_Multiply(&turning.row[0].x, &rows.row[0].x, &moved.row[0].x);
    for (int i = 0; i < 3; i++) {
        row->m_invResponse.row[i] = phScale(g_phUnitAxes[i], invMass) + turning.row[i] + linkResponse.row[i];
    }
}

} // namespace

/** phLinkContactRow::GetVelocity (phSimulator_97D0) @ 0x822D97D0 | size: 0x14C */
phVec4 phLinkContactRow::GetVelocity() const {
    alignas(16) phVec4 velocity;
    phLink_GetVelocityAt(Collider(0), m_part, &m_position, &velocity);
    return phToWorld(m_axes, velocity) - OtherVelocity(*this) - OtherTurning(*this);
}

/** phLinkContactRow::Apply (phSimulator_9920) @ 0x822D9920 | size: 0x174 */
void phLinkContactRow::Apply(const phVec4* impulse) {
    ApplyToOther(this, *impulse);
    alignas(16) const phVec4 vector = phToLocal(m_axes, *impulse);
    phLink_AddImpulseAt(Collider(0), m_part, &m_position, &vector);
}

/** phLinkContactRow::SetResponse (phSimulator_9A98) @ 0x822D9A98 | size: 0x214 */
void phLinkContactRow::SetResponse(const phMat44* linkResponse) {
    SumResponses(this, *linkResponse, Body(1)->m_invMass);
    m_normalResponse = m_invResponse.row[0] * (1.0f / m_invResponse.row[0].x);
    phMatrix33_InvertPositive(&m_invResponse.row[0].x, 4);
}

/** phLinkContactRow::Solve (phSimulator_7788) @ 0x822D7788 | size: 0x110 */
void phLinkContactRow::Solve() {
    SolveContact(this, Correction(*this, GetVelocity()));
}

/** phLinkPairRow::GetVelocity (phSimulator_9CB0) @ 0x822D9CB0 | size: 0x104 */
phVec4 phLinkPairRow::GetVelocity() const {
    alignas(16) phVec4 velocity[2];
    for (int side = 0; side < 2; side++) {
        phLink_GetVelocityAt(Collider(side), m_part[side], &m_position[side], &velocity[side]);
    }
    return phToWorld(m_axes, velocity[0]) - phToWorld(m_axes, velocity[1]);
}

/** phLinkPairRow::Apply (phSimulator_9DB8) @ 0x822D9DB8 | size: 0x108 */
void phLinkPairRow::Apply(const phVec4* impulse) {
    alignas(16) const phVec4 vector = phToLocal(m_axes, *impulse);
    phLink_AddImpulseAt(Collider(0), m_part[0], &m_position[0], &vector);
    alignas(16) const phVec4 opposite = Negate(vector);
    phLink_AddImpulseAt(Collider(1), m_part[1], &m_position[1], &opposite);
}

/** phLinkPairRow::Solve (phSimulator_7898) @ 0x822D7898 | size: 0x110 */
void phLinkPairRow::Solve() {
    SolveContact(this, Correction(*this, GetVelocity()));
}

/** phLinkHoldRow::GetVelocity (phSimulator_A120) @ 0x822DA120 | size: 0x1AC */
phVec4 phLinkHoldRow::GetVelocity() const {
    alignas(16) phVec4 velocity;
    if (m_isAngular) {
        phArticulatedBody* body = Collider(0)->Body();
        body->PassTestImpulses(m_part);
        const phArticulatedLink* link = body->Link(m_part);
        velocity = link->m_axisResponse[0].m_angular + link->m_motion.m_angular;
    } else {
        phLink_GetVelocityAt(Collider(0), m_part, &m_position, &velocity);
        velocity = phToWorld(m_axes, velocity);
    }
    return velocity - OtherVelocity(*this) - OtherTurning(*this);
}

/** phLinkHoldRow::Apply (phSimulator_A2D0) @ 0x822DA2D0 | size: 0x1A0 */
void phLinkHoldRow::Apply(const phVec4* impulse) {
    ApplyToOther(this, *impulse);
    if (m_isAngular) {
        alignas(16) const phLinkForce force = {kZero, *impulse};
        Collider(0)->Body()->AddTestImpulse(m_part, &force);
    } else {
        alignas(16) const phVec4 vector = phToLocal(m_axes, *impulse);
        phLink_AddImpulseAt(Collider(0), m_part, &m_position, &vector);
    }
}

/** phLinkHoldRow::SetResponse (phSimulator_A470) @ 0x822DA470 | size: 0x204 */
void phLinkHoldRow::SetResponse(const phMat44* linkResponse) {
    SumResponses(this, *linkResponse, m_isAngular ? kZero : Body(1)->m_invMass);
    phMatrix33_InvertPositive(&m_invResponse.row[0].x, 4);
}

/** phLinkHoldRow::Solve (phSimulator_7AC8) @ 0x822D7AC8 | size: 0xD4 */
void phLinkHoldRow::Solve() {
    SolveHold(this);
}

/** phLimitRow::Solve (phSimulator_79A8) @ 0x822D79A8 | size: 0x120 */
void phLimitRow::Solve() {
    const phArticulatedCollider* collider = Collider(0);
    phArticulatedBody* body = collider->Body();
    const int32_t joint = collider->m_dofJoint[m_dof];
    const int32_t dof = collider->m_dofIndex[m_dof];

    phVec4 change = phScale(Negate(Splat(body->GetTestLimitSpeed(joint, dof))) - m_target, m_invResponse);
    if (change.x - m_impulse.x < 0.0f) {
        change.x = m_impulse.x;
    }
    change.w = m_impulse.w;
    body->AddTestLimitImpulse(joint, dof, -change.x);
    m_impulse = m_impulse - change;
}

// ── Growing arrays ───────────────────────────────────────────────────────────

/** phHoldRow::Copy (phJoint3Dof_61C8_g) @ 0x822D61C8 | size: 0x13C */
void phHoldRow::Copy(const phHoldRow& other) {
    m_impulse = other.m_impulse;
    m_target = other.m_target;
    m_size = other.m_size;
    m_pObject[0] = other.m_pObject[0];
    m_pObject[1] = other.m_pObject[1];
    m_invResponse = other.m_invResponse;
    m_arms[0] = other.m_arms[0];
    m_arms[1] = other.m_arms[1];
    m_axes = other.m_axes;
}

namespace {

void CopyRow(phLinkContactRow* out, const phLinkContactRow& row) {
    out->Copy(row);
    out->m_normalResponse = row.m_normalResponse;
    out->m_friction = row.m_friction;
    out->m_position = row.m_position;
    out->m_part = row.m_part;
}

void CopyRow(phLinkPairRow* out, const phLinkPairRow& row) {
    out->Copy(row);
    out->m_normalResponse = row.m_normalResponse;
    out->m_friction = row.m_friction;
    out->m_position[0] = row.m_position[0];
    out->m_position[1] = row.m_position[1];
    out->m_part[0] = row.m_part[0];
    out->m_part[1] = row.m_part[1];
}

void CopyRow(phLimitRow* out, const phLimitRow& row) {
    out->m_impulse = row.m_impulse;
    out->m_target = row.m_target;
    out->m_size = row.m_size;
    out->m_pObject[0] = row.m_pObject[0];
    out->m_pObject[1] = row.m_pObject[1];
    out->m_reservedVectors[0] = row.m_reservedVectors[0];
    out->m_reservedVectors[1] = row.m_reservedVectors[1];
    out->m_response = row.m_response;
    out->m_invResponse = row.m_invResponse;
    out->m_dof = row.m_dof;
}

template <class Row> Row* AppendRow(phGuestArray<Row>* rows) {
    if (rows->m_count == rows->m_capacity) {
        rows->m_capacity += phSweepRow::ROOM_STEP;
        Row* moved = phSweepRows_Allocate<Row>(rows->m_capacity);
        for (int i = 0; i < rows->m_count; i++) {
            CopyRow(&moved[i], (*rows)[i]);
        }
        if (rows->m_pData != 0) {
            phHeap_Free(rows->m_pData);
        }
        rows->m_pData = AddressOf(moved);
    }
    return &(*rows)[rows->m_count++];
}

} // namespace

/** phLinkContactRows_Append (phJoint3Dof_5BC0_g) @ 0x822D5BC0 | size: 0x184 */
phLinkContactRow* phLinkContactRows_Append(phGuestArray<phLinkContactRow>* rows) {
    return AppendRow(rows);
}

/** phLinkPairRows_Allocate (phJoint3Dof_5D48_h) @ 0x822D5D48 | size: 0xDC | Memory for an array that has none yet. */
void phLinkPairRows_Allocate(phGuestArray<phLinkPairRow>* rows, uint32_t count) {
    rows->m_pData = count != 0 ? AddressOf(phSweepRows_Allocate<phLinkPairRow>(count)) : 0;
    rows->m_capacity = static_cast<uint16_t>(count);
}

/** phLinkPairRows_Append (phJoint3Dof_5E28_g) @ 0x822D5E28 | size: 0x1DC */
phLinkPairRow* phLinkPairRows_Append(phGuestArray<phLinkPairRow>* rows) {
    return AppendRow(rows);
}

/** phLimitRows_Append (phJoint3Dof_6008_g) @ 0x822D6008 | size: 0x1BC */
phLimitRow* phLimitRows_Append(phGuestArray<phLimitRow>* rows) {
    return AppendRow(rows);
}

// ── All rows ─────────────────────────────────────────────────────────────────

/**
 * phContactSweeps::ClearRows (phJoint3Dof_E858_h) @ 0x822CE858 | size: 0xE4
 * Empties the arrays and forgets the memory of those without room.
 */
void phContactSweeps::ClearRows() {
    phGuestArray<uint8_t>* arrays = reinterpret_cast<phGuestArray<uint8_t>*>(this);
    for (uint32_t i = 0; i < sizeof(*this) / sizeof(*arrays) - 1; i++) {
        if (arrays[i].m_capacity == 0) {
            arrays[i].m_pData = 0;
        }
        arrays[i].m_count = 0;
    }
}

/** phContactSweeps::ClearImpulses (phSimulator_9EC0_fw) @ 0x822D9EC0 | size: 0x260 */
void phContactSweeps::ClearImpulses() {
    for (int i = 0; i < m_linkContacts.m_count; i++) {
        m_linkContacts[i].Collider(0)->Body()->ClearTestImpulses();
    }
    for (int i = 0; i < m_linkPairs.m_count; i++) {
        m_linkPairs[i].Collider(0)->Body()->ClearTestImpulses();
        m_linkPairs[i].Collider(1)->Body()->ClearTestImpulses();
    }
    for (int i = 0; i < m_linkHolds.m_count; i++) {
        m_linkHolds[i].Collider(0)->Body()->ClearTestImpulses();
    }
    for (int i = 0; i < m_limits.m_count; i++) {
        m_limits[i].Collider(0)->Body()->ClearTestImpulses();
    }

    for (int i = 0; i < m_holds.m_count; i++) {
        m_holds[i].m_impulse = kZero;
    }
    for (int i = 0; i < m_contacts.m_count; i++) {
        m_contacts[i].m_impulse = kZero;
    }
    for (int i = 0; i < m_normals.m_count; i++) {
        m_normals[i].m_impulse = kZero;
    }
    for (int i = 0; i < m_linkContacts.m_count; i++) {
        m_linkContacts[i].m_impulse = kZero;
    }
    for (int i = 0; i < m_linkPairs.m_count; i++) {
        m_linkPairs[i].m_impulse = kZero;
    }
    for (int i = 0; i < m_linkHolds.m_count; i++) {
        m_linkHolds[i].m_impulse = kZero;
    }
    for (int i = 0; i < m_limits.m_count; i++) {
        m_limits[i].m_impulse = kZero;
    }
}

namespace {

template <class Row> void SolveAll(const phGuestArray<Row>& rows) {
    for (int i = 0; i < rows.m_count; i++) {
        rows[i].Solve();
    }
}

} // namespace

/**
 * phContactSweeps::Solve (phSimulator_A678_2h) @ 0x822DA678 | size: 0x16C
 * The first argument is the number of sweeps in one caller, but it is not read.
 */
void phContactSweeps::Solve(int /*unused*/, float relaxation) {
    enum { SWEEP_COUNT = 16 };

    alignas(16) const phVec4 relaxations = {relaxation, relaxation, relaxation, 0.0f};
    ClearImpulses();
    for (int sweep = 0; sweep < SWEEP_COUNT; sweep++) {
        SolveAll(m_holds);
        for (int i = 0; i < m_contacts.m_count; i++) {
            m_contacts[i].Solve(&relaxations);
        }
        SolveAll(m_normals);
        SolveAll(m_linkContacts);
        SolveAll(m_linkPairs);
        SolveAll(m_linkHolds);
        SolveAll(m_limits);
    }
}

} // namespace rage
