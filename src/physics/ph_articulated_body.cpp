/**
 * ph_articulated_body.cpp — rage::phArticulatedBody: velocities and forces of a
 * chain of links. See ph_articulated_response.cpp for its inertia.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Joints are called through their vtable; ph_joint.hpp lists the slots.
 */

#include <cmath>
#include <cstring>

#include "ph_physics.hpp"

namespace rage {

namespace {

const phVec4 kZero = {0.0f, 0.0f, 0.0f, 0.0f};
const float kMinSpinSq = 1e-6f;       // @ 0x82079B10
const float kDampingPerSecond = 0.1f;  // @ 0x8202CFE8

/** base + force * s, each lane rounded once. */
inline phLinkForce AddScaled(const phLinkForce& base, const phLinkForce& force, float s) {
    return {phAddScaled(base.m_linear, force.m_linear, s), phAddScaled(base.m_angular, force.m_angular, s)};
}

/** phArticulatedLink::UpdateMotion where the original has it inline. */
inline void ComputeMotion(phArticulatedLink* link) {
    link->m_motion.m_angular = link->m_angVelocity;
    link->m_motion.m_linear = link->m_velocity;
    phAdd3(&link->m_motion.m_linear, phCross3Scalar(link->m_matrix.row[3], link->m_angVelocity));
}

/** The reverse of ComputeMotion. */
inline void ComputeVelocity(phArticulatedLink* link) {
    link->m_angVelocity = link->m_motion.m_angular;
    link->m_velocity = link->m_motion.m_linear;
    phAdd3(&link->m_velocity, phCross3Scalar(link->m_angVelocity, link->m_matrix.row[3]));
}

} // namespace

// ── State ───────────────────────────────────────────────────────────────────

/** phArticulatedBody::ResetPose (57F0) @ 0x822557F0 | size: 0x14C */
void phArticulatedBody::ResetPose() {
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        link->ClearMotion();
        link->m_matrix.row[3] = link->m_startMatrix.row[3];
        ComputeMotion(link);
        for (int row = 0; row < 3; row++) {
            link->m_matrix.row[row] = link->m_startMatrix.row[row];
        }
        m_responseFlags[i] = 0;
    }
    for (int i = 0; i < JointCount(); i++) {
        m_jointState[i] = 0;
    }
}

/**
 * phArticulatedBody::RemoveLink (5940) @ 0x82255940 | size: 0xFC
 *
 * Takes out a link and the joint that connects it to its parent. Children of
 * the link go to its parent.
 */
void phArticulatedBody::RemoveLink(int link) {
    memmove(&m_pLinks[link], &m_pLinks[link + 1], (m_linkCount - link - 1) * sizeof(uint32_t));
    if (link != 0) {
        memmove(&m_pJoints[link - 1], &m_pJoints[link], (m_linkCount - link - 1) * sizeof(uint32_t));
        const int32_t parent = m_parentLink[link - 1];
        for (int i = link; i < m_linkCount - 1; i++) {
            const int32_t other = m_parentLink[i];
            m_parentLink[i - 1] = other == link ? parent : other > link ? other - 1 : other;
        }
    }
    m_linkCount--;
}

/** phArticulatedBody::ClearVelocities (5A40) @ 0x82255A40 | size: 0x110 — then joint slot 17 */
void phArticulatedBody::ClearVelocities() {
    const phSpatialVector zero = phZeroMotion();
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        link->m_velocity = kZero;
        link->m_angVelocity = kZero;
        link->m_motion = zero;
        link->m_motionChange = zero;
        link->m_savedMotion = zero;
    }
    for (int i = 0, count = JointCount(); i < count; i++) {
        Joint(i)->ClearMotions();
    }
}

/** phArticulatedBody::ClearForces (5B50) @ 0x82255B50 | size: 0x110 — then joint slot 16 */
void phArticulatedBody::ClearForces() {
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        link->m_force = phZeroForce();
        link->m_impulse = phZeroForce();
        link->m_velocityForce = phZeroForce();
        link->m_expectedChange = phZeroMotion();
    }
    for (int i = 0, count = JointCount(); i < count; i++) {
        Joint(i)->ClearForces();
    }
}

extern "C" float g_gravity[];      // @ 0x825CBCE0  gravity vector

/** phArticulatedBody::ApplyGravity (5C60) @ 0x82255C60 | size: 0xF4 */
void phArticulatedBody::ApplyGravity() {
    const phVec4 gravity = *reinterpret_cast<const phVec4*>(g_gravity) * m_gravityFactor;
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        alignas(16) const phVec4 force = phRoundedScale(gravity, link->m_mass);
        phAdd3(&link->m_force.m_angular, phCross3Scalar(link->m_matrix.row[3], force));
        link->m_force.m_linear = link->m_force.m_linear + force;
    }
}

