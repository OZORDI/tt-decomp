/**
 * ph_joint.cpp — rage::phJoint, the base of all joints, and the joints' constructors.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_physics.hpp"
#include "physics/ph_joint.hpp"

float g_phRangeFactor = 1.2f;  // @ 0x825C5834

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
    joint->PassMotionToParent(&childChange, &passed);
    joint->AddMotionToChild(&parentChange, &childChange);
    return childChange.m_angular - (parentChange.m_angular + passed.m_angular);
}

/** phJoint::GetAxisResponse @ 0x8225AE38 | size: 0x1C0 — the part about `axis` */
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

// ── Constructors ────────────────────────────────────────────────────────────

/** phJoint::phJoint @ 0x8225ABE8 | size: 0x9C */
phJoint::phJoint() {
    m_stiffness = 0.0f;
    m_drive = PH_JOINT_DRIVE_NONE;
    m_pParent = 0;
    m_pChild = 0;
    m_parentInertia = {};
    m_childInertia = {};
    m_motionToParent = phZeroMotion();
    m_motionToChild = phZeroMotion();
    m_forceToParent = phZeroForce();
    m_velocityProduct = phZeroMotion();
}

/** phJoint1Dof::phJoint1Dof @ 0x82126D00 | size: 0x98 */
phJoint1Dof::phJoint1Dof() {
    m_type = 0;
    m_stiffness = 0.0f;
    m_minLimit = -kNoLimit;
    m_maxLimit = kNoLimit;
    m_minSoftLimit = -kNoLimit;
    m_maxSoftLimit = kNoLimit;
    m_angleGain = 200.0f;
    m_speedGain = 10.0f;
    m_targetAngle = 0.0f;
    m_targetSpeed = 0.0f;
    m_maxDrive = 1.0e8f;
    m_minDrive = -1.0e8f;
}

/** phJoint3Dof::phJoint3Dof @ 0x82126D98 | size: 0x108 */
phJoint3Dof::phJoint3Dof() {
    m_type = 1;
    m_stiffness = 0.0f;
    m_swingLimitY = m_softSwingLimitY = kNoLimit;
    m_swingLimitX = m_softSwingLimitX = kNoLimit;
    m_twistLimit = m_softTwistLimit = kNoLimit;
    m_hasOvalSwingLimit = 0;
    m_hasTwistLimit = 0;
    m_swingLimitActive = 0;
    m_twistLimitActive = 0;
    m_activeSwingLimit = m_activeSoftSwingLimit = kNoLimit;
    m_activeTwistLimit = m_activeSoftTwistLimit = kNoLimit;
    m_swingSpeed = 0.0f;
    m_twistSpeed = 0.0f;
    m_swingAngle = 0.0f;
    m_twistAngle = 0.0f;
    m_twistAxisScale = 0.0f;
    // w of these is not set
    const auto setAxes = [](phVec4* v, float value) { v->x = v->y = v->z = value; };
    setAxes(&m_angleGain, 200.0f);
    setAxes(&m_speedGain, 10.0f);
    setAxes(&m_maxDrive, 1.0e8f);
    setAxes(&m_minDrive, -1.0e8f);
    m_targetAngles = phSplat(0.0f);
    m_targetSpeeds = phSplat(0.0f);
}

} // namespace rage
