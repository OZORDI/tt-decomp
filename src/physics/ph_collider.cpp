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

#include <float.h>

void Matrix_FromUnitAxisAngle(phMat44* matrix, const float* axis, float angle);  // @ 0x820C40A8, in ph_bound_misnamed.cpp

extern uint32_t g_locomotionRngState[2];  // @ 0x825CA2B8  random generator {state, carry}
extern float g_gravity[];                // @ 0x825CBCE0  gravity vector
float g_phNearlyStillDistance = 0.007f;  // @ 0x825C48E0

/**
 * phVec4_AccumulatePush @ 0x8223ACB0 | size: 0x7C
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
        *total = phAddScaled(*total, *push, 1.0f - along / lengthSq);
    }
}

namespace rage {

namespace {

const phVec4 kZero = {0.0f, 0.0f, 0.0f, 0.0f};
const float  kMinTurnSq = 1e-12f;  // @ 0x82079C58
const float  kMinMass = 1e-12f;    // @ 0x82079C58

void SetIdentity(phMat44* matrix) {
    for (int i = 0; i < 3; i++) {
        matrix->row[i].x = i == 0 ? 1.0f : 0.0f;  // w stays
        matrix->row[i].y = i == 1 ? 1.0f : 0.0f;
        matrix->row[i].z = i == 2 ? 1.0f : 0.0f;
    }
    matrix->row[3] = kZero;
}

/** Shortens a vector to the given length and scales a second one with it. */
void ClampLength(phVec4* v, phVec4* companion, float maximum) {
    const float lengthSq = phDot3(*v, *v);
    if (!(lengthSq > maximum * maximum)) {
        return;
    }
    const float inverse = lengthSq == 0.0f ? 0.0f : 1.0f / sqrtf(lengthSq);
    const float factor = maximum * inverse;
    *v = *v * factor;
    *companion = *companion * factor;
}

} // namespace

// ── Life cycle ──────────────────────────────────────────────────────────────

/** phCollider::phCollider (phPolytree_A808_w) @ 0x822CA808 | size: 0x14C — a unit mass at the origin */
phCollider::phCollider() {
    m_mass = 1.0f;
    m_invMass = 1.0f;
    m_angInertia.x = 1.0f;  // w stays, here and below
    m_angInertia.y = 1.0f;
    m_angInertia.z = 1.0f;
    phVec3_LimitAspectRatio(&m_angInertia.x);
    phVec3_InvertSafe(&m_invAngInertia.x, &m_angInertia.x);

    SetIdentity(&m_matrix);
    m_pInstance = 0;
    m_maxSpeed = 500.0f;
    m_pSleep = 0;
    m_maxAngSpeed = 6.28318548f;
    m_push = kZero;
    m_lastPush = kZero;
    m_momentum = kZero;
    m_angMomentum = kZero;
    m_velocity = kZero;
    m_angVelocity = kZero;
    ClearAccumulators();
}

/** phCollider::phCollider (phBound_RelocatePointers) @ 0x822CD1B0 | size: 0x78 — for a collider in a resource */
phCollider::phCollider(const ResourceMap& map) {
    Relocate(m_pInstance, map);
    Relocate(m_pSleep, map);
}

/** phCollider::~phCollider @ 0x822C1998 | size: 0xB8 | slot 0 */
phCollider::~phCollider() {}

/** phCollider::Init (game_A958) @ 0x822CA958 | size: 0x5C — both may be null */
void phCollider::Init(void* instance, void* sleep) {
    m_pInstance = AddressOf(instance);
    if (instance != nullptr) {
        ResetFromInstance();
    }
    Reset();
    m_pSleep = AddressOf(sleep);
}

