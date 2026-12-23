/**
 * ph_articulated_collider.cpp — rage::phArticulatedCollider: a collider whose
 * motion is that of a phArticulatedBody.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Forces and impulses go to the link that carries the component they act on.
 */

#include "ph_collider_math.hpp"
#include "ph_constraint_solver.hpp"
#include "ph_contact_groups.hpp"
#include "ph_field_access.hpp"
#include "ph_physics.hpp"

#include "game/ball/pong_ball_internal.hpp"  // pongImpactList::Clear, g_phSimulatorPtr
#include "rage/animation/anim_math.hpp"

extern "C" void rage_free(void* block);                        // @ 0x820C00C0
extern "C" void* rage_Alloc(uint32_t size);                    // @ 0x820DEC88
void* rage_DynamicCast(void* object, int sourceOffset, void* sourceType, void* targetType,
                       int isReference);                            // @ 0x82430978  __RTDynamicCast


struct phImpactLayout;
struct phImpactListLayout;
void phImpact_ToWorld(phImpactLayout* impact, const phMat44* matrix);  // @ 0x824112E0
void phImpactList_Constructor(phImpactListLayout* list);         // @ 0x822943E8
bool phImpactList_SortByBoundType(phImpactListLayout* list);     // @ 0x82294600

// Not decompiled yet
int   phBoundComposite_ChildOfPart(const void* composite, int component);    // @ 0x8228F5C8

extern "C" {
extern uint8_t g_phBoundTypeDescriptor[];  // @ 0x825D2C78  type descriptor of rage::phBound
extern uint8_t g_phBoundCompositeTypeDescriptor[];  // @ 0x825D2C94  type descriptor of rage::phBoundComposite
extern float   g_phRangeFactor;  // @ 0x825C5834  1.2
}

namespace rage {

namespace {

const phVec4 kZero = {0.0f, 0.0f, 0.0f, 0.0f};
const phVec4 kUp = {0.0f, 1.0f, 0.0f, 0.0f};  // @ 0x825CB7A0
const float  kMinLengthSq = 1e-12f;           // @ 0x82079C58
const int    kMaxDofs = 93;                   // three for each of 31 joints
const int    kMaxSelfCollisionPairs = 256;

template <class T> void FreeArray(phGuestArray<T>* array) {
    if (array->m_capacity != 0) {
        rage_free(phGuestPtr(array->m_pData));
    }
}

/** @ 0x8240A250, inlined here: memory that the array already has is kept. */
template <class T> void AllocateArray(phGuestArray<T>* array, int count) {
    if (array->m_capacity == 0) {
        array->m_capacity = static_cast<uint16_t>(count);
        array->m_pData = count != 0 ? AddressOf(rage_Alloc(count * sizeof(T))) : 0;
    }
    array->m_count = static_cast<uint16_t>(count);
}

/** Column `axis` of the root link's matrix. */
phVec4 RootAxis(const phArticulatedLink* root, int axis) {
    const phVec4* row = root->m_matrix.row;
    return {(&row[0].x)[axis], (&row[1].x)[axis], (&row[2].x)[axis], (&row[3].x)[axis]};
}

} // namespace

/** phVec3_NormalizeOrUp (E398) @ 0x8224E398 | size: 0x94 — the y axis for a very short vector */
void phVec3_NormalizeOrUp(const float* in, phVec4* out) {
    out->x = in[0];
    out->y = in[1];
    out->z = in[2];  // w stays, and is scaled with the rest
    const float lengthSq = phDot3(*out, *out);
    *out = lengthSq > kMinLengthSq ? *out * (1.0f / sqrtf(lengthSq)) : kUp;
}

// ── State ───────────────────────────────────────────────────────────────────

/** phArticulatedCollider::Construct (phPolytree_E430_w) @ 0x8224E430 | size: 0x150 — m_pBody is not set */
phArticulatedCollider* phArticulatedCollider::Construct() {
    phCollider::Construct();
    m_pVtable = 0x8204FD74;
    m_dofJoint = {};
    m_dofIndex = {};
    m_dofRange = {};
    m_dofMaxOffset = {};
    m_dofValue = {};
    m_selfCollisionA = {};
    m_selfCollisionB = {};
    m_dofCount = 0;
    m_dofsAreValid = 0;
    for (int i = 0; i < 64; i++) {
        m_componentLink[i] = 0;
    }

    AllocateArray(&m_dofJoint, kMaxDofs);
    AllocateArray(&m_dofIndex, kMaxDofs);
    AllocateArray(&m_dofRange, kMaxDofs);
    AllocateArray(&m_dofMaxOffset, kMaxDofs);
    AllocateArray(&m_dofValue, kMaxDofs);
    m_hasSelfCollision = 0;
    AllocateArray(&m_selfCollisionA, kMaxSelfCollisionPairs);
    AllocateArray(&m_selfCollisionB, kMaxSelfCollisionPairs);
    for (int i = 0; i < m_selfCollisionA.m_count; i++) {
        m_selfCollisionA[i] = -1;
        m_selfCollisionB[i] = -1;
    }
    return this;
}

/** phArticulatedCollider::ScalarDestructor @ 0x8224E580 | size: 0xE4 | slot 0 */
void* phArticulatedCollider::ScalarDestructor(uint32_t flags) {
    FreeArray(&m_selfCollisionB);
    FreeArray(&m_selfCollisionA);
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
    m_dofsAreValid = 0;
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
        link->m_velocity = kZero;
        link->m_angVelocity = kZero;
        link->m_motion.m_angular = kZero;
        link->m_motion.m_linear = kZero;
    }
}

