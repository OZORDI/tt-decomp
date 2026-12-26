/**
 * ph_joint_1dof.cpp — rage::phJoint1Dof, a hinge between two links.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The comments give the slot of each method in the vtable at 0x8203315C.
 */

#include <cmath>

#include "ph_physics.hpp"
#include "rage/math/rounded_product.hpp"

extern "C" float g_phRangeFactor;  // @ 0x825C5834  1.2

namespace rage {

namespace {

const float kNoLimit = 3.40282347e+38f;  // @ 0x82079AD8, FLT_MAX
const float kSoftLimitFactor = 0.12f;    // @ 0x8202D188
const float kMinResponse = 1.0e-12f;     // @ 0x82079C58

/** Column z of the 3x3 part. */
inline phVec4 ThirdAxis(const phMat44& frame) {
    return {frame.row[0].z, frame.row[1].z, frame.row[2].z, 0.0f};
}

/** Column x of the 3x3 part. */
inline phVec4 FirstAxis(const phMat44& frame) {
    return {frame.row[0].x, frame.row[1].x, frame.row[2].x, 0.0f};
}

inline phVec4 Negated(const phVec4& v) {
    return phSplat(0.0f) - v;
}

/** out = in - along * factor * scale * (axis . in): takes away what the joint does not pass on. */
template <class Row> inline void PassWithoutAxis(const Row* in, const phVec4* axis, const phVec4* along, float factor,
                                                 bool add, Row* out, float scale = 1.0f) {
    const phVec4* source = reinterpret_cast<const phVec4*>(in);
    phVec4* target = reinterpret_cast<phVec4*>(out);
    const float amount = -((phDot3(axis[1], source[0]) + phDot3(axis[0], source[1])) * factor * scale);
    for (int i = 0; i < 2; i++) {
        target[i] = phAddScaled(add ? target[i] + source[i] : source[i], along[i], amount);
    }
}

} // namespace

// ── Set-up ──────────────────────────────────────────────────

/** phJoint1Dof::SetAxis @ 0x82259428 | size: 0x298 | slot 13 — `point` and the hinge axis in world space */
void phJoint1Dof::SetAxis(const phVec4* point, const phVec4* axis, phArticulatedLink* parent,
                            phArticulatedLink* child) {
    m_pParent = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(parent));
    m_pChild = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(child));
    phVec4 first, second;
    Vector_GetPerpendicularPair(axis, &first, &second);
    alignas(16) const phMat44 frame = {{{first.x, second.x, axis->x, 0.0f},
                            {first.y, second.y, axis->y, 0.0f},
                            {first.z, second.z, axis->z, 0.0f},
                            {0.0f, 0.0f, 0.0f, 0.0f}}};
    m_frames.Set(*point, frame, parent->m_matrix, child->m_matrix);
    m_axisResponse = kNoLimit;
}

/** phJoint1Dof::SetLimits @ 0x822597E0 | size: 0x2C | slot 14 — the range always contains 0 */
void phJoint1Dof::SetLimits(float minAngle, float maxAngle) {
    m_minLimit = m_minSoftLimit = phSelect(-minAngle, minAngle, 0.0f);
    m_maxLimit = m_maxSoftLimit = phSelect(-maxAngle, 0.0f, maxAngle);
}

/** phJoint1Dof::GetFrames @ 0x82126CF8 | size: 0x8 | slot 15, also of phJoint3Dof */
phJointFrames* phJoint1Dof::GetFrames() {
    return &m_frames;
}

/** phJoint1Dof::ClearMotions @ 0x8225AB78 | size: 0x70 | slot 17 */
void phJoint1Dof::ClearMotions() {
    m_speed = 0.0f;
    m_motionToParent = phZeroMotion();
    m_motionToChild = phZeroMotion();
    m_velocityProduct = phZeroMotion();
}

// ── Position and speed ──────────────────────────────────────────────────────

/**
 * phJoint1Dof::PlaceChild @ 0x82259FF8 | size: 0x318 | slot 0
 *
 * Turns and moves the child so that anchors and hinge axes coincide, and gives it the
 * parent's motion plus its present speed about the hinge.
 */