/** phCollider::ResetFromInstance (pongPhysCollider::Reset) @ 0x822CA9B8 | size: 0xCC */
void phCollider::ResetFromInstance() {
    const phArchetype* archetype = phInst_GetArchetype(phGuestPtr(m_pInstance));
    m_mass = archetype->GetMass();
    m_invMass = archetype->GetInvMass();
    m_angInertia = *reinterpret_cast<const phVec4*>(archetype->GetAngInertia());
    m_invAngInertia = *reinterpret_cast<const phVec4*>(archetype->GetInvAngInertia());
    SyncWithInstance();
    TakeInstanceMotion();
}

/** phCollider::TakeInstanceMotion (pongPhysCollider::SyncWithInstance) @ 0x822CAA88 | size: 0xE8 */
void phCollider::TakeInstanceMotion() {
    phInst* const instance = phGuestPtr<phInst>(m_pInstance);
    alignas(16) phVec4 velocity;
    instance->GetVelocity(&velocity);
    SetVelocity(&velocity);
    ClampVelocity();
    instance->GetAngVelocity(&velocity);
    SetAngVelocity(&velocity);
    ClampAngVelocity();
    m_lastMatrix = *instance->GetLastMatrix();
}

/** phCollider::SetMass @ 0x822CAB70 | size: 0x6C */
void phCollider::SetMass(float mass, const phVec4* angInertia) {
    m_mass = mass;
    m_invMass = mass > kMinMass ? 1.0f / mass : FLT_MAX;
    m_angInertia = *angInertia;
    phVec3_LimitAspectRatio(&m_angInertia.x);
    phVec3_InvertSafe(&m_invAngInertia.x, &m_angInertia.x);
}

/** phCollider::Reset @ 0x822CABE0 | size: 0x144 | slot 1 */
void phCollider::Reset() {
    SetIdentity(&m_matrix);
    m_totalPush = kZero;
    Freeze();
    if (m_pInstance != 0) {
        SyncWithInstance();
    } else {
        SetIdentity(&m_lastMatrix);
    }

    m_maxPushSq = 0.0f;
    m_isNearlyStill = 0;
    m_pMaxPushInstance = 0;
    m_pLastMaxPushInstance = 0;
    m_stepsSinceOrthonormalize = 0;
    if (m_pSleep != 0) {
        phSleep* sleep = phGuestPtr<phSleep>(m_pSleep);
        sleep->m_neverDeactivates = 0;
        sleep->m_stillSteps = 13;
        sleep->m_heldSteps = 18;
        sleep->Activate();
    }
}

/** phCollider::Freeze @ 0x822CAD28 | size: 0x50 | slot 2 — stops all motion */
void phCollider::Freeze() {
    m_momentum = kZero;
    m_angMomentum = kZero;
    m_velocity = kZero;
    m_angVelocity = kZero;
    ClearAccumulators();
}

/** phCollider::ClearAccumulators @ 0x822CAD78 | size: 0x80 | slot 4 */
void phCollider::ClearAccumulators() {
    m_force = kZero;
    m_torque = kZero;
    m_impulse = kZero;
    m_angImpulse = kZero;
    m_totalPush = m_push + m_lastPush;
    m_lastPush = kZero;
    m_lastTurn = kZero;
    m_push = kZero;
    m_turn = kZero;
}

/**
 * phCollider::SyncWithInstance @ 0x822CB740 | size: 0x170 | slot 7
 *
 * Takes over the instance's matrix and, from its slot 2, the last matrix. The
 * position moves from the origin of the bound to its center of gravity.
 */
void phCollider::SyncWithInstance() {
    phInst* instance = phGuestPtr<phInst>(m_pInstance);
    m_matrix = instance->m_matrix;
    m_lastMatrix = *instance->GetLastMatrix();

    const phBound* bound = static_cast<const phInst*>(instance)->Bound();
    if (bound->m_hasCGOffset != 0) {
        phVec4 center = phTransformPoint(m_matrix, bound->m_cgOffset);
        center.w = bound->m_cgOffset.x;  // leftover, as in the original
        m_matrix.row[3] = center;
    }
}

/**
 * phCollider::Update @ 0x822CAF38 | size: 0x138 | slot 5
 *
 * One step: pushes and impulses first, then the motion, and the gravity and
 * damping forces for the next step last.
 */