/** phArticulatedCollider::ClearAccumulators @ 0x8224E7A0 | size: 0x24 | slot 4 */
void phArticulatedCollider::ClearAccumulators() {
    phCollider::ClearAccumulators();
    Body()->ClearForces();
}

/** phArticulatedCollider::Update @ 0x8224E7C8 | size: 0x25C | slot 5 */
void phArticulatedCollider::Update(float timeStep) {
    phCollider::Update(timeStep);
    Body()->UpdateExpectedChange(timeStep, false);
    if (m_hasSelfCollision != 0) {
        CollideWithItself();
    }
}

/**
 * Tests the pairs of components that can hit each other and reports the impacts
 * to the simulator's contacts. Part of Update in the original.
 */
void phArticulatedCollider::CollideWithItself() {
    const void* instance = phGuestPtr(m_pInstance);
    const phBoundCompositeLayout* composite =
        static_cast<const phBoundCompositeLayout*>(PointerAt(PointerAt(instance, 4), 0xC));
    const phMat44* lastMatrices = phGuestPtr<const phMat44>(composite->m_pLastChildMatrices);
    const phMat44* matrices = phGuestPtr<const phMat44>(composite->m_pChildMatrices);

    alignas(16) phImpactList impacts;
    reinterpret_cast<pongImpactList*>(&impacts)->Clear();
    phImpactList_Constructor(reinterpret_cast<phImpactListLayout*>(&impacts));

    for (int i = 0; i < m_selfCollisionA.m_count; i++) {
        const int32_t componentA = m_selfCollisionA[i];
        if (componentA == -1) {
            break;
        }
        const uint32_t boundA = phGuestPtr<const uint32_t>(composite->m_pChildren)[componentA];
        if (boundA == 0) {
            continue;
        }
        const int32_t componentB = m_selfCollisionB[i];
        const uint32_t boundB = phGuestPtr<const uint32_t>(composite->m_pChildren)[componentB];
        if (boundB == 0) {
            continue;
        }

        const int32_t components[2] = {componentA, componentB};
        for (int side = 0; side < 2; side++) {
            impacts.m_pCollider[side] = 0;
            impacts.m_pBound[side] = side == 0 ? boundA : boundB;
            impacts.m_pInst[side] = m_pInstance;
            impacts.m_pMatrix[side] = AddressOf(&matrices[components[side]]);
            impacts.m_lastMatrix[side] = lastMatrices[components[side]];
        }
        phImpactList_SortByBoundType(reinterpret_cast<phImpactListLayout*>(&impacts));
        impacts.m_firstOfPair = impacts.m_count;
        if (!(phGuestVCall<27, uint32_t>(phGuestPtr(impacts.m_pBound[0]), &impacts) & 0xFF)) {
            continue;
        }

        const bool isSwapped = impacts.m_pBound[0] != boundA;
        for (int j = impacts.m_firstOfPair; j < impacts.m_count; j++) {
            phImpact* impact = &impacts.m_impacts[j];
            phImpact_ToWorld(reinterpret_cast<phImpactLayout*>(impact), &FieldAt<phMat44>(instance, 0x10));
            impact->m_pInst[0] = m_pInstance;
            impact->m_pInst[1] = m_pInstance;
            impact->m_part[0] = isSwapped ? componentB : componentA;
            impact->m_part[1] = isSwapped ? componentA : componentB;
            static_cast<phSimulator*>(g_phSimulatorPtr)
                ->Contacts()
                ->Add(phGuestPtr(m_pInstance), phGuestPtr(m_pInstance), impact, 0);
        }
    }
}

