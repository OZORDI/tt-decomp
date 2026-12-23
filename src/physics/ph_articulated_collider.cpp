/**
 * ph_articulated_collider.cpp — rage::phArticulatedCollider: a collider whose
 * motion is that of a phArticulatedBody.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Forces and impulses go to the link that carries the component they act on.
 */

#include "ph_collider_math.hpp"
#include "ph_field_access.hpp"
#include "ph_physics.hpp"

#include "rage/animation/anim_math.hpp"

extern "C" void rage_free(void* block);                        // @ 0x820C00C0
void ObjectList_ApplyCross(void* list, const phVec4* vec);      // @ 0x82256C28, in ph_bound_misnamed.cpp
void* rlEvent_Init(void* object, int sourceOffset, void* sourceType, void* targetType,
                   int isReference);                            // @ 0x82430978  __RTDynamicCast

// Not decompiled yet
int   phBoundComposite_ChildOfPart(const void* composite, int component);    // @ 0x8228F5C8
void  phArticulatedCollider_60F8(void* body, float unknown1, float unknown2, float timeStep);  // @ 0x822560F8
void  phArticulatedCollider_6518(void* body, float timeStep, int unknown);                     // @ 0x82256518

extern "C" {
extern uint8_t lbl_825D2C78[];   // @ 0x825D2C78  type descriptor of rage::phBound
extern uint8_t lbl_825D2C94[];   // @ 0x825D2C94  type descriptor of rage::phBoundComposite
extern float   g_phRangeFactor;  // @ 0x825C5834  1.2
}

