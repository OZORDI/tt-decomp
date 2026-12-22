/**
 * ph_collider.cpp — rage::phCollider, the moving state of an active instance.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Forces and impulses are collected during a step; pushes move the object
 * without changing its velocity.
 */

#include "ph_archetype_internal.hpp"
#include "ph_collider_math.hpp"
#include "ph_field_access.hpp"
#include "ph_physics.hpp"

#include "game/ball/pong_ball_internal.hpp"  // pongPhysCollider: velocity limits

void Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right);  // @ 0x820C3BC8, in ph_joints.cpp
void Matrix_FromUnitAxisAngle(phMat44* matrix, float angle, const float* axis);  // @ 0x820C40A8, in ph_bound_misnamed.cpp

/**
 * phVec4_AccumulatePush @ 0x8223ACB0 | size: 0x7C (was phBoundCapsule_ACB0_p45)
 *
 * Adds only the part of a push that the total does not already contain in the
 * push's direction. A push against the total is added in full.
 */
void phVec4_AccumulatePush(phVec4* total, const phVec4* push) {
    const float along = phDot3(*total, *push);
    if (along <= 0.0f) {
        *total = *total + *push;
        return;
    }
    const float lengthSq = phDot3(*push, *push);
    if (lengthSq > along) {
        *total = *total + *push * (1.0f - along / lengthSq);
    }
}