/** phArticulatedCollider::Move @ 0x8224EA28 | size: 0x44 | slot 6 */
void phArticulatedCollider::Move(float timeStep) {
    Body()->UpdatePositions(timeStep);
    Body()->PlaceLinks();
    MoveToRoot();
    Body()->UpdateChainInertia();
}

/** phArticulatedCollider::UpdateWithPush (F040) @ 0x8224F040 | size: 0xA0 | slot 64 */
void phArticulatedCollider::UpdateWithPush(float timeStep) {
    Body()->ApplyMotionChange();
    const float invTimeStep = 1.0f / timeStep;
    Body()->DampVelocities(invTimeStep * 17.0f, invTimeStep * 0.707f, timeStep);
    Body()->UpdatePositions(timeStep);
    Body()->RestoreVelocities();
    Body()->PlaceLinks();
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

    alignas(16) phMat44 rootMatrix;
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
    alignas(16) phVec4 axis;
    phVec3_NormalizeOrUp(turn, &axis);
    axis = axis * Quat_GetAngle(turn);
    Body()->Rotate(&axis);
}

/** phArticulatedCollider::ApplyJointDrives @ 0x8224EBC8 | size: 0x8C | slot 9 — joint slot 18 */
void phArticulatedCollider::ApplyJointDrives() {
    const phArticulatedBody* body = Body();
    for (int i = 0, count = body->JointCount(); i < count; i++) {
        phJoint* joint = body->Joint(i);
        if (joint->m_drive != PH_JOINT_DRIVE_NONE) {
            phGuestVCall<18>(joint);
        }
    }
}

/**
 * phArticulatedCollider::GetMotionPerLink @ 0x8224FF70 | size: 0xE0 | slot 12
 *
 * The squared angular velocities and changes of all links and the root's squared
 * m_expectedChange.m_linear, divided by (links - 1) * timeStep.
 */
float phArticulatedCollider::GetMotionPerLink(float timeStep) {
    Body()->UpdateExpectedChange(timeStep, true);
    const phArticulatedBody* body = Body();
    const phVec4& rootChange = body->Link(0)->m_expectedChange.m_linear;
    float sum = phDot3(rootChange, rootChange);
    for (int i = 0; i < body->m_linkCount; i++) {
        const phArticulatedLink* link = body->Link(i);
        sum += phDot3(link->m_angVelocity, link->m_angVelocity);
        sum += phDot3(link->m_expectedChange.m_angular, link->m_expectedChange.m_angular);
    }
    return sum / (static_cast<float>(body->m_linkCount - 1) * timeStep);
}

/**
 * phArticulatedCollider::SaveVelocities @ 0x8224E2D8 | size: 0xBC | slot 63
 *
 * Moves the links' velocities to m_savedMotion, see RestoreVelocities.
 */
void phArticulatedCollider::SaveVelocities() {
    Body()->ApplyMotionChange();
    const phArticulatedBody* body = Body();
    for (int i = 0; i < body->m_linkCount; i++) {
        phArticulatedLink* link = body->Link(i);
        link->m_savedMotion = link->m_motion;
        link->m_motion.m_linear = kZero;
        link->m_motion.m_angular = kZero;
        link->m_velocity = kZero;
        link->m_angVelocity = kZero;
    }
}