void phCollider::Update(float timeStep) {
    ApplyPushAndTurn();
    m_lastMatrix = phGuestPtr<phInst>(m_pInstance)->m_matrix;
    m_maxPushSq = 0.0f;
    m_pLastMaxPushInstance = m_pMaxPushInstance;
    m_pMaxPushInstance = 0;

    ApplyImpulses();
    Move(timeStep);
    CopyMatrixToInstance();
    UpdateNearlyStill(timeStep);
    ApplyLevelGravity();
    ApplyDamping(timeStep);
    if (++m_stepsSinceOrthonormalize > 32) {
        OrthonormalizeMatrix();
    }
}

/** phCollider::Move @ 0x822CB070 | size: 0x70 | slot 6 */
void phCollider::Move(float timeStep) {
    m_matrix.row[3] = phAddScaled(m_matrix.row[3], m_velocity, timeStep);
    alignas(16) const phVec4 turn = m_angVelocity * timeStep;
    Rotate(&turn);
}

/**
 * phCollider::Rotate (rage_B0E0) @ 0x822CB0E0 | size: 0x170
 *
 * `turn` is the axis times the angle. The angular momentum is constant, so the
 * angular velocity follows from the new orientation.
 */
void phCollider::Rotate(const phVec4* turn) {
    const float angleSq = phDot3(*turn, *turn);
    if (angleSq > FLT_MIN) {
        const float angle = sqrtf(angleSq);
        alignas(16) const phVec4 axis = phDivide3(*turn, angle);
        alignas(16) phMat44 rotation;
        Matrix_FromUnitAxisAngle(&rotation, &axis.x, angle);
        Matrix_MultiplyColumns(&m_matrix, &rotation);
        OnRotated();
        m_angVelocity = phToWorld(m_matrix, phScale(phToLocal(m_matrix, m_angMomentum), m_invAngInertia));
    }
}

/**
 * phCollider::UpdateNearlyStill (phBoundCapsule_B520) @ 0x822CB520 | size: 0x15C
 *
 * Whether no point of the bound can have moved more than 7 mm in this step.
 */
void phCollider::UpdateNearlyStill(float timeStep) {
    const phBound* bound = phGuestPtr<const phInst>(m_pInstance)->Bound();
    // Farthest corner along each axis, with the ties of the original
    const float reachX = bound->m_boxMax.x >= -bound->m_boxMin.x ? bound->m_boxMax.x : -bound->m_boxMin.x;
    const float reachY = bound->m_boxMax.y >= -bound->m_boxMin.y ? bound->m_boxMax.y : -bound->m_boxMin.y;
    const float reachZ = bound->m_boxMax.z >= -bound->m_boxMin.z ? bound->m_boxMax.z : -bound->m_boxMin.z;
    float speed = (reachX + reachZ) * fabsf(m_angVelocity.y) + (reachX + reachY) * fabsf(m_angVelocity.z) +
                  (reachY + reachZ) * fabsf(m_angVelocity.x);

    const float invTimeStep = timeStep == 0.0f ? FLT_MAX : 1.0f / timeStep;
    alignas(16) const phVec4 velocity = phAddScaled(m_velocity, m_totalPush, invTimeStep);
    const float speedSq = phDot3(velocity, velocity);
    if (speedSq > 0.0f) {
        speed += sqrtf(speedSq);
    }
    m_isNearlyStill = speed * timeStep < g_phNearlyStillDistance;
}

/**
 * phCollider::OrthonormalizeMatrix @ 0x822CCFA0 | size: 0x20C | slot 66
 *
 * Keeps the direction of row 1; a row of zeros makes the rotation the identity.
 * The random start of the step counter (0 to 15) keeps the objects from being
 * corrected in the same step.
 */