// ── Motion ──────────────────────────────────────────────────────────────────

/** phArticulatedBody::ApplyMotionChange (5FE0) @ 0x82255FE0 | size: 0x114 — moves the bodies' impulses into their velocities */
void phArticulatedBody::ApplyMotionChange() {
    UpdateMotionChange();
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        link->m_motion = link->m_motion + link->m_motionChange;
        ComputeVelocity(link);
    }
}

/**
 * phArticulatedBody::DampVelocities (60F8) @ 0x822560F8 | size: 0x204
 *
 * Limits the speed of every link and takes away a tenth of it per second.
 */
void phArticulatedBody::DampVelocities(float maxSpeed, float maxAngSpeed, float timeStep) {
    const float remaining = 1.0f - timeStep * kDampingPerSecond;
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        const float angSpeedSq = phDot3(link->m_angVelocity, link->m_angVelocity);
        if (angSpeedSq > maxAngSpeed * maxAngSpeed) {
            const float inverse = angSpeedSq == 0.0f ? 0.0f : 1.0f / sqrtf(angSpeedSq);
            link->m_angVelocity = link->m_angVelocity * (inverse * maxAngSpeed);
        }
        link->m_angVelocity = link->m_angVelocity * remaining;

        const float speedSq = phDot3(link->m_velocity, link->m_velocity);
        if (speedSq > maxSpeed * maxSpeed) {
            const float inverse = speedSq == 0.0f ? 0.0f : 1.0f / sqrtf(speedSq);
            link->m_velocity = link->m_velocity * (inverse * maxSpeed);
        }
        link->m_velocity = link->m_velocity * remaining;
        ComputeMotion(link);
    }
}

/**
 * phArticulatedBody::UpdateMotionChange (6300) @ 0x82256300 | size: 0x218
 *
 * Sets m_motionChange to what the impulses on all links do together, and clears
 * the impulses. The joints pass each link's own change first towards the root and then
 * the sums back towards the ends.
 */
void phArticulatedBody::UpdateMotionChange() {
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        alignas(16) phSpatialVector change;
        link->m_invChainInertia.Transform(link->m_impulse, &change);
        link->m_motionChange = change;
        link->m_impulse = phZeroForce();
    }

    for (int i = m_linkCount - 2; i >= 0; i--) {
        phJoint* joint = Joint(i);
        phArticulatedLink* parent = Link(m_parentLink[i]);
        joint->PassMotionToParent(&Link(i + 1)->m_motionChange, &joint->m_motionToParent);
        parent->m_motionChange = parent->m_motionChange + joint->m_motionToParent;
    }

    for (int i = 0, count = JointCount(); i < count; i++) {
        phJoint* joint = Joint(i);
        phArticulatedLink* child = Link(i + 1);
        alignas(16) const phSpatialVector fromOthers = Link(m_parentLink[i])->m_motionChange - joint->m_motionToParent;
        joint->PassMotionToChild(&fromOthers, &joint->m_motionToChild);
        child->m_motionChange = child->m_motionChange + joint->m_motionToChild;
    }
}

/**
 * phArticulatedBody::UpdateExpectedChange (6518) @ 0x82256518 | size: 0x2C0
 *
 * As UpdateMotionChange for the forces during `timeStep` and, if wanted, the impulses.
 * Leaves forces, impulses and the joints' own vectors alone.
 */
void phArticulatedBody::UpdateExpectedChange(float timeStep, bool withImpulses) {
    UpdateVelocityForces();
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        const phLinkForce start = withImpulses ? link->m_impulse : phZeroForce();
        alignas(16) const phLinkForce impulse = AddScaled(start, link->m_force + link->m_velocityForce, timeStep);
        alignas(16) phSpatialVector change;
        link->m_invChainInertia.Transform(impulse, &change);
        link->m_expectedChange = change;
    }

    alignas(16) phSpatialVector toParent[32];
    for (int i = m_linkCount - 2; i >= 0; i--) {
        phArticulatedLink* parent = Link(m_parentLink[i]);
        Joint(i)->PassMotionToParent(&Link(i + 1)->m_expectedChange, &toParent[i]);
        parent->m_expectedChange = parent->m_expectedChange + toParent[i];
    }

    for (int i = 0; i < m_linkCount - 1; i++) {
        phArticulatedLink* child = Link(i + 1);
        alignas(16) const phSpatialVector fromOthers = Link(m_parentLink[i])->m_expectedChange - toParent[i];
        alignas(16) phSpatialVector toChild;
        Joint(i)->PassMotionToChild(&fromOthers, &toChild);
        child->m_expectedChange = child->m_expectedChange + toChild;
    }
}