void phJoint1Dof::PlaceChild() {
    phArticulatedLink* parent = Parent();
    phArticulatedLink* child = Child();
    alignas(16) const phVec4 axis = phToLocal(parent->m_matrix, ThirdAxis(m_frames.m_parentFrame));
    alignas(16) const phVec4 childAxis = phToLocal(child->m_matrix, ThirdAxis(m_frames.m_childFrame));
    alignas(16) phMat44 rotation;
    Matrix_RotationBetween(&rotation, &childAxis, &axis);
    alignas(16) const phMat44 oldMatrix = child->m_matrix;
    Matrix_MultiplyColumns(&rotation, &oldMatrix);
    for (int i = 0; i < 3; i++) {
        child->m_matrix.row[i] = rotation.row[i];
    }

    const phVec4 anchor = phToLocal(parent->m_matrix, m_frames.m_parentAnchor) + parent->m_matrix.row[3];
    alignas(16) const phVec4 childArm = phToLocal(child->m_matrix, m_frames.m_childAnchor);
    child->m_matrix.row[3] = anchor - childArm;

    const float speed = phDot3(axis, child->m_angVelocity) - phDot3(axis, parent->m_angVelocity);
    child->m_angVelocity = axis * speed + parent->m_angVelocity;
    child->m_velocity =
        phCross3(parent->m_angVelocity, anchor - parent->m_matrix.row[3]) + parent->m_velocity;
    child->m_velocity = child->m_velocity - phCross3(child->m_angVelocity, childArm);
}

/** phJoint1Dof::GetWorldAnchor @ 0x82126EA0 | size: 0x58 | slot 2, also of phJoint3Dof */
void phJoint1Dof::GetWorldAnchor(phVec4* out) const {
    *out = phToLocal(Child()->m_matrix, m_frames.m_childAnchor) + Child()->m_matrix.row[3];
}

/** phJoint1Dof::UpdateAngle (96C0) @ 0x822596C0 | size: 0x11C — of the first axes about m_axis */
void phJoint1Dof::UpdateAngle() {
    alignas(16) const phVec4 parentFirst = phToLocal(Parent()->m_matrix, FirstAxis(m_frames.m_parentFrame));
    alignas(16) const phVec4 childFirst = phToLocal(Child()->m_matrix, FirstAxis(m_frames.m_childFrame));
    const float cosine = phDot3(childFirst, parentFirst);
    m_angle = atan2f(phDot3(childFirst, phCross3(m_axis.m_angular, parentFirst)), cosine);
}

/** Speed of the child relative to the parent about the hinge. */
static float ComputeSpeed(const phJoint1Dof& joint) {
    return phDot3(joint.m_axis.m_angular, joint.Child()->m_angVelocity) -
           phDot3(joint.m_axis.m_angular, joint.Parent()->m_angVelocity);
}

// ── Limits ──────────────────────────────────────────────────────────────────

/**
 * phJoint1Dof::UpdateLimitSide (9810) @ 0x82259810 | size: 0x100
 *
 * Finds which soft limit the angle has reached. If there is one, m_speed is
 * updated too, and unless `outSide` is null the angle past the hard and the soft limit is given.
 */
bool phJoint1Dof::UpdateLimitSide(int32_t* outSide, float* outPastLimit, float* outPastSoftLimit, float* outSpeed) {
    UpdateAngle();
    float pastSoftLimit = m_angle - m_maxSoftLimit;
    float pastLimit = m_angle - m_maxLimit;
    if (pastSoftLimit >= 0.0f) {
        m_limitSide = 1;
    } else {
        pastSoftLimit = m_angle - m_minSoftLimit;
        pastLimit = m_angle - m_minLimit;
        if (!(pastSoftLimit <= 0.0f)) {
            m_limitSide = 0;
            return false;
        }
        m_limitSide = -1;
    }

    m_speed = ComputeSpeed(*this);
    if (outSide != nullptr) {
        *outSide = m_limitSide;
        *outPastLimit = pastLimit;
        *outPastSoftLimit = pastSoftLimit;
        *outSpeed = m_speed;
    }
    return true;
}

/** phJoint1Dof::CountActiveLimits @ 0x82259910 | size: 0x44 | slot 3 */
int phJoint1Dof::CountActiveLimits() {
    return UpdateLimitSide(nullptr, nullptr, nullptr, nullptr) ? 1 : 0;
}