void phCollider::OrthonormalizeMatrix() {
    phOrthonormalizeRotation(&m_matrix);

    const uint64_t next = static_cast<uint64_t>(g_locomotionRngState[0]) * 0x5CDCFAA7u + g_locomotionRngState[1];
    g_locomotionRngState[0] = static_cast<uint32_t>(next);
    g_locomotionRngState[1] = static_cast<uint32_t>(next >> 32);
    const float random = static_cast<float>(static_cast<uint32_t>(next) & 0x7FFFFF);
    m_stepsSinceOrthonormalize = static_cast<int32_t>(random * 1.90734863e-06f);  // 16 / 2^23
}

/** phCollider::GetLastMatrixFor @ 0x822CCF38 | size: 0x64 — moved by the push if `other` caused it */
void phCollider::GetLastMatrixFor(phMat44* out, const phCollider* other) const {
    *out = m_lastMatrix;
    if (other->m_pInstance == m_pLastMaxPushInstance) {
        out->row[3] = out->row[3] + m_totalPush;
    }
}

/** phCollider::ApplyPushAndTurn @ 0x822CB250 | size: 0x10C | slot 10 */
void phCollider::ApplyPushAndTurn() {
    m_matrix.row[3] = m_matrix.row[3] + m_push;
    m_lastPush = m_push;
    m_totalPush = m_push;
    m_push = kZero;

    const float angleSq = phDot3(m_turn, m_turn);
    if (angleSq > kMinTurnSq) {
        m_lastTurn = m_turn;
        const float angle = sqrtf(angleSq);
        m_turn = phDivide3(m_turn, angle);
        alignas(16) phMat44 rotation;
        Matrix_FromUnitAxisAngle(&rotation, &m_turn.x, angle);
        Matrix_MultiplyColumns(&m_matrix, &rotation);
        m_turn = kZero;
    } else {
        m_lastTurn = kZero;
    }
}

/** phCollider::MoveInstance @ 0x822CB360 | size: 0x54 | slot 11 */
void phCollider::MoveInstance() {
    ApplyPushAndTurn();
    CopyMatrixToInstance();
    phGuestPtr<phInst>(m_pInstance)->PoseWasChanged();
}

/**
 * phCollider::CopyMatrixToInstance (util_B680) @ 0x822CB680 | size: 0xC0
 *
 * The instance's matrix is at the origin of its bound, this one at the center of
 * gravity.
 */
void phCollider::CopyMatrixToInstance() const {
    phInst* instance = phGuestPtr<phInst>(m_pInstance);
    const phBound* bound = static_cast<const phInst*>(instance)->Bound();

    phMat44 matrix = m_matrix;
    if (bound->m_hasCGOffset != 0) {
        matrix.row[3] = matrix.row[3] + (kZero - phToWorld(m_matrix, bound->m_cgOffset));
    }
    instance->m_matrix = matrix;
}

// ── Mass ────────────────────────────────────────────────────────────────────