/**
 * phArticulatedBody::ApplyForces (67D8) @ 0x822567D8 | size: 0x190
 *
 * Turns the forces into impulses, then applies all impulses. The effect of
 * m_velocityForce is added link by link, with the opposite sign to that in
 * UpdateExpectedChange.
 */
void phArticulatedBody::ApplyForces(float timeStep) {
    UpdateVelocityForces();
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        alignas(16) phSpatialVector change;
        link->m_invChainInertia.Transform(link->m_velocityForce, &change);
        link->m_motionChange = change * -timeStep;
        link->m_motion = link->m_motion + link->m_motionChange;
        link->m_impulse = AddScaled(link->m_impulse, link->m_force, timeStep);
        link->m_force = phZeroForce();
    }
    ApplyMotionChange();
}

/**
 * phArticulatedBody::UpdateVelocityForces (6E90) @ 0x82256E90 | size: 0x338
 *
 * Sets m_velocityForce, the part of the equations of motion that depends on the
 * velocities alone, for each link and all that hangs on it.
 */
void phArticulatedBody::UpdateVelocityForces() {
    for (int i = 0, count = m_linkCount; i < count; i++) {
        phArticulatedLink* link = Link(i);
        alignas(16) phLinkForce momentum;
        link->m_inertia.Transform(link->m_motion, &momentum);
        alignas(16) phSpatialVector product = link->m_motion;
        phSpatialVector_Cross(&product, &momentum.m_linear);
        link->m_velocityForce = {product.m_angular, product.m_linear};
    }
    for (int i = 0, count = JointCount(); i < count; i++) {
        Joint(i)->m_forceToParent = phZeroForce();
    }

    for (int i = m_linkCount - 2; i >= 0; i--) {
        phJoint* joint = Joint(i);
        phArticulatedLink* parent = Link(m_parentLink[i]);
        const phArticulatedLink* child = Link(i + 1);
        joint->m_velocityProduct = parent->m_motion;
        phSpatialVector_Cross(&joint->m_velocityProduct, &child->m_motion.m_angular);

        alignas(16) phLinkForce force;
        joint->m_childInertia.Transform(joint->m_velocityProduct, &force);
        force = force + child->m_velocityForce;
        joint->PassForceToParent(&force, &joint->m_forceToParent);
        parent->m_velocityForce = parent->m_velocityForce + joint->m_forceToParent;
    }

    for (int i = 0, count = JointCount(); i < count; i++) {
        phJoint* joint = Joint(i);
        const phArticulatedLink* parent = Link(m_parentLink[i]);
        phArticulatedLink* child = Link(i + 1);
        alignas(16) phLinkForce force;
        joint->m_parentInertia.Transform(joint->m_velocityProduct, &force);
        force = phZeroForce() - force + parent->m_velocityForce - joint->m_forceToParent;
        alignas(16) phLinkForce total = child->m_velocityForce;
        joint->AddForceToChild(&force, &total);
        child->m_velocityForce = total;
    }
}

/**
 * phArticulatedBody::Rotate (phBoundCapsule_6C28_fw) @ 0x82256C28 | size: 0x108
 *
 * Turns the whole body about the collider's position; `rotation` is axis times angle.
 */
void phArticulatedBody::Rotate(const phVec4* rotation) {
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        alignas(16) const phVec4 shift = phCross3(*rotation, link->m_matrix.row[3]);
        link->Rotate(rotation);
        link->m_matrix.row[3] = link->m_matrix.row[3] + shift;
        phAdd3(&link->m_motion.m_linear, phCross3Scalar(shift, link->m_motion.m_angular));
    }
}

/**
 * phArticulatedBody::BuildRotation (phBoundCapsule_6D98_g) @ 0x82256D98 | size: 0xF8
 *
 * Rotation about a unit axis, with the axes in columns. Does not use the body.
 */