/** phJoint1Dof::GetLimitState @ 0x82259958 | size: 0x6C | slot 4 — signs such that the limit is an upper one */
void phJoint1Dof::GetLimitState(int axis, int32_t* outIndex, float* outAngle, float* outSpeed, float* outLimit,
                                float* outSoftLimit) {
    (void)axis;
    *outIndex = 0;
    if (m_limitSide == -1) {
        *outAngle = -m_angle;
        *outLimit = -m_minLimit;
        *outSoftLimit = -m_minSoftLimit;
        *outSpeed = -m_speed;
    } else {
        *outAngle = m_angle;
        *outLimit = m_maxLimit;
        *outSoftLimit = m_maxSoftLimit;
        *outSpeed = m_speed;
    }
}

/** phJoint1Dof::UpdateLimitResponse @ 0x822599C8 | size: 0x74 | slot 5 */
void phJoint1Dof::UpdateLimitResponse(phArticulatedBody* body, int joint, int axis) const {
    (void)axis;
    if (m_limitSide == 1) {
        body->UpdateJointResponse(joint, &m_axis.m_angular);
    } else {
        alignas(16) const phVec4 lowerAxis = Negated(m_axis.m_angular);
        body->UpdateJointResponse(joint, &lowerAxis);
    }
}

/** phJoint1Dof::GetLimitResponse @ 0x82259A40 | size: 0x6C | slot 6 — change of speed, after a response update */
float phJoint1Dof::GetLimitResponse(const phArticulatedBody* body, int joint, int axis) const {
    (void)axis;
    const phJoint* other = body->Joint(joint);
    const phArticulatedLink* parent = other->Parent();
    const phArticulatedLink* child = other->Child();
    const float change = phDot3(m_axis.m_angular, child->Response()->m_angular -
                                                      parent->Response()->m_angular);
    return m_limitSide == -1 ? -change : change;
}

/** Turns the links against each other. */
static void AddAngularImpulse(const phJoint& joint, const phVec4& impulse) {
    joint.Child()->m_impulse.m_angular = joint.Child()->m_impulse.m_angular + impulse;
    joint.Parent()->m_impulse.m_angular = joint.Parent()->m_impulse.m_angular + Negated(impulse);
}

/** phJoint1Dof::ApplyLimitImpulse @ 0x82259B78 | size: 0x6C | slot 7 */
void phJoint1Dof::ApplyLimitImpulse(int axis, float impulse) const {
    (void)axis;
    AddAngularImpulse(*this, m_axis.m_angular * (m_limitSide == 1 ? impulse : -impulse));
}

/** phJoint1Dof::GetLimitSpeed @ 0x82259BE8 | size: 0x64 | slot 8 — towards the limit; updates m_speed */
void phJoint1Dof::GetLimitSpeed(int axis, float* outSpeed) {
    (void)axis;
    m_speed = ComputeSpeed(*this);
    *outSpeed = m_limitSide == -1 ? -m_speed : m_speed;
}

/** phJoint1Dof::GetLimitAxis @ 0x82259AB8 | size: 0x78 | slot 9 */
void phJoint1Dof::GetLimitAxis(int axis, phVec4* outAxis, phVec4* outPosition) const {
    (void)axis;
    *outAxis = m_axis.m_angular;
    GetWorldAnchor(outPosition);
    if (m_limitSide == -1) {
        *outAxis = Negated(*outAxis);
    }
}

/** phJoint1Dof::GetLimitForce @ 0x82259B30 | size: 0x44 | slot 10 — unit moment about the limit's axis */
void phJoint1Dof::GetLimitForce(int axis, phLinkForce* out) const {
    (void)axis;
    out->m_linear = phSplat(0.0f);
    out->m_angular = m_axis.m_angular;
    if (m_limitSide == -1) {
        out->m_angular = Negated(out->m_angular);
    }
}

/**
 * phJoint1Dof::ApplyLimits @ 0x82259C50 | size: 0x1A4 | slot 11
 *
 * If a limit acts, applies an impulse that stops the motion towards it and turns the
 * joint back, softly past the soft limit and strongly past the hard one. Returns whether one acts.
 */
