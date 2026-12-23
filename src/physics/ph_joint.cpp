/**
 * ph_joint.cpp — rage::phJoint, the base of all joints, and the joints' constructors.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstring>

#include "ph_physics.hpp"

static const float kNoLimit = 3.40282347e+38f;  // @ 0x82079AD8, FLT_MAX

namespace rage {

// ── Responses ───────────────────────────────────────────────────────────────

/** Change of the relative turning when a unit moment about `axis` acts between the links. */
static phVec4 GetRelativeResponse(phJoint* joint, const phVec4* axis) {
    const phSpatialMatrix& child = joint->Child()->m_invChainInertia;
    const phSpatialMatrix& parent = joint->Parent()->m_invChainInertia;
    alignas(16) phSpatialVector childChange = {phToLocal(child.m_upper, *axis), phToLocal(child.m_cross, *axis)};
    const phVec4 zero = phSplat(0.0f);
    alignas(16) const phSpatialVector parentChange = {zero - phToLocal(parent.m_upper, *axis),
                                          zero - phToLocal(parent.m_cross, *axis)};
    alignas(16) phSpatialVector passed;
    phGuestVCall<27>(joint, &childChange, &passed);
    phGuestVCall<29>(joint, &parentChange, &childChange);
    return childChange.m_angular - (parentChange.m_angular + passed.m_angular);
}

/** phJoint::GetAxisResponse @ 0x8225AE38 | size: 0x1C0 (was phJoint1Dof_AE38) — the part about `axis` */
float phJoint::GetAxisResponse(const phVec4* axis) {
    return phDot3(*axis, GetRelativeResponse(this, axis));
}

/** phJoint::GetAxisResponseVector @ 0x8225AC88 | size: 0x1B0 */
void phJoint::GetAxisResponseVector(const phVec4* axis, phVec4* outChange) {
    *outChange = GetRelativeResponse(this, axis);
}

// ── State ───────────────────────────────────────────────────────────────────

/** phJoint::ClearForces @ 0x82255318 | slot 16 */
void phJoint::ClearForces() {
    m_forceToParent = phZeroForce();
}

/** phJoint::ClearMotions @ 0x8225B430 | slot 17 */
void phJoint::ClearMotions() {
    m_motionToParent = phZeroMotion();
    m_motionToChild = phZeroMotion();
    m_velocityProduct = phZeroMotion();
}

/** phJoint::IsRigid @ 0x82126CD0 | slot 32 */
bool phJoint::IsRigid() const {
    return m_stiffness == 1.0f;
}

/** phJoint::IsFree @ 0x82126C80 | slot 33 — neither stiff nor driven to a speed */
bool phJoint::IsFree() const {
    return m_stiffness == 0.0f && !DrivesSpeed();
}

} // namespace rage

// ── Constructors ────────────────────────────────────────────────────────────

/** @ 0x8225ABE8 | size: 0x9C. The vtable is that of the abstract base. */
void phJoint_Constructor(void* self) {
    rage::phJoint* joint = static_cast<rage::phJoint*>(self);
    joint->m_pVtable = 0x8204FE9C;
    joint->m_stiffness = 0.0f;
    joint->m_drive = rage::PH_JOINT_DRIVE_NONE;
    joint->m_pParent = 0;
    joint->m_pChild = 0;
    memset(&joint->m_parentInertia, 0, sizeof(rage::phJoint) - offsetof(rage::phJoint, m_parentInertia));
}

/** @ 0x82126D00 | size: 0x98 */
void phJoint1Dof_Constructor(void* self) {
    phJoint_Constructor(self);
    rage::phJoint1Dof* joint = static_cast<rage::phJoint1Dof*>(self);
    joint->m_pVtable = 0x8203315C;
    joint->m_type = 0;
    joint->m_minLimit = -kNoLimit;
    joint->m_maxLimit = kNoLimit;
    joint->m_minSoftLimit = -kNoLimit;
    joint->m_maxSoftLimit = kNoLimit;
    joint->m_angleGain = 200.0f;
    joint->m_speedGain = 10.0f;
    joint->m_targetAngle = 0.0f;
    joint->m_targetSpeed = 0.0f;
    joint->m_maxDrive = 1.0e8f;
    joint->m_minDrive = -1.0e8f;
}

/** @ 0x82126D98 | size: 0x108 */
void phJoint3Dof_Constructor(void* self) {
    phJoint_Constructor(self);
    rage::phJoint3Dof* joint = static_cast<rage::phJoint3Dof*>(self);
    joint->m_pVtable = 0x820331EC;
    joint->m_type = 1;
    joint->m_swingLimitY = joint->m_softSwingLimitY = kNoLimit;
    joint->m_swingLimitX = joint->m_softSwingLimitX = kNoLimit;
    joint->m_twistLimit = joint->m_softTwistLimit = kNoLimit;
    joint->m_hasOvalSwingLimit = 0;
    joint->m_hasTwistLimit = 0;
    joint->m_swingLimitActive = 0;
    joint->m_twistLimitActive = 0;
    joint->m_activeSwingLimit = joint->m_activeSoftSwingLimit = kNoLimit;
    joint->m_activeTwistLimit = joint->m_activeSoftTwistLimit = kNoLimit;
    joint->m_swingSpeed = 0.0f;
    joint->m_twistSpeed = 0.0f;
    joint->m_swingAngle = 0.0f;
    joint->m_twistAngle = 0.0f;
    joint->m_twistAxisScale = 0.0f;
    // w of these is not set
    const auto setAxes = [](phVec4* v, float value) { v->x = v->y = v->z = value; };
    setAxes(&joint->m_angleGain, 200.0f);
    setAxes(&joint->m_speedGain, 10.0f);
    setAxes(&joint->m_maxDrive, 1.0e8f);
    setAxes(&joint->m_minDrive, -1.0e8f);
    joint->m_targetAngles = phSplat(0.0f);
    joint->m_targetSpeeds = phSplat(0.0f);
}