/** phCollider::GetInertiaMatrix @ 0x822CB8B0 | size: 0xD8 | slot 13 — in world axes */
void phCollider::GetInertiaMatrix(phMat44* out, int /*component*/) const {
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
void phCollider::GetInvInertiaMatrix(phMat44* out, int /*component*/) const {
    phMatrix33_ScaleInFrame(&m_matrix.row[0].x, &m_invAngInertia.x, &out->row[0].x);
}

/**
 * phCollider::GetInvMassMatrix @ 0x822CBA30 | size: 0x234 | slot 15
 *
 * Velocity change at `pointA` for a unit impulse at `pointB`. Without `pointB`
 * both points are `pointA`.
 */
void phCollider::GetInvMassMatrix(phMat44* out, const phVec4* pointA, const phVec4* pointB, int /*componentA*/,
                                  int /*componentB*/, const phVec4* /*direction*/) const {
    alignas(16) const phVec4 center = m_matrix.row[3];
    phGetInvInertiaAt(out, *this, *pointA - center, *(pointB != nullptr ? pointB : pointA) - center);
    out->row[0].x += m_invMass;
    out->row[1].y += m_invMass;
    out->row[2].z += m_invMass;
    out->row[3] = kZero;
}

/** phCollider::GetInvInertiaCrossMatrix @ 0x822CB998 | size: 0x98 | slot 16 — rows cross the point's offset */
void phCollider::GetInvInertiaCrossMatrix(phMat44* out, const phVec4* point) const {
    phMatrix33_ScaleInFrame(&m_matrix.row[0].x, &m_invAngInertia.x, &out->row[0].x);
    alignas(16) const phVec4 offset = *point - m_matrix.row[3];
    for (int i = 0; i < 3; i++) {
        out->row[i] = phCross3(out->row[i], offset);
    }
}

// ── Motion of a point ───────────────────────────────────────────────────────

/** phCollider::GetPointVelocity @ 0x822CBC68 | size: 0x4C | slot 18 */
void phCollider::GetPointVelocity(const phVec4* point, phVec4* out, int /*component*/) const {
    *out = phCross3(m_angVelocity, *point - m_matrix.row[3]) + m_velocity;
}

/**
 * phCollider::GetPointForceVelocity @ 0x822CBCB8 | size: 0x17C | slot 19
 *
 * Velocity that the collected force and torque give a point in one step.
 */
phVec4 phCollider::GetPointForceVelocity(const phVec4* point, float timeStep, int /*component*/) const {
    alignas(16) phVec4 velocity = m_force * (m_invMass * timeStep);
    if (phAnyNonZero3(m_torque)) {
        alignas(16) const phVec4 local = phToLocal(m_matrix, m_torque * timeStep);
        alignas(16) const phVec4 angVelocity = phToWorld(m_matrix, phScale(local, m_invAngInertia));
        phAdd3(&velocity, phCross3Scalar(angVelocity, *point - m_matrix.row[3]));
    }
    return velocity;
}

/** phCollider::GetForceAngVelocity @ 0x822CBE38 | size: 0xF4 | slot 20 — that the torque gives in one step */
phVec4 phCollider::GetForceAngVelocity(float timeStep, int /*component*/) const {
    if (!phAnyNonZero3(m_torque)) {
        return kZero;
    }
    alignas(16) const phVec4 local = phToLocal(m_matrix, m_torque * timeStep);
    return phToWorld(m_matrix, phScale(local, m_invAngInertia));
}

/** phCollider::GetPointAcceleration @ 0x822CBF30 | size: 0x150 | slot 21 */
void phCollider::GetPointAcceleration(const phVec4* point, phVec4* out) const {
    alignas(16) const phVec4 offset = *point - m_matrix.row[3];
    const phVec4 centripetal = phCross3(m_angVelocity, phCross3(m_angVelocity, offset));
    alignas(16) const phVec4 torque = phCross3(m_angMomentum, m_angVelocity) + m_torque;
    alignas(16) const phVec4 local = phToLocal(m_matrix, torque);
    alignas(16) const phVec4 angAcceleration = phToWorld(m_matrix, phScale(local, m_invAngInertia));
    *out = phAddScaled(centripetal, m_force, m_invMass) + phCross3(angAcceleration, offset);
}

// ── Pushes ──────────────────────────────────────────────────────────────────

/** phCollider::AccumulatePush @ 0x822CC700 | size: 0x8 | slot 24 */
void phCollider::AccumulatePush(const phVec4* push, const phVec4* /*point*/, int /*component*/) {
    phVec4_AccumulatePush(&m_push, push);
}

/** phCollider::AccumulateTurn @ 0x822CC708 | size: 0x8 | slot 25 */
void phCollider::AccumulateTurn(const phVec4* turn) {
    phVec4_AccumulatePush(&m_turn, turn);
}

/** phCollider::ApplyPush @ 0x822CC978 | size: 0x138 | slot 36 — moves the object as an impulse would */
void phCollider::ApplyPush(float scale, const phVec4* push, const phVec4* point, int /*component*/) {
    m_push = m_push + *push * (m_invMass * scale);
    alignas(16) const phVec4 torque = phCross3(*point - m_matrix.row[3], *push);
    alignas(16) phMat44 invInertia;
    GetInvInertiaMatrix(&invInertia, 0);
    m_turn = m_turn + phToWorld(invInertia, torque) * scale;
}

/** phCollider::ApplyTurn @ 0x822CCAB0 | size: 0xD4 | slot 37 */
void phCollider::ApplyTurn(float scale, const phVec4* turn, int /*component*/) {
    alignas(16) phMat44 invInertia;
    GetInvInertiaMatrix(&invInertia, 0);
    m_turn = m_turn + phToWorld(invInertia, *turn) * scale;
}

// ── Forces ──────────────────────────────────────────────────────────────────

/** phCollider::ApplyForces @ 0x822CB3B8 | size: 0x94 | slot 8 — turns the forces of a step into impulses */
void phCollider::ApplyForces(float timeStep) {
    m_impulse = phAddScaled(m_impulse, m_force, timeStep);
    m_angImpulse = phAddScaled(m_angImpulse, m_torque, timeStep);
    m_force = kZero;
    m_torque = kZero;
    ApplyImpulses();
}

/** phCollider::ApplyImpulses @ 0x822CB450 | size: 0xCC | slot 9 */
void phCollider::ApplyImpulses() {
    if (phAnyNonZero3(m_impulse)) {
        m_momentum = m_momentum + m_impulse;
        UpdateVelocityFromMomentum();
        m_impulse = kZero;
    }
    if (phAnyNonZero3(m_angImpulse)) {
        m_angMomentum = m_angMomentum + m_angImpulse;
        UpdateAngVelocityFromMomentum();
        m_angImpulse = kZero;
    }
}

/** phCollider::ApplyLevelGravity @ 0x822CC080 | size: 0xA8 | slot 22 — times the archetype's factor */
void phCollider::ApplyLevelGravity() {
    const phVec4 gravity = {g_gravity[0], g_gravity[1], g_gravity[2], g_gravity[3]};
    const float factor = phGuestPtr<const phInst>(m_pInstance)->Archetype()->GetGravityFactor();
    alignas(16) const phVec4 force = gravity * factor * m_mass;
    ApplyForceAtCenter(&force);
}

/** phCollider::ApplyDamping @ 0x822CC128 | size: 0x5D8 | slot 23 — if the archetype has damping */
void phCollider::ApplyDamping(float timeStep) {
    const phArchetype* archetype = phGuestPtr<const phInst>(m_pInstance)->Archetype();
    if (!archetype->HasDamping()) {
        return;
    }
    const phArchetypeDamp* damping = static_cast<const phArchetypeDamp*>(archetype);

    const phVec4 slowing = phDampingAcceleration(damping, 0, phToLocal(m_matrix, m_velocity), timeStep);
    alignas(16) const phVec4 force = phToWorld(m_matrix, slowing * -m_mass);
    ApplyForceAtCenter(&force);

    alignas(16) const phVec4 angSlowing = phDampingAcceleration(damping, 3, phToLocal(m_matrix, m_angVelocity), timeStep);
    alignas(16) const phVec4 torque = phToWorld(m_matrix, kZero - phScale(angSlowing, m_angInertia));
    ApplyTorque(&torque);
}

/** phCollider::ApplyAngAcceleration @ 0x822CC7B8 | size: 0xC4 | slot 26 */
void phCollider::ApplyAngAcceleration(const phVec4* acceleration) {
    alignas(16) phMat44 inertia;
    GetInertiaMatrix(&inertia, 0);
    alignas(16) const phVec4 torque = phToWorld(inertia, *acceleration);
    ApplyTorque(&torque);
}

/** phCollider::ApplyGravity @ 0x8224FD58 | size: 0x4C | slot 27 */
void phCollider::ApplyGravity(float gravity) {
    alignas(16) phVec4 force;  // w is not set
    force.x = 0.0f;
    force.y = m_mass * gravity;
    force.z = 0.0f;
    ApplyForceAtCenter(&force);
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
    phGuestPtr<phInst>(m_pInstance)->OnForce(force, point, component);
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
void phCollider::ApplyImpulse(const phVec4* impulse, const phVec4* point, int component, const phVec4* push,
                              const phCollider* other) {
    m_impulse = m_impulse + *impulse;
    m_angImpulse = m_angImpulse + phCross3(*point - m_matrix.row[3], *impulse);
    if (push != nullptr) {
        AccumulatePush(push, point, component);
        const float pushSq = phDot3(*push, *push);
        if (pushSq > m_maxPushSq) {
            m_maxPushSq = pushSq;
            m_pMaxPushInstance = other != nullptr ? other->m_pInstance : 0xFFFFFFFF;
        }
    }
    phGuestPtr<phInst>(m_pInstance)->OnImpulse(impulse, point, component);
}

/** phCollider::ApplyImpulseAtCenter @ 0x822CCB88 | size: 0x18 | slot 35 */
void phCollider::ApplyImpulseAtCenter(const phVec4* impulse) {
    m_impulse = m_impulse + *impulse;
}

/** phCollider::ApplyAngImpulse @ 0x822CCBA0 | size: 0x18 | slot 38 */
void phCollider::ApplyAngImpulse(const phVec4* angImpulse, int /*component*/) {
    m_angImpulse = m_angImpulse + *angImpulse;
}

/** phCollider::GetTotalImpulse @ 0x822CA7D8 | size: 0x2C | slot 39 — including the force over one step */
void phCollider::GetTotalImpulse(float timeStep, phVec4* out) const {
    *out = phAddScaled(m_impulse, m_force, timeStep);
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
    alignas(16) phMat44 inertia;
    GetInertiaMatrix(&inertia, 0);
    m_angMomentum = phToWorld(inertia, m_angVelocity);
}

/** phCollider::SetAngMomentum @ 0x822CCDE0 | size: 0x10 | slot 43 */
void phCollider::SetAngMomentum(const phVec4* angMomentum) {
    m_angMomentum = *angMomentum;
    UpdateAngVelocityFromMomentum();
}

/** phCollider::ApplyImpulseNow (phBoundCapsule_CBB8) @ 0x822CCBB8 | size: 0x90 — without waiting for the next step */
void phCollider::ApplyImpulseNow(const phVec4* impulse, const phVec4* point) {
    alignas(16) const phVec4 momentum = m_momentum + *impulse;
    SetMomentum(&momentum);
    m_angMomentum = m_angMomentum + phCross3(*point - m_matrix.row[3], *impulse);
    UpdateAngVelocityFromMomentum();
}

/** phCollider::ClampVelocity (pongPhysCollider::ClampVelocity) @ 0x822CAE18 | size: 0x8C */
void phCollider::ClampVelocity() {
    ClampLength(&m_velocity, &m_momentum, m_maxSpeed);
}

/** phCollider::ClampAngVelocity (pongPhysCollider::ClampAngularVelocity) @ 0x822CAEA8 | size: 0x8C */
void phCollider::ClampAngVelocity() {
    ClampLength(&m_angVelocity, &m_angMomentum, m_maxAngSpeed);
}

/** phCollider::UpdateVelocityFromMomentum (phCollider_CDF0_p39) @ 0x822CCDF0 | size: 0x68 */
void phCollider::UpdateVelocityFromMomentum() {
    m_velocity = m_momentum * m_invMass;
    ConstrainVelocity();
    ClampVelocity();
}

/** phCollider::UpdateAngVelocityFromMomentum (game_CE58) @ 0x822CCE58 | size: 0xDC */
void phCollider::UpdateAngVelocityFromMomentum() {
    alignas(16) const phVec4 local = phToLocal(m_matrix, m_angMomentum);
    m_angVelocity = phToWorld(m_matrix, phScale(local, m_invAngInertia));
    ConstrainAngVelocity();
    ClampAngVelocity();
}

} // namespace rage