bool phJoint1Dof::ApplyLimits(float timeStep) {
    const float kRebound = -0.0f;  // @ 0x82079D18  part of the speed that is given back
    int32_t side;
    float pastLimit, pastSoftLimit, speed;
    if (!UpdateLimitSide(&side, &pastLimit, &pastSoftLimit, &speed)) {
        return false;
    }

    const float response = GetAxisResponse(&m_axis.m_angular);
    float impulse = 0.0f;
    if (side == 1 ? speed > 0.0f : speed < 0.0f) {
        impulse = -(speed / response);
        speed *= kRebound;
    }

    const float change = rage::RoundedProduct(speed, timeStep);
    pastSoftLimit += change;
    pastLimit += change;
    if (side == 1 ? pastSoftLimit > 0.0f : pastSoftLimit < 0.0f) {
        const float invResponse = 1.0f / response;
        impulse -= invResponse * pastSoftLimit * kSoftLimitFactor;
        if (side == 1 ? pastLimit > 0.0f : pastLimit < 0.0f) {
            impulse -= invResponse * pastLimit * g_phRangeFactor;
        }
    }
    AddAngularImpulse(*this, m_axis.m_angular * impulse);
    return true;
}

/** phJoint1Dof::GetLimitResponses @ 0x82259DF8 | size: 0x60 | slot 12 — for the three response axes */
void phJoint1Dof::GetLimitResponses(const phArticulatedBody* body, int joint, int axis, phVec4* out) const {
    (void)axis;
    body->GetJointResponses(joint, &m_axis.m_angular, out);
    if (m_limitSide == -1) {
        *out = Negated(*out);
    }
}

// ── Drive ───────────────────────────────────────────────────────────────────

/** phJoint1Dof::ApplyDrive @ 0x82259E58 | size: 0x1A0 | slot 18 — torque towards the target angle and speed */
void phJoint1Dof::ApplyDrive() {
    float fromAngle = 0.0f;
    if (DrivesAngle()) {
        UpdateAngle();
        fromAngle = rage::RoundedProduct(m_targetAngle - m_angle, m_angleGain);
    }
    float fromSpeed = 0.0f;
    if (DrivesSpeed()) {
        m_speed = ComputeSpeed(*this);
        fromSpeed = rage::RoundedProduct(m_targetSpeed - m_speed, m_speedGain);
    }

    const float response = GetAxisResponse(&m_axis.m_angular);
    if (!(response > kMinResponse)) {
        return;
    }
    float torque = (fromSpeed + fromAngle) / response;
    torque = phSelect(torque - m_minDrive, torque, m_minDrive);
    torque = phSelect(torque - m_maxDrive, m_maxDrive, torque);
    alignas(16) const phVec4 moment = m_axis.m_angular * torque;
    Child()->m_force.m_angular = Child()->m_force.m_angular + moment;
    Parent()->m_force.m_angular = Parent()->m_force.m_angular + Negated(moment);
}

// ── Responses ───────────────────────────────────────────────────────────────

/** phJoint1Dof::GetResponse @ 0x82259AB0 | size: 0x8 | slot 1 */
float phJoint1Dof::GetResponse(int axis) {
    (void)axis;
    return GetAxisResponse(&m_axis.m_angular);
}

/** phJoint1Dof::UpdateResponses @ 0x8225A310 | size: 0x34 | slot 31 */
void phJoint1Dof::UpdateResponses() {
    m_axisResponse = GetAxisResponse(&m_axis.m_angular);
}

/** phJoint1Dof::UpdateChildFactor @ 0x8225A348 | size: 0x168 | slot 20 — m_axis and what follows from the child */
void phJoint1Dof::UpdateChildFactor() {
    const phArticulatedLink* child = Child();
    m_axis.m_angular = phToLocal(child->m_matrix, ThirdAxis(m_frames.m_childFrame));
    alignas(16) const phVec4 anchor = phToLocal(child->m_matrix, m_frames.m_childAnchor) + child->m_matrix.row[3];
    m_axis.m_linear = phCross3(anchor, m_axis.m_angular);

    m_childInertia.Transform(m_axis, &m_childAxisForce);
    m_childAxisInertia = phSpatialDot(m_axis, m_childAxisForce);
    m_childFactor = (1.0f - m_stiffness) * (1.0f / m_childAxisInertia);
}