/** phArticulatedCollider::OrthonormalizeMatrix @ 0x82250948 | size: 0x64 | slot 66 */
void phArticulatedCollider::OrthonormalizeMatrix() {
    phCollider::OrthonormalizeMatrix();
    for (int i = 0; i < Body()->m_linkCount; i++) {
        Body()->Link(i)->OrthonormalizeMatrix();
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

    alignas(16) const phVec4 back = kZero - move;
    const phArticulatedBody* body = Body();
    for (int i = 0; i < body->m_linkCount; i++) {
        phArticulatedLink* link = body->Link(i);
        link->m_matrix.row[3] = link->m_matrix.row[3] + back;
        phAdd3(&link->m_motion.m_linear, phCross3(back, link->m_motion.m_angular));
    }
}

/** phArticulatedCollider::LinkOfComponent (E668) @ 0x8224E668 | size: 0x70 */
int phArticulatedCollider::LinkOfComponent(int component) const {
    void* bound = PointerAt(PointerAt(phGuestPtr(m_pInstance), 4), 0xC);
    void* composite = rage_DynamicCast(bound, 0, g_phBoundTypeDescriptor, g_phBoundCompositeTypeDescriptor, 0);
    return m_componentLink[phBoundComposite_ChildOfPart(composite, component)];
}

// ── Mass ────────────────────────────────────────────────────────────────────

/** phArticulatedCollider::GetInertiaMatrix @ 0x822500E8 | size: 0x88 | slot 13 */
void phArticulatedCollider::GetInertiaMatrix(phMat44* out, int component) const {
    *out = ComponentLink(component)->m_chainInertia.m_lower;
}

/** phArticulatedCollider::GetInvInertiaMatrix @ 0x82250170 | size: 0x88 | slot 14 */
void phArticulatedCollider::GetInvInertiaMatrix(phMat44* out, int component) const {
    *out = ComponentLink(component)->m_invChainInertia.m_upper;
}

/**
 * phArticulatedCollider::GetInvMassMatrix @ 0x822501F8 | size: 0x90 | slot 15
 *
 * With `pointB`, only that point and its component are used.
 */
void phArticulatedCollider::GetInvMassMatrix(phMat44* out, const phVec4* pointA, const phVec4* pointB,
                                             int componentA, int componentB) const {
    alignas(16) const phVec4 offset = *(pointB != nullptr ? pointB : pointA) - m_matrix.row[3];
    const int link = LinkOfComponent(pointB != nullptr ? componentB : componentA);
    Body()->GetResponseMatrix(link, &offset, out);
}

/** phArticulatedCollider::GetPointResponseMatrix @ 0x82250050 | size: 0x40 */
void phArticulatedCollider::GetPointResponseMatrix(int link, const phVec4* point, phMat44* out) const {
    alignas(16) const phVec4 offset = *point - m_matrix.row[3];
    Body()->GetPointResponse(link, &offset, out);
}

/** phArticulatedCollider::GetCrossResponseMatrix @ 0x82250090 | size: 0x54 */
void phArticulatedCollider::GetCrossResponseMatrix(int link, const phVec4* point, int otherLink,
                                                   const phVec4* otherPoint, phMat44* out) const {
    alignas(16) const phVec4 offset = *point - m_matrix.row[3];
    alignas(16) const phVec4 otherOffset = *otherPoint - m_matrix.row[3];
    Body()->GetCrossResponse(link, &offset, otherLink, &otherOffset, out);
}

/** phArticulatedCollider::UpdateResponse @ 0x82250818 | size: 0x54 | slot 52 */
void phArticulatedCollider::UpdateResponse(int component, const phVec4* point) {
    alignas(16) const phVec4 offset = *point - m_matrix.row[3];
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
    alignas(16) const phVec4 offset = *point - m_matrix.row[3];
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
    alignas(16) const phVec4 offset = *point - m_matrix.row[3];
    const phSpatialVector& velocity = ComponentLink(component)->m_motion;
    *out = velocity.m_linear;
    phAdd3(out, phCross3(velocity.m_angular, offset));
}

/** phArticulatedCollider::GetPointForceVelocity @ 0x82250370 | size: 0xD0 | slot 19 — `timeStep` is not used */
phVec4 phArticulatedCollider::GetPointForceVelocity(const phVec4* point, float, int component) const {
    alignas(16) const phVec4 offset = *point - m_matrix.row[3];
    const phSpatialVector& change = ComponentLink(component)->m_expectedChange;
    alignas(16) phVec4 velocity = change.m_linear;
    phAdd3(&velocity, phCross3(change.m_angular, offset));
    return velocity;
}

/** phArticulatedCollider::GetForceAngVelocity @ 0x82250440 | size: 0x64 | slot 20 — `timeStep` is not used */
phVec4 phArticulatedCollider::GetForceAngVelocity(float, int component) const {
    return ComponentLink(component)->m_expectedChange.m_angular;
}

// ── Forces ──────────────────────────────────────────────────────────────────

/** phArticulatedCollider::ApplyLinkGravity @ 0x8224F220 | size: 0x8 | slot 22 */
void phArticulatedCollider::ApplyLinkGravity() {
    Body()->ApplyGravity();
}

/** phArticulatedCollider::ApplyDamping @ 0x8224F228 | size: 0x648 | slot 23 — on each link */
void phArticulatedCollider::ApplyDamping(float timeStep) {
    void* archetype = PointerAt(phGuestPtr(m_pInstance), 4);
    if ((phGuestVCall<16, uint32_t>(archetype) & 0xFF) == 0) {
        return;
    }
    const phArchetypeDamp* damping = static_cast<const phArchetypeDamp*>(archetype);

    for (int i = Body()->m_linkCount - 1; i >= 0; i--) {
        phArticulatedLink* link = Body()->Link(i);
        const phMat44& matrix = link->m_matrix;
        const phVec4 slowing = phDampingAcceleration(damping, 0, phToLocal(matrix, link->m_velocity), timeStep);
        alignas(16) const phVec4 force = phToWorld(matrix, slowing * -link->m_mass);
        link->m_force.m_linear = link->m_force.m_linear + force;
        phAdd3(&link->m_force.m_angular, phCross3(matrix.row[3], force));

        alignas(16) const phVec4 angSlowing = phDampingAcceleration(damping, 3, phToLocal(matrix, link->m_angVelocity), timeStep);
        link->m_force.m_angular =
            link->m_force.m_angular + phToWorld(matrix, kZero - phScale(angSlowing, link->m_angInertia));
    }
}

/** phArticulatedCollider::Turn @ 0x8224FD50 | size: 0x8 | slot 25 */
void phArticulatedCollider::Turn(const phVec4* turn) {
    Body()->Rotate(turn);
}

/** phArticulatedCollider::ApplyAngAccelerationX @ 0x8224FDA8 | size: 0x94 | slot 28 — for the root's inertia alone */
void phArticulatedCollider::ApplyAngAccelerationX(float acceleration) {
    const phArticulatedLink* root = Body()->Link(0);
    alignas(16) const phVec4 torque = RootAxis(root, 0) * (root->m_angInertia.x * acceleration);
    phGuestVCall<33>(this, &torque);
}

/** phArticulatedCollider::ApplyAngAccelerationZ @ 0x8224FE40 | size: 0x94 | slot 29 */
void phArticulatedCollider::ApplyAngAccelerationZ(float acceleration) {
    const phArticulatedLink* root = Body()->Link(0);
    alignas(16) const phVec4 torque = RootAxis(root, 2) * (root->m_angInertia.z * acceleration);
    phGuestVCall<33>(this, &torque);
}

/** phArticulatedCollider::ApplyAngAccelerationY @ 0x8224FED8 | size: 0x94 | slot 30 */
void phArticulatedCollider::ApplyAngAccelerationY(float acceleration) {
    const phArticulatedLink* root = Body()->Link(0);
    alignas(16) const phVec4 torque = RootAxis(root, 1) * (root->m_angInertia.y * acceleration);
    phGuestVCall<33>(this, &torque);
}

/** phArticulatedCollider::ApplyForce @ 0x8224FA98 | size: 0xF4 | slot 31 — also notifies the instance */
void phArticulatedCollider::ApplyForce(const phVec4* force, const phVec4* point, int component) {
    phGuestVCall<16>(phGuestPtr(m_pInstance), force, point, component);
    alignas(16) const phVec4 offset = *point - m_matrix.row[3];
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
    alignas(16) const phVec4 offset = *point - m_matrix.row[3];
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
    m_dofsAreValid = 1;
    m_dofCount = Body()->GetJointLimits(&m_dofJoint[0], &m_dofIndex[0], &m_dofRange[0], &m_dofMaxOffset[0],
                                        &m_dofValue[0]);
}

/** phArticulatedCollider::GetDofResponse @ 0x822505B0 | size: 0x34 | slot 17 */
float phArticulatedCollider::GetDofResponse(int index) {
    return phGuestVCall<1, float>(DofJoint(index), m_dofIndex[index]);
}

/** phArticulatedCollider::UpdateLimitResponse @ 0x822505E8 | size: 0x34 | slot 51 */
void phArticulatedCollider::UpdateLimitResponse(int index) {
    phGuestVCall<5>(DofJoint(index), Body(), m_dofJoint[index], m_dofIndex[index]);
}

/** phArticulatedCollider::GetLimitResponse @ 0x82250578 | size: 0x34 | slot 50 */
float phArticulatedCollider::GetLimitResponse(int index) {
    return phGuestVCall<6, float>(DofJoint(index), Body(), m_dofJoint[index], m_dofIndex[index]);
}

/** phArticulatedCollider::ApplyLimitImpulse @ 0x82250910 | size: 0x34 | slot 58 */
void phArticulatedCollider::ApplyLimitImpulse(int index, float impulse) {
    phGuestVCall<7>(DofJoint(index), m_dofIndex[index], impulse);
}

/** phArticulatedCollider::GetLimitSpeed @ 0x8224E280 | size: 0x58 | slot 62 */
float phArticulatedCollider::GetLimitSpeed(int index) const {
    float value;
    phGuestVCall<8>(DofJoint(index), m_dofIndex[index], &value);
    return value;
}

/** phArticulatedCollider::GetLimitResponses @ 0x822508A8 | size: 0x38 | slot 55 */
void phArticulatedCollider::GetLimitResponses(int index, phVec4* out) {
    phGuestVCall<12>(DofJoint(index), Body(), m_dofJoint[index], m_dofIndex[index], out);
}

/** phArticulatedCollider::ApplyJointLimits @ 0x8224F218 | size: 0x8 | slot 59 */
void phArticulatedCollider::ApplyJointLimits(float timeStep) {
    Body()->ApplyJointLimits(timeStep);
}

/**
 * phArticulatedCollider::ApplyForces @ 0x8224EC58 | size: 0x344 | slot 8
 *
 * Solves for the impulses that keep all degrees of freedom within their limits
 * together. A single one needs no system of equations.
 */
void phArticulatedCollider::ApplyForces(float timeStep) {
    Body()->ApplyForces(timeStep);
    if (!m_dofsAreValid) {
        phGuestVCall<47>(this);
        phConstraintSolver* solver = &g_phConstraintSolver;
        if (m_dofCount > 1) {
            solver->m_count = m_dofCount;
            solver->Clear();
            for (int i = 0; i < m_dofCount; i++) {
                phGuestVCall<51>(this, i);
                phGuestPtr<int32_t>(solver->m_pRowKind)[i] = PH_ROW_UNILATERAL;
                phGuestPtr<float>(solver->m_pFriction)[i] = 0.0f;
                const float value = phGuestVCall<56, float>(this, i);
                phGuestPtr<float>(solver->m_pRightSide)[i] = -(phGuestVCall<57, float>(this, i) + value);
                for (int row = 0; row < m_dofCount; row++) {
                    phGuestPtr<float>(solver->m_pMatrix)[solver->m_count * row + i] =
                        phGuestVCall<50, float>(this, row);
                }
            }
            phConstraintSolver::SolveBySweeps(
                solver->m_count, phGuestPtr<float>(solver->m_pMatrix), phGuestPtr<float>(solver->m_pRightSide),
                phGuestPtr<int32_t>(solver->m_pRowKind), phGuestPtr<float>(solver->m_pFriction),
                phGuestPtr<float>(solver->m_pSolution), phGuestPtr<float>(solver->m_pVelocity),
                phGuestPtr<float>(solver->m_pBlockInverses), phGuestPtr<float>(solver->m_pWorkSolution),
                phGuestPtr<float>(solver->m_pWorkVelocity), solver->m_hasWorkSolution != 0, 1e-5f, 32);
            solver->m_hasWorkSolution = 0;
            for (int i = 0; i < m_dofCount; i++) {
                phGuestVCall<58>(this, i, -phGuestPtr<float>(solver->m_pSolution)[i]);
            }
        } else if (m_dofCount == 1) {
            Body()->ApplyJointLimits(timeStep);
        }
    }
    m_dofsAreValid = 0;
    Body()->DampVelocities(500.0f, 12.566371f, timeStep);  // 4 pi

    const phArticulatedLink* link = ComponentLink(0);
    m_velocity = link->m_velocity;
    m_angVelocity = link->m_angVelocity;
    m_momentum = m_velocity * m_mass;
    alignas(16) phMat44 inertia;
    phCollider::GetInertiaMatrix(&inertia);
    m_angMomentum = phToWorld(inertia, m_angVelocity);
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