void phArticulatedBody::BuildRotation(phMat44* out, const phVec4* axis, float angle) {
    const float c = cosf(angle);
    const float s = sinf(angle);
    const float t = 1.0f - c;
    const float x = axis->x, y = axis->y, z = axis->z;
    out->row[0].x = x * x * t + c;
    out->row[0].y = y * (x * t) - z * s;
    out->row[0].z = y * s + z * (x * t);
    out->row[1].x = z * s + y * (x * t);
    out->row[1].y = y * y * t + c;
    out->row[1].z = z * y * t - x * s;
    out->row[2].x = z * (x * t) - y * s;
    out->row[2].y = x * s + z * y * t;
    out->row[2].z = z * z * t + c;
    out->row[3].x = 0.0f;
    out->row[3].y = 0.0f;
    out->row[3].z = 0.0f;
}

/** phArticulatedBody::UpdatePositions (6968) @ 0x82256968 | size: 0x1D8 */
void phArticulatedBody::UpdatePositions(float timeStep) {
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        alignas(16) const phVec4 spin = link->m_angVelocity;
        const float speedSq = phDot3(spin, spin);
        link->m_matrix.row[3] = phAddScaled(link->m_matrix.row[3], link->m_velocity, timeStep);
        if (!(speedSq > kMinSpinSq)) {  // also for NaN
            continue;
        }

        const float speed = sqrtf(speedSq);
        alignas(16) const phVec4 axis = phDivide3(spin, speed);
        alignas(16) phMat44 rotation;
        BuildRotation(&rotation, &axis, speed * timeStep);
        Matrix_MultiplyColumns(&rotation, &link->m_matrix);
        for (int row = 0; row < 3; row++) {
            link->m_matrix.row[row] = rotation.row[row];
        }
    }
}

/** phArticulatedBody::RestoreVelocities (6B40) @ 0x82256B40 | size: 0xE4 */
void phArticulatedBody::RestoreVelocities() {
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        link->m_motion = link->m_savedMotion;
        ComputeVelocity(link);
    }
}

/** phArticulatedBody::ApplyJointLimits (6D30) @ 0x82256D30 | size: 0x68 — joint slot 11 */
void phArticulatedBody::ApplyJointLimits(float timeStep) {
    for (int i = 0, count = JointCount(); i < count; i++) {
        m_jointState[i] = Joint(i)->ApplyLimits(timeStep);
    }
}

/**
 * phArticulatedBody::PlaceLinks (8450) @ 0x82258450 | size: 0xE8
 *
 * Joint slot 0 sets the child's position and velocity from the parent's.
 */
void phArticulatedBody::PlaceLinks() {
    for (int i = 0, count = JointCount(); i < count; i++) {
        phArticulatedLink* child = Link(i + 1);
        Joint(i)->PlaceChild();
        ComputeMotion(child);
    }
}

/** phArticulatedBody::SetRootVelocity (8A30) @ 0x82258A30 | size: 0xE0 — the other links keep their relative motion */
void phArticulatedBody::SetRootVelocity(const phVec4* velocity) {
    const phVec4 change = *velocity - Link(0)->m_velocity;
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        link->m_velocity = link->m_velocity + change;
        ComputeMotion(link);
    }
}

/** phArticulatedBody::SetRootAngVelocity (8B10) @ 0x82258B10 | size: 0x188 — turns the body as a whole */
void phArticulatedBody::SetRootAngVelocity(const phVec4* angVelocity) {
    alignas(16) const phVec4 change = *angVelocity - Link(0)->m_angVelocity;
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        link->m_velocity = phCross3(change, link->m_matrix.row[3]) + link->m_velocity;
        link->m_angVelocity = change + link->m_angVelocity;
        ComputeMotion(link);
    }
}

/**
 * phArticulatedBody::GetJointLimits (8C98) @ 0x82258C98 | size: 0x140
 *
 * One entry in each array for every degree of freedom; returns their number.
 * Joint slot 3 gives the number, slot 4 the values. A range whose sign differs
 * from that of the first value becomes 0.
 */
int phArticulatedBody::GetJointLimits(int32_t* joints, int32_t* dofs, float* ranges, float* maxOffsets,
                                      float* values) {
    int total = 0;
    const int jointCount = JointCount();
    for (int i = 0; i < jointCount; i++) {
        phJoint* joint = Joint(i);
        const int dofCount = joint->CountActiveLimits();
        for (int dof = 0; dof < dofCount; dof++, total++) {
            joints[total] = i;
            int32_t index;
            float first, value, second, third;
            joint->GetLimitState(dof, &index, &first, &value, &second, &third);
            const float range = first - second;
            dofs[total] = index;
            values[total] = value;
            ranges[total] = std::signbit(first) == std::signbit(range) ? range : 0.0f;
            maxOffsets[total] = first - third;
        }
    }
    return total;
}

} // namespace rage