/** phJoint1Dof::UpdateParentFactor @ 0x8225A4B0 | size: 0x90 | slot 19 — after slot 20 */
void phJoint1Dof::UpdateParentFactor() {
    m_parentInertia.Transform(m_axis, &m_parentAxisForce);
    const float freedom = 1.0f - m_stiffness;
    m_parentFactor =
        freedom / (m_childAxisInertia * m_stiffness + freedom * phSpatialDot(m_axis, m_parentAxisForce));
}

/** phJoint1Dof::GetInertiaForParent @ 0x8225A540 | size: 0x50 | slot 21 */
void phJoint1Dof::GetInertiaForParent(phSpatialMatrix* out) const {
    out->SetOuterProduct(m_childAxisForce, m_childFactor);
    out->SubtractFrom(m_childInertia);
}

/** phJoint1Dof::GetInertiaForChild @ 0x8225A590 | size: 0x50 | slot 22 */
void phJoint1Dof::GetInertiaForChild(phSpatialMatrix* out) const {
    out->SetOuterProduct(m_parentAxisForce, m_parentFactor);
    out->SubtractFrom(m_parentInertia);
}

// ── Passing forces and motions ──────────────────────────────────────────────

/** phJoint1Dof::PassForceToChild @ 0x8225A758 | size: 0xA8 | slot 23 */
void phJoint1Dof::PassForceToChild(const phLinkForce* in, phLinkForce* out) const {
    PassWithoutAxis(in, &m_axis.m_angular, &m_parentAxisForce.m_linear, m_parentFactor, false, out);
}

/**
 * phJoint1Dof::PassForceToParent @ 0x8225A5E0 | size: 0xBC | slot 24
 *
 * m_childFactor already contains 1 - stiffness; only this method applies it again.
 */
void phJoint1Dof::PassForceToParent(const phLinkForce* in, phLinkForce* out) const {
    PassWithoutAxis(in, &m_axis.m_angular, &m_childAxisForce.m_linear, m_childFactor, false, out, 1.0f - m_stiffness);
}

/** phJoint1Dof::AddForceToParent @ 0x8225A6A0 | size: 0xB8 | slot 25 */
void phJoint1Dof::AddForceToParent(const phLinkForce* in, phLinkForce* inOut) const {
    PassWithoutAxis(in, &m_axis.m_angular, &m_childAxisForce.m_linear, m_childFactor, true, inOut);
}

/** phJoint1Dof::AddForceToChild @ 0x8225A800 | size: 0xB8 | slot 26 */
void phJoint1Dof::AddForceToChild(const phLinkForce* in, phLinkForce* inOut) const {
    PassWithoutAxis(in, &m_axis.m_angular, &m_parentAxisForce.m_linear, m_parentFactor, true, inOut);
}

/** phJoint1Dof::PassMotionToParent @ 0x8225AA18 | size: 0xA8 | slot 27 */
void phJoint1Dof::PassMotionToParent(const phSpatialVector* in, phSpatialVector* out) const {
    PassWithoutAxis(in, &m_parentAxisForce.m_linear, &m_axis.m_angular, m_parentFactor, false, out);
}

/** phJoint1Dof::PassMotionToChild @ 0x8225A8B8 | size: 0xA8 | slot 28 */
void phJoint1Dof::PassMotionToChild(const phSpatialVector* in, phSpatialVector* out) const {
    PassWithoutAxis(in, &m_childAxisForce.m_linear, &m_axis.m_angular, m_childFactor, false, out);
}

/** phJoint1Dof::AddMotionToChild @ 0x8225A960 | size: 0xB8 | slot 29 */
void phJoint1Dof::AddMotionToChild(const phSpatialVector* in, phSpatialVector* inOut) const {
    PassWithoutAxis(in, &m_childAxisForce.m_linear, &m_axis.m_angular, m_childFactor, true, inOut);
}

/** phJoint1Dof::AddMotionToParent @ 0x8225AAC0 | size: 0xB8 | slot 30 */
void phJoint1Dof::AddMotionToParent(const phSpatialVector* in, phSpatialVector* inOut) const {
    PassWithoutAxis(in, &m_parentAxisForce.m_linear, &m_axis.m_angular, m_parentFactor, true, inOut);
}

} // namespace rage