namespace rage {

namespace {

const phVec4 kZero = {0.0f, 0.0f, 0.0f, 0.0f};
const phVec4 kUp = {0.0f, 1.0f, 0.0f, 0.0f};  // @ 0x825CB7A0
const float  kMinLengthSq = 1e-12f;           // @ 0x82079C58

/** phVec3_NormalizeOrUp (E398) @ 0x8224E398 | size: 0x94 — the y axis for a very short vector */
void phVec3_NormalizeOrUp(const float* in, phVec4* out) {
    out->x = in[0];
    out->y = in[1];
    out->z = in[2];  // w stays, and is scaled with the rest
    const float lengthSq = phDot3(*out, *out);
    *out = lengthSq > kMinLengthSq ? *out * (1.0f / sqrtf(lengthSq)) : kUp;
}

template <class T> void FreeArray(phGuestArray<T>* array) {
    if (array->m_capacity != 0) {
        rage_free(phGuestPtr(array->m_pData));
    }
}

/** Column `axis` of the root link's matrix. */
phVec4 RootAxis(const phArticulatedLink* root, int axis) {
    const phVec4* row = root->m_matrix.row;
    return {(&row[0].x)[axis], (&row[1].x)[axis], (&row[2].x)[axis], (&row[3].x)[axis]};
}

} // namespace

// ── State ───────────────────────────────────────────────────────────────────

/** phArticulatedCollider::ScalarDestructor @ 0x8224E580 | size: 0xE4 | slot 0 */
void* phArticulatedCollider::ScalarDestructor(uint32_t flags) {
    FreeArray(&m_unk30C);
    FreeArray(&m_unk304);
    FreeArray(&m_dofValue);
    FreeArray(&m_dofMaxOffset);
    FreeArray(&m_dofRange);
    FreeArray(&m_dofIndex);
    FreeArray(&m_dofJoint);
    m_pVtable = 0x82059C3C;  // phCollider
    if ((flags & 1) != 0) {
        rage_free(this);
    }
    return this;
}

/** phArticulatedCollider::Reset @ 0x8224E6D8 | size: 0x48 | slot 1 */
void phArticulatedCollider::Reset() {
    phCollider::Reset();
    m_dofCount = 0;
    m_unk1D4 = 0;
    Body()->ResetPose();
    Body()->UpdateChainInertia();
}

/** phArticulatedCollider::Freeze @ 0x8224E720 | size: 0x7C | slot 2 */
void phArticulatedCollider::Freeze() {
    m_momentum = kZero;
    m_angMomentum = kZero;
    m_velocity = kZero;
    m_angVelocity = kZero;
    phGuestVCall<4>(this);
    Body()->ClearVelocities();
}

/** phArticulatedCollider::ClearLinkVelocities @ 0x8224E1D0 | size: 0x70 | slot 3 */
void phArticulatedCollider::ClearLinkVelocities() {
    const phArticulatedBody* body = Body();
    for (int i = 0; i < body->m_linkCount; i++) {
        phArticulatedLink* link = body->Link(i);
        link->m_originVelocity = kZero;
        link->m_angVelocity = kZero;
        link->m_velocity.m_angular = kZero;
        link->m_velocity.m_linear = kZero;
    }
}

/** phArticulatedCollider::ClearAccumulators @ 0x8224E7A0 | size: 0x24 | slot 4 */
void phArticulatedCollider::ClearAccumulators() {
    phCollider::ClearAccumulators();
    Body()->ClearForces();
}

/** phArticulatedCollider::Update @ 0x8224EA28 | size: 0x44 | slot 6 */
void phArticulatedCollider::Update(float timeStep) {
    Body()->UpdatePositions(timeStep);
    Body()->UpdateLinkVelocities();
    MoveToRoot();
    Body()->UpdateChainInertia();
}

/** phArticulatedCollider::UpdateWithPush (F040) @ 0x8224F040 | size: 0xA0 | slot 64 */
void phArticulatedCollider::UpdateWithPush(float timeStep) {
    Body()->ApplyVelocityChange();
    const float invTimeStep = 1.0f / timeStep;
    phArticulatedCollider_60F8(Body(), invTimeStep * 17.0f, invTimeStep * 0.707f, timeStep);
    Body()->UpdatePositions(timeStep);
    Body()->RestoreVelocities();
    Body()->UpdateLinkVelocities();
    MoveToRoot();
    Body()->UpdateChainInertia();
}

/**
 * phArticulatedCollider::SyncWithInstance @ 0x8224EA70 | size: 0x154 | slot 7
 *
 * Turns the links by the difference between the instance's rotation and that of
 * the root link.
 */
void phArticulatedCollider::SyncWithInstance() {
    phCollider::SyncWithInstance();

    phMat44 rootMatrix;
    phTransposeRotation(&rootMatrix, Body()->Link(0)->m_matrix);
    float root[4];
    float own[4];
    Quat_FromMatrix(root, &rootMatrix.row[0].x);
    Quat_FromMatrix(own, &m_matrix.row[0].x);

    const float turn[4] = {  // own * conjugate(root)
        own[0] * root[3] - root[0] * own[3] - root[2] * own[1] + own[2] * root[1],
        own[1] * root[3] - root[1] * own[3] - own[2] * root[0] + root[2] * own[0],
        own[2] * root[3] - root[2] * own[3] - root[1] * own[0] + own[1] * root[0],
        root[2] * own[2] + root[1] * own[1] + root[0] * own[0] + own[3] * root[3],
    };
    phVec4 axis;
    phVec3_NormalizeOrUp(turn, &axis);
    axis = axis * Quat_GetAngle(turn);
    ObjectList_ApplyCross(Body(), &axis);
}

/** phArticulatedCollider::UpdateJointLimits @ 0x8224EBC8 | size: 0x8C | slot 9 — joint slot 18 */
void phArticulatedCollider::UpdateJointLimits() {
    const phArticulatedBody* body = Body();
    for (int i = 0, count = body->JointCount(); i < count; i++) {
        void* joint = body->Joint(i);
        if (FieldAt<int32_t>(joint, 0x14) != 0) {
            phGuestVCall<18>(joint);
        }
    }
}

/**
 * phArticulatedCollider::GetMotionPerLink @ 0x8224FF70 | size: 0xE0 | slot 12
 *
 * The squared angular velocities and changes of all links and the root's squared
 * m_unk430.m_linear, divided by (links - 1) * timeStep.
 */
float phArticulatedCollider::GetMotionPerLink(float timeStep) {
    phArticulatedCollider_6518(Body(), timeStep, 1);
    const phArticulatedBody* body = Body();
    const phVec4& rootChange = body->Link(0)->m_unk430.m_linear;
    float sum = phDot3(rootChange, rootChange);
    for (int i = 0; i < body->m_linkCount; i++) {
        const phArticulatedLink* link = body->Link(i);
        sum += phDot3(link->m_angVelocity, link->m_angVelocity);
        sum += phDot3(link->m_unk430.m_angular, link->m_unk430.m_angular);
    }
    return sum / (static_cast<float>(body->m_linkCount - 1) * timeStep);
}

/**
 * phArticulatedCollider::SaveVelocities @ 0x8224E2D8 | size: 0xBC | slot 63
 *
 * Moves the links' velocities to m_savedVelocity, see RestoreVelocities.
 */
void phArticulatedCollider::SaveVelocities() {
    Body()->ApplyVelocityChange();
    const phArticulatedBody* body = Body();
    for (int i = 0; i < body->m_linkCount; i++) {
        phArticulatedLink* link = body->Link(i);
        link->m_savedVelocity = link->m_velocity;
        link->m_velocity.m_linear = kZero;
        link->m_velocity.m_angular = kZero;
        link->m_originVelocity = kZero;
        link->m_angVelocity = kZero;
    }
}

/**
 * phArticulatedCollider::MoveToRoot (F0E0) @ 0x8224F0E0 | size: 0x138
 *
 * Moves the collider to the root link and makes the link positions relative to
 * the new place.
 */
void phArticulatedCollider::MoveToRoot() {
    const phArticulatedLink* root = Body()->Link(0);
    const phVec4 move = root->m_matrix.row[3];
    phTransposeRotation(&m_matrix, root->m_matrix);
    m_matrix.row[3] = m_matrix.row[3] + move;

    const phVec4 back = kZero - move;
    const phArticulatedBody* body = Body();
    for (int i = 0; i < body->m_linkCount; i++) {
        phArticulatedLink* link = body->Link(i);
        link->m_matrix.row[3] = link->m_matrix.row[3] + back;
        phAdd3(&link->m_velocity.m_linear, phCross3(back, link->m_velocity.m_angular));
    }
}

/** phArticulatedCollider::LinkOfComponent (E668) @ 0x8224E668 | size: 0x70 */
int phArticulatedCollider::LinkOfComponent(int component) const {
    void* bound = PointerAt(PointerAt(phGuestPtr(m_pInstance), 4), 0xC);
    void* composite = rlEvent_Init(bound, 0, lbl_825D2C78, lbl_825D2C94, 0);
    return m_componentLink[phBoundComposite_ChildOfPart(composite, component)];
}

// ── Mass ────────────────────────────────────────────────────────────────────

/** phArticulatedCollider::GetInertiaMatrix @ 0x822500E8 | size: 0x88 | slot 13 */
void phArticulatedCollider::GetInertiaMatrix(phMat44* out, int component) const {
    *out = ComponentLink(component)->m_chainInertia.m_block[2];
}

/** phArticulatedCollider::GetInvInertiaMatrix @ 0x82250170 | size: 0x88 | slot 14 */
void phArticulatedCollider::GetInvInertiaMatrix(phMat44* out, int component) const {
    *out = ComponentLink(component)->m_invChainInertia.m_block[0];
}

/**
 * phArticulatedCollider::GetInvMassMatrix @ 0x822501F8 | size: 0x90 | slot 15
 *
 * With `pointB`, only that point and its component are used.
 */
void phArticulatedCollider::GetInvMassMatrix(phMat44* out, const phVec4* pointA, const phVec4* pointB,
                                             int componentA, int componentB) const {
    const phVec4 offset = *(pointB != nullptr ? pointB : pointA) - m_matrix.row[3];
    const int link = LinkOfComponent(pointB != nullptr ? componentB : componentA);
    Body()->GetResponseMatrix(link, &offset, out);
}

/** phArticulatedCollider::UpdateResponse @ 0x82250818 | size: 0x54 | slot 52 */
void phArticulatedCollider::UpdateResponse(int component, const phVec4* point) {
    const phVec4 offset = *point - m_matrix.row[3];
    const int link = LinkOfComponent(component);
    Body()->UpdateResponse(link, &offset);
}

/** phArticulatedCollider::UpdateAngResponse @ 0x82250870 | size: 0x34 | slot 53 */
void phArticulatedCollider::UpdateAngResponse(int component) {
    const int link = LinkOfComponent(component);
    Body()->UpdateAngResponse(link);
}

/** phArticulatedCollider::GetPointResponse @ 0x82250620 | size: 0xEC | slot 48 — after UpdateResponse */
void phArticulatedCollider::GetPointResponse(int component, const phVec4* point, phVec4* out) const {
    const phVec4 offset = *point - m_matrix.row[3];
    const phArticulatedLink* link = ComponentLink(component);
    const phSpatialVector& response = link->m_axisResponse[link->m_responseAxis];
    *out = response.m_linear;
    phAdd3(out, phCross3(response.m_angular, offset));
}

/** phArticulatedCollider::GetAngResponse @ 0x82250710 | size: 0x5C | slot 49 */
void phArticulatedCollider::GetAngResponse(int component, phVec4* out) const {
    const phArticulatedLink* link = ComponentLink(component);
    *out = link->m_axisResponse[link->m_responseAxis].m_angular;
}

/** phArticulatedCollider::GetAngResponseMatrix @ 0x82250770 | size: 0xA4 | slot 54 — one column for each axis */
void phArticulatedCollider::GetAngResponseMatrix(int component, phMat44* out) const {
    const phSpatialVector* response = ComponentLink(component)->m_axisResponse;
    for (int row = 0; row < 3; row++) {  // w stays
        out->row[row].x = (&response[0].m_angular.x)[row];
        out->row[row].y = (&response[1].m_angular.x)[row];
        out->row[row].z = (&response[2].m_angular.x)[row];
    }
    out->row[3].x = 0.0f;
    out->row[3].y = 0.0f;
    out->row[3].z = 0.0f;
}

// ── Motion of a point ───────────────────────────────────────────────────────

/** phArticulatedCollider::GetPointVelocity @ 0x82250288 | size: 0xE4 | slot 18 */
void phArticulatedCollider::GetPointVelocity(const phVec4* point, phVec4* out, int component) const {
    const phVec4 offset = *point - m_matrix.row[3];
    const phSpatialVector& velocity = ComponentLink(component)->m_velocity;
    *out = velocity.m_linear;
    phAdd3(out, phCross3(velocity.m_angular, offset));
}

/** phArticulatedCollider::GetPointForceVelocity @ 0x82250370 | size: 0xD0 | slot 19 — `timeStep` is not used */
phVec4 phArticulatedCollider::GetPointForceVelocity(const phVec4* point, float, int component) const {
    const phVec4 offset = *point - m_matrix.row[3];
    const phSpatialVector& change = ComponentLink(component)->m_unk430;
    phVec4 velocity = change.m_linear;
    phAdd3(&velocity, phCross3(change.m_angular, offset));
    return velocity;
}

/** phArticulatedCollider::GetForceAngVelocity @ 0x82250440 | size: 0x64 | slot 20 — `timeStep` is not used */
phVec4 phArticulatedCollider::GetForceAngVelocity(float, int component) const {
    return ComponentLink(component)->m_unk430.m_angular;
}

// ── Forces ──────────────────────────────────────────────────────────────────

/** phArticulatedCollider::ApplyLinkGravity @ 0x8224F220 | size: 0x8 | slot 22 */
void phArticulatedCollider::ApplyLinkGravity() {
    Body()->ApplyGravity();
}

/** phArticulatedCollider::Turn @ 0x8224FD50 | size: 0x8 | slot 25 */
void phArticulatedCollider::Turn(const phVec4* turn) {
    ObjectList_ApplyCross(Body(), turn);
}

/** phArticulatedCollider::ApplyAngAccelerationX @ 0x8224FDA8 | size: 0x94 | slot 28 — for the root's inertia alone */
void phArticulatedCollider::ApplyAngAccelerationX(float acceleration) {
    const phArticulatedLink* root = Body()->Link(0);
    const phVec4 torque = RootAxis(root, 0) * (root->m_angInertia.x * acceleration);
    phGuestVCall<33>(this, &torque);
}

/** phArticulatedCollider::ApplyAngAccelerationZ @ 0x8224FE40 | size: 0x94 | slot 29 */
void phArticulatedCollider::ApplyAngAccelerationZ(float acceleration) {
    const phArticulatedLink* root = Body()->Link(0);
    const phVec4 torque = RootAxis(root, 2) * (root->m_angInertia.z * acceleration);
    phGuestVCall<33>(this, &torque);
}

/** phArticulatedCollider::ApplyAngAccelerationY @ 0x8224FED8 | size: 0x94 | slot 30 */
void phArticulatedCollider::ApplyAngAccelerationY(float acceleration) {
    const phArticulatedLink* root = Body()->Link(0);
    const phVec4 torque = RootAxis(root, 1) * (root->m_angInertia.y * acceleration);
    phGuestVCall<33>(this, &torque);
}

/** phArticulatedCollider::ApplyForce @ 0x8224FA98 | size: 0xF4 | slot 31 — also notifies the instance */
void phArticulatedCollider::ApplyForce(const phVec4* force, const phVec4* point, int component) {
    phGuestVCall<16>(phGuestPtr(m_pInstance), force, point, component);
    const phVec4 offset = *point - m_matrix.row[3];
    phLinkForce* total = &ComponentLink(component)->m_force;
    phAdd3(&total->m_angular, phCross3(offset, *force));
    total->m_linear = total->m_linear + *force;
}

/** phArticulatedCollider::ApplyForceAtCenter @ 0x8224FB90 | size: 0xCC | slot 32 — on the root link */
void phArticulatedCollider::ApplyForceAtCenter(const phVec4* force) {
    phGuestVCall<16>(phGuestPtr(m_pInstance), force, &kZero, 0);
    phLinkForce* total = &Body()->Link(0)->m_force;
    phAdd3(&total->m_angular, phCross3(kZero, *force));
    total->m_linear = total->m_linear + *force;
}

/** phArticulatedCollider::ApplyTorque @ 0x8224FD30 | size: 0x20 | slot 33 — on the root link */
void phArticulatedCollider::ApplyTorque(const phVec4* torque) {
    phLinkForce* total = &Body()->Link(0)->m_force;
    total->m_angular = total->m_angular + *torque;
}

/** phArticulatedCollider::ApplyImpulse @ 0x8224F990 | size: 0x104 | slot 34 — `push` is optional */
void phArticulatedCollider::ApplyImpulse(const phVec4* impulse, const phVec4* point, int component,
                                         const phVec4* push) {
    const phVec4 offset = *point - m_matrix.row[3];
    phLinkForce* total = &ComponentLink(component)->m_impulse;
    phAdd3(&total->m_angular, phCross3(offset, *impulse));
    total->m_linear = total->m_linear + *impulse;
    if (push != nullptr) {
        phGuestVCall<24>(this, push, &kZero, 0);
    }
}

/** phArticulatedCollider::ApplyImpulseAtCenter @ 0x8224FC60 | size: 0xCC | slot 35 — on the root link */
void phArticulatedCollider::ApplyImpulseAtCenter(const phVec4* impulse) {
    phGuestVCall<15>(phGuestPtr(m_pInstance), impulse, &kZero, 0);
    phLinkForce* total = &Body()->Link(0)->m_impulse;
    phAdd3(&total->m_angular, phCross3(kZero, *impulse));
    total->m_linear = total->m_linear + *impulse;
}

/** phArticulatedCollider::ApplyPush @ 0x8224EFA0 | size: 0x24 | slot 36 — an impulse; `scale` is not used */
void phArticulatedCollider::ApplyPush(float, const phVec4* push, const phVec4* point, int component) {
    phGuestVCall<34>(this, push, point, component, static_cast<void*>(nullptr), static_cast<void*>(nullptr));
}

/** phArticulatedCollider::ApplyTurn @ 0x8224EFC8 | size: 0x18 | slot 37 — an angular impulse */
void phArticulatedCollider::ApplyTurn(float, const phVec4* turn, int component) {
    phGuestVCall<38>(this, turn, component);
}

/** phArticulatedCollider::ApplyAngImpulse @ 0x8224EFE0 | size: 0x60 | slot 38 */
void phArticulatedCollider::ApplyAngImpulse(const phVec4* angImpulse, int component) {
    phLinkForce* total = &ComponentLink(component)->m_impulse;
    total->m_angular = total->m_angular + *angImpulse;
}

/** phArticulatedCollider::GetTotalImpulse @ 0x822504A8 | size: 0x80 | slot 39 — over all links */
void phArticulatedCollider::GetTotalImpulse(float timeStep, phVec4* out) const {
    *out = kZero;
    const phArticulatedBody* body = Body();
    for (int i = 0; i < body->m_linkCount; i++) {
        const phArticulatedLink* link = body->Link(i);
        *out = link->m_force.m_linear * timeStep + *out + link->m_impulse.m_linear;
    }
}

// ── Velocity and momentum ───────────────────────────────────────────────────

/** phArticulatedCollider::SetVelocity @ 0x8224F870 | size: 0x58 | slot 40 */
void phArticulatedCollider::SetVelocity(const phVec4* velocity) {
    phCollider::SetVelocity(velocity);
    Body()->SetRootVelocity(&m_velocity);
}

/** phArticulatedCollider::SetMomentum @ 0x8224F8C8 | size: 0x44 | slot 41 */
void phArticulatedCollider::SetMomentum(const phVec4* momentum) {
    phCollider::SetMomentum(momentum);
    Body()->SetRootVelocity(&m_velocity);
}

/** phArticulatedCollider::SetAngVelocity @ 0x8224F910 | size: 0x38 | slot 42 */
void phArticulatedCollider::SetAngVelocity(const phVec4* angVelocity) {
    phCollider::SetAngVelocity(angVelocity);
    Body()->SetRootAngVelocity(&m_angVelocity);
}

/** phArticulatedCollider::SetAngMomentum @ 0x8224F948 | size: 0x44 | slot 43 */
void phArticulatedCollider::SetAngMomentum(const phVec4* angMomentum) {
    phCollider::SetAngMomentum(angMomentum);
    Body()->SetRootAngVelocity(&m_angVelocity);
}

// ── Degrees of freedom ──────────────────────────────────────────────────────

/** phArticulatedCollider::GetDofCount @ 0x8224E248 | size: 0x8 | slot 46 */
int phArticulatedCollider::GetDofCount() const {
    return m_dofCount;
}

/** phArticulatedCollider::UpdateDofs @ 0x82250528 | size: 0x50 | slot 47 */
void phArticulatedCollider::UpdateDofs() {
    m_unk1D4 = 1;
    m_dofCount = Body()->GetJointLimits(&m_dofJoint[0], &m_dofIndex[0], &m_dofRange[0], &m_dofMaxOffset[0],
                                        &m_dofValue[0]);
}

/** phArticulatedCollider::CallJointSlot1 @ 0x822505B0 | size: 0x34 | slot 17 */
void phArticulatedCollider::CallJointSlot1(int index) {
    phGuestVCall<1>(DofJoint(index), m_dofIndex[index]);
}

/** phArticulatedCollider::CallJointSlot5 @ 0x822505E8 | size: 0x34 | slot 51 */
void phArticulatedCollider::CallJointSlot5(int index) {
    phGuestVCall<5>(DofJoint(index), Body(), m_dofJoint[index], m_dofIndex[index]);
}

/** phArticulatedCollider::CallJointSlot6 @ 0x82250578 | size: 0x34 | slot 50 */
void phArticulatedCollider::CallJointSlot6(int index) {
    phGuestVCall<6>(DofJoint(index), Body(), m_dofJoint[index], m_dofIndex[index]);
}

/** phArticulatedCollider::CallJointSlot7 @ 0x82250910 | size: 0x34 | slot 58 */
void phArticulatedCollider::CallJointSlot7(int index) {
    phGuestVCall<7>(DofJoint(index), m_dofIndex[index]);
}

/** phArticulatedCollider::GetJointSlot8 @ 0x8224E280 | size: 0x58 | slot 62 — the value that joint slot 8 writes */
float phArticulatedCollider::GetJointSlot8(int index) const {
    float value;
    phGuestVCall<8>(DofJoint(index), m_dofIndex[index], &value);
    return value;
}

/** phArticulatedCollider::CallJointSlot12 @ 0x822508A8 | size: 0x38 | slot 55 */
void phArticulatedCollider::CallJointSlot12(int index, uint32_t value) {
    phGuestVCall<12>(DofJoint(index), Body(), m_dofJoint[index], m_dofIndex[index], value);
}

/** phArticulatedCollider::UpdateJointStates @ 0x8224F218 | size: 0x8 | slot 59 */
void phArticulatedCollider::UpdateJointStates(float value) {
    Body()->UpdateJointStates(value);
}

/** phArticulatedCollider::GetDofValue @ 0x8224E250 | size: 0x10 | slot 56 */
float phArticulatedCollider::GetDofValue(int index) const {
    return m_dofValue[index];
}

/** phArticulatedCollider::GetDofCorrection @ 0x822508E0 | size: 0x30 | slot 57 */
float phArticulatedCollider::GetDofCorrection(int index) const {
    return m_dofMaxOffset[index] * 0.12f + m_dofRange[index] * g_phRangeFactor;
}

/** phArticulatedCollider::GetDofRange @ 0x8224E260 | size: 0x10 | slot 60 */
float phArticulatedCollider::GetDofRange(int index) const {
    return m_dofRange[index];
}

/** phArticulatedCollider::GetDofMaxOffset @ 0x8224E270 | size: 0x10 | slot 61 */
float phArticulatedCollider::GetDofMaxOffset(int index) const {
    return m_dofMaxOffset[index];
}

} // namespace rage