namespace rage {

namespace {

const phVec4 kZero = {0.0f, 0.0f, 0.0f, 0.0f};
const float  kMinTurnSq = 1e-12f;  // @ 0x82079C58

void SetIdentity(phMat44* matrix) {
    for (int i = 0; i < 3; i++) {
        matrix->row[i].x = i == 0 ? 1.0f : 0.0f;  // w stays
        matrix->row[i].y = i == 1 ? 1.0f : 0.0f;
        matrix->row[i].z = i == 2 ? 1.0f : 0.0f;
    }
    matrix->row[3] = kZero;
}

} // namespace

/** phCollider::Reset @ 0x822CABE0 | size: 0x144 | slot 1 */
void phCollider::Reset() {
    SetIdentity(&m_matrix);
    m_unk1A0 = kZero;
    phGuestVCall<2>(this);
    if (m_pInstance != 0) {
        phGuestVCall<7>(this);
    } else {
        SetIdentity(&m_lastMatrix);
    }

    m_maxPushSq = 0.0f;
    m_unk1BC = 0;
    m_pMaxPushInstance = 0;
    m_unk1B8 = 0;
    m_unk1C0 = 0;
    if (m_pSleep != 0) {
        void* sleep = phGuestPtr(m_pSleep);
        FieldAt<uint8_t>(sleep, 0x14) = 0;
        FieldAt<int32_t>(sleep, 0x0C) = 13;
        FieldAt<int32_t>(sleep, 0x10) = 18;
        phGuestVCall<1>(sleep);
    }
}

/** phCollider::Freeze @ 0x822CAD28 | size: 0x50 | slot 2 — stops all motion */
void phCollider::Freeze() {
    m_momentum = kZero;
    m_angMomentum = kZero;
    m_velocity = kZero;
    m_angVelocity = kZero;
    phGuestVCall<4>(this);
}

/** phCollider::ClearAccumulators @ 0x822CAD78 | size: 0x80 | slot 4 */
void phCollider::ClearAccumulators() {
    m_force = kZero;
    m_torque = kZero;
    m_impulse = kZero;
    m_angImpulse = kZero;
    m_unk1A0 = m_push + m_lastPush;
    m_lastPush = kZero;
    m_lastTurn = kZero;
    m_push = kZero;
    m_turn = kZero;
}

/**
 * phCollider::SyncWithInstance @ 0x822CB740 | size: 0x170 | slot 7
 *
 * Takes over the instance's matrix and, from its slot 2, the last matrix. The
 * position moves from the origin of the bound to its centre of gravity.
 */
void phCollider::SyncWithInstance() {
    void* instance = phGuestPtr(m_pInstance);
    m_matrix = FieldAt<phMat44>(instance, 0x10);
    m_lastMatrix = *phGuestVCall<2, const phMat44*>(instance);

    const phBoundLayout* bound = static_cast<const phBoundLayout*>(PointerAt(PointerAt(instance, 4), 0xC));
    if (bound->m_hasCGOffset != 0) {
        phVec4 center = phTransformPoint(m_matrix, bound->m_cgOffset);
        center.w = bound->m_cgOffset.x;  // leftover, as in the original
        m_matrix.row[3] = center;
    }
}

/** phCollider::ApplyPushAndTurn @ 0x822CB250 | size: 0x10C | slot 10 */
void phCollider::ApplyPushAndTurn() {
    m_matrix.row[3] = m_matrix.row[3] + m_push;
    m_lastPush = m_push;
    m_unk1A0 = m_push;
    m_push = kZero;

    const float angleSq = phDot3(m_turn, m_turn);
    if (angleSq > kMinTurnSq) {
        m_lastTurn = m_turn;
        const float angle = sqrtf(angleSq);
        m_turn = m_turn * (1.0f / angle);
        phMat44 rotation;
        Matrix_FromUnitAxisAngle(&rotation, angle, &m_turn.x);
        Matrix_MultiplyColumns(&m_matrix, &rotation);
        m_turn = kZero;
    } else {
        m_lastTurn = kZero;
    }
}

/** phCollider::MoveInstance @ 0x822CB360 | size: 0x54 | slot 11 */
void phCollider::MoveInstance() {
    phGuestVCall<10>(this);
    CopyMatrixToInstance();
    phGuestVCall<28>(phGuestPtr(m_pInstance));
}

/**
 * phCollider::CopyMatrixToInstance (util_B680) @ 0x822CB680 | size: 0xC0
 *
 * The instance's matrix is at the origin of its bound, this one at the centre of
 * gravity.
 */
void phCollider::CopyMatrixToInstance() const {
    void* instance = phGuestPtr(m_pInstance);
    const phBoundLayout* bound = static_cast<const phBoundLayout*>(PointerAt(PointerAt(instance, 4), 0xC));

    phMat44 matrix = m_matrix;
    if (bound->m_hasCGOffset != 0) {
        matrix.row[3] = matrix.row[3] + (kZero - phToWorld(m_matrix, bound->m_cgOffset));
    }
    FieldAt<phMat44>(instance, 0x10) = matrix;
}

// ── Mass ────────────────────────────────────────────────────────────────────

/** phCollider::GetInertiaMatrix @ 0x822CB8B0 | size: 0xD8 | slot 13 — in world axes */
void phCollider::GetInertiaMatrix(phMat44* out) const {
    const phVec4* row = m_matrix.row;
    out->row[0].x = m_angInertia.x * row[0].x;
    out->row[0].y = m_angInertia.y * row[1].x;
    out->row[0].z = m_angInertia.z * row[2].x;
    out->row[1].x = m_angInertia.x * row[0].y;
    out->row[1].y = m_angInertia.y * row[1].y;
    out->row[1].z = m_angInertia.z * row[2].y;
    out->row[2].x = m_angInertia.x * row[0].z;
    out->row[2].y = m_angInertia.y * row[1].z;
    out->row[2].z = m_angInertia.z * row[2].z;
    Matrix_MultiplyColumns(out, &m_matrix);
    out->row[3] = kZero;
}

/** phCollider::GetInvInertiaMatrix @ 0x822CB988 | size: 0x10 | slot 14 — in world axes */
void phCollider::GetInvInertiaMatrix(phMat44* out) const {
    phMatrix33_ScaleInFrame(&m_matrix.row[0].x, &m_invAngInertia.x, &out->row[0].x);
}

/**
 * phCollider::GetInvMassMatrix @ 0x822CBA30 | size: 0x234 | slot 15
 *
 * Velocity change at `pointA` for a unit impulse at `pointB`. Without `pointB`
 * both points are `pointA`.
 */
void phCollider::GetInvMassMatrix(phMat44* out, const phVec4* pointA, const phVec4* pointB) const {
    const phVec4 center = m_matrix.row[3];
    phVec4 offset = *(pointB != nullptr ? pointB : pointA) - center;
    phVec4 arm[3];
    phMat44 response;  // row 3 is not used
    for (int axis = 0; axis < 3; axis++) {
        arm[axis] = phCross3(m_matrix.row[axis], offset);
        response.row[axis] = arm[axis] * (&m_invAngInertia.x)[axis];
    }
    if (pointB != nullptr) {
        offset = *pointA - center;
        for (int axis = 0; axis < 3; axis++) {
            arm[axis] = phCross3(m_matrix.row[axis], offset);
        }
    }

    const phMat44 arms = {{arm[0], arm[1], arm[2], center}};
    phMat44 armColumns;
    phTransposeRotation(&armColumns, arms);
    phMatrix33_Multiply(&out->row[0].x, &armColumns.row[0].x, &response.row[0].x);
    out->row[0].x += m_invMass;
    out->row[1].y += m_invMass;
    out->row[2].z += m_invMass;
    out->row[3] = kZero;
}

/** phCollider::GetInvInertiaCrossMatrix @ 0x822CB998 | size: 0x98 | slot 16 — rows cross the point's offset */
void phCollider::GetInvInertiaCrossMatrix(phMat44* out, const phVec4* point) const {
    phMatrix33_ScaleInFrame(&m_matrix.row[0].x, &m_invAngInertia.x, &out->row[0].x);
    const phVec4 offset = *point - m_matrix.row[3];
    for (int i = 0; i < 3; i++) {
        out->row[i] = phCross3(out->row[i], offset);
    }
}

// ── Motion of a point ───────────────────────────────────────────────────────

/** phCollider::GetPointVelocity @ 0x822CBC68 | size: 0x4C | slot 18 */
void phCollider::GetPointVelocity(const phVec4* point, phVec4* out) const {
    *out = phCross3(m_angVelocity, *point - m_matrix.row[3]) + m_velocity;
}

/**
 * phCollider::GetPointForceVelocity @ 0x822CBCB8 | size: 0x17C | slot 19
 *
 * Velocity that the collected force and torque give a point in one step.
 */
phVec4 phCollider::GetPointForceVelocity(const phVec4* point, float timeStep) const {
    phVec4 velocity = m_force * (m_invMass * timeStep);
    if (phAnyNonZero3(m_torque)) {
        const phVec4 local = phToLocal(m_matrix, m_torque * timeStep);
        const phVec4 angVelocity = phToWorld(m_matrix, phScale(local, m_invAngInertia));
        phAdd3(&velocity, phCross3(angVelocity, *point - m_matrix.row[3]));
    }
    return velocity;
}

/** phCollider::GetPointAcceleration @ 0x822CBF30 | size: 0x150 | slot 21 */
void phCollider::GetPointAcceleration(const phVec4* point, phVec4* out) const {
    const phVec4 offset = *point - m_matrix.row[3];
    const phVec4 centripetal = phCross3(m_angVelocity, phCross3(m_angVelocity, offset));
    const phVec4 torque = phCross3(m_angMomentum, m_angVelocity) + m_torque;
    const phVec4 local = phToLocal(m_matrix, torque);
    const phVec4 angAcceleration = phToWorld(m_matrix, phScale(local, m_invAngInertia));
    *out = m_force * m_invMass + centripetal + phCross3(angAcceleration, offset);
}

// ── Pushes ──────────────────────────────────────────────────────────────────

/** phCollider::AccumulatePush @ 0x822CC700 | size: 0x8 | slot 24 */
void phCollider::AccumulatePush(const phVec4* push) {
    phVec4_AccumulatePush(&m_push, push);
}

/** phCollider::AccumulateTurn @ 0x822CC708 | size: 0x8 | slot 25 */
void phCollider::AccumulateTurn(const phVec4* turn) {
    phVec4_AccumulatePush(&m_turn, turn);
}

/** phCollider::ApplyPush @ 0x822CC978 | size: 0x138 | slot 36 — moves the object as an impulse would */
void phCollider::ApplyPush(float scale, const phVec4* push, const phVec4* point) {
    m_push = m_push + *push * (m_invMass * scale);
    const phVec4 torque = phCross3(*point - m_matrix.row[3], *push);
    phMat44 invInertia;
    phGuestVCall<14>(this, &invInertia, 0);
    m_turn = m_turn + phToWorld(invInertia, torque) * scale;
}

/** phCollider::ApplyTurn @ 0x822CCAB0 | size: 0xD4 | slot 37 */
void phCollider::ApplyTurn(float scale, const phVec4* turn) {
    phMat44 invInertia;
    phGuestVCall<14>(this, &invInertia, 0);
    m_turn = m_turn + phToWorld(invInertia, *turn) * scale;
}

// ── Forces ──────────────────────────────────────────────────────────────────

/** phCollider::ApplyAngAcceleration @ 0x822CC7B8 | size: 0xC4 | slot 26 */
void phCollider::ApplyAngAcceleration(const phVec4* acceleration) {
    phMat44 inertia;
    phGuestVCall<13>(this, &inertia, 0);
    const phVec4 torque = phToWorld(inertia, *acceleration);
    phGuestVCall<33>(this, &torque);
}

/** phCollider::ApplyGravity @ 0x8224FD58 | size: 0x4C | slot 27 */
void phCollider::ApplyGravity(float gravity) {
    phVec4 force;  // w is not set
    force.x = 0.0f;
    force.y = m_mass * gravity;
    force.z = 0.0f;
    phGuestVCall<32>(this, &force);
}

/** phCollider::ApplyAngAccelerationX @ 0x822CC710 | size: 0x38 | slot 28 — about the object's own x axis */
void phCollider::ApplyAngAccelerationX(float acceleration) {
    m_torque = m_torque + m_matrix.row[0] * (m_angInertia.x * acceleration);
}

/** phCollider::ApplyAngAccelerationZ @ 0x822CC748 | size: 0x38 | slot 29 */
void phCollider::ApplyAngAccelerationZ(float acceleration) {
    m_torque = m_torque + m_matrix.row[2] * (m_angInertia.z * acceleration);
}

/** phCollider::ApplyAngAccelerationY @ 0x822CC780 | size: 0x38 | slot 30 */
void phCollider::ApplyAngAccelerationY(float acceleration) {
    m_torque = m_torque + m_matrix.row[1] * (m_angInertia.y * acceleration);
}

/** phCollider::ApplyForce @ 0x822CCC48 | size: 0x64 | slot 31 — then notifies the instance */
void phCollider::ApplyForce(const phVec4* force, const phVec4* point, int component) {
    m_force = m_force + *force;
    m_torque = m_torque + phCross3(*point - m_matrix.row[3], *force);
    phGuestVCall<16>(phGuestPtr(m_pInstance), force, point, component);
}

/** phCollider::ApplyForceAtCenter @ 0x822CCCB0 | size: 0x18 | slot 32 */
void phCollider::ApplyForceAtCenter(const phVec4* force) {
    m_force = m_force + *force;
}

/** phCollider::ApplyTorque @ 0x822CCCC8 | size: 0x18 | slot 33 */
void phCollider::ApplyTorque(const phVec4* torque) {
    m_torque = m_torque + *torque;
}

/**
 * phCollider::ApplyImpulse @ 0x822CC880 | size: 0xF4 | slot 34
 *
 * `push` is optional. The largest one is remembered together with the instance
 * of `other`, the collider that caused it. Notifies the instance.
 */
void phCollider::ApplyImpulse(const phVec4* impulse, const phVec4* point, int component, phVec4* push,
                              const phCollider* other) {
    m_impulse = m_impulse + *impulse;
    m_angImpulse = m_angImpulse + phCross3(*point - m_matrix.row[3], *impulse);
    if (push != nullptr) {
        phGuestVCall<24>(this, push);
        const float pushSq = phDot3(*push, *push);
        if (pushSq > m_maxPushSq) {
            m_maxPushSq = pushSq;
            m_pMaxPushInstance = other != nullptr ? other->m_pInstance : 0xFFFFFFFF;
        }
    }
    phGuestVCall<15>(phGuestPtr(m_pInstance), impulse, point, component);
}

/** phCollider::ApplyImpulseAtCenter @ 0x822CCB88 | size: 0x18 | slot 35 */
void phCollider::ApplyImpulseAtCenter(const phVec4* impulse) {
    m_impulse = m_impulse + *impulse;
}

/** phCollider::ApplyAngImpulse @ 0x822CCBA0 | size: 0x18 | slot 38 */
void phCollider::ApplyAngImpulse(const phVec4* angImpulse) {
    m_angImpulse = m_angImpulse + *angImpulse;
}

/** phCollider::GetTotalImpulse @ 0x822CA7D8 | size: 0x2C | slot 39 — including the force over one step */
void phCollider::GetTotalImpulse(float timeStep, phVec4* out) const {
    *out = m_force * timeStep + m_impulse;
}

// ── Velocity and momentum ───────────────────────────────────────────────────

/** phCollider::SetVelocity @ 0x822CCCE0 | size: 0x34 | slot 40 */
void phCollider::SetVelocity(const phVec4* velocity) {
    m_velocity = *velocity;
    m_momentum = m_velocity * m_mass;
}

/** phCollider::SetMomentum @ 0x822CCD18 | size: 0x10 | slot 41 */
void phCollider::SetMomentum(const phVec4* momentum) {
    m_momentum = *momentum;
    UpdateVelocityFromMomentum();
}

/** phCollider::SetAngVelocity @ 0x822CCD28 | size: 0xB4 | slot 42 */
void phCollider::SetAngVelocity(const phVec4* angVelocity) {
    m_angVelocity = *angVelocity;
    phMat44 inertia;
    phGuestVCall<13>(this, &inertia, 0);
    m_angMomentum = phToWorld(inertia, m_angVelocity);
}

/** phCollider::SetAngMomentum @ 0x822CCDE0 | size: 0x10 | slot 43 */
void phCollider::SetAngMomentum(const phVec4* angMomentum) {
    m_angMomentum = *angMomentum;
    UpdateAngVelocityFromMomentum();
}

/** phCollider::UpdateVelocityFromMomentum (phCollider_CDF0_p39) @ 0x822CCDF0 | size: 0x68 */
void phCollider::UpdateVelocityFromMomentum() {
    m_velocity = m_momentum * m_invMass;
    phGuestVCall<67>(this);
    reinterpret_cast<pongPhysCollider*>(this)->ClampVelocity();
}

/** phCollider::UpdateAngVelocityFromMomentum (game_CE58) @ 0x822CCE58 | size: 0xDC */
void phCollider::UpdateAngVelocityFromMomentum() {
    const phVec4 local = phToLocal(m_matrix, m_angMomentum);
    m_angVelocity = phToWorld(m_matrix, phScale(local, m_invAngInertia));
    phGuestVCall<68>(this);
    reinterpret_cast<pongPhysCollider*>(this)->ClampAngularVelocity();
}

} // namespace rage
