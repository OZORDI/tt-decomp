/**
 * ph_articulated_body.cpp — rage::phArticulatedBody: velocities, forces and
 * inertia of a chain of links.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Joints are called through their vtable (phJoint1Dof, phJoint3Dof); the slot
 * numbers are given because the purpose of several slots is not known.
 */

#include <cmath>

#include "ph_collider_math.hpp"
#include "ph_physics.hpp"

void Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right);  // @ 0x820C3BC8, in ph_joints.cpp

// Not decompiled yet
void phArticulatedCollider_6BD0_2hr(void* link);                      // @ 0x82126BD0
void phArticulatedCollider_6300_w(void* body);                        // @ 0x82256300
void phArticulatedCollider_71C8_w(void* body, int link, const phVec4* axis, const phVec4* offset);  // @ 0x822571C8
void phArticulatedCollider_7368_w(void* body, int link, const phVec4* axis);  // @ 0x82257368
void phArticulatedCollider_8E48_fw(void* link);                       // @ 0x82258E48  updates m_inertia
void phJoint1Dof_5558(void* out, const void* in);                     // @ 0x82255558
void phJoint3Dof_B498_h(const void* in, void* out);                   // @ 0x8225B498

namespace rage {

namespace {

const phVec4 kZero = {0.0f, 0.0f, 0.0f, 0.0f};
const phVec4 kAxes[3] = {  // @ 0x825CB790
    {1.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 1.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, 1.0f, 0.0f},
};
const float kMinSpinSq = 1e-6f;  // @ 0x82079B10

/** Velocity at the link's position from the one at the collider's position. */
void UpdateVelocity(phArticulatedLink* link) {
    link->m_velocity.m_angular = link->m_angVelocity;
    link->m_velocity.m_linear = link->m_originVelocity;
    phAdd3(&link->m_velocity.m_linear, phCross3(link->m_matrix.row[3], link->m_angVelocity));
}

/** The reverse of UpdateVelocity. */
void UpdateOriginVelocity(phArticulatedLink* link) {
    link->m_angVelocity = link->m_velocity.m_angular;
    link->m_originVelocity = link->m_velocity.m_linear;
    phAdd3(&link->m_originVelocity, phCross3(link->m_angVelocity, link->m_matrix.row[3]));
}

/** phSpatialMatrix_Add @ 0x82255478 | size: 0xDC — fourth rows stay */
void phSpatialMatrix_Add(phSpatialMatrix* total, const phSpatialMatrix* other) {
    for (int block = 0; block < 3; block++) {
        for (int i = 0; i < 3; i++) {
            phVec4* row = &total->m_block[block].row[i];
            *row = *row + other->m_block[block].row[i];
        }
    }
}

} // namespace

// ── State ───────────────────────────────────────────────────────────────────

/** phArticulatedBody::ResetPose (57F0) @ 0x822557F0 | size: 0x14C */
void phArticulatedBody::ResetPose() {
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        phArticulatedCollider_6BD0_2hr(link);
        link->m_matrix.row[3] = link->m_startMatrix.row[3];
        UpdateVelocity(link);
        for (int row = 0; row < 3; row++) {
            link->m_matrix.row[row] = link->m_startMatrix.row[row];
        }
        m_unk1A4[i] = 0;
    }
    for (int i = 0; i < JointCount(); i++) {
        m_jointState[i] = 0;
    }
}

/** phArticulatedBody::ClearVelocities (5A40) @ 0x82255A40 | size: 0x110 — then joint slot 17 */
void phArticulatedBody::ClearVelocities() {
    const phSpatialVector zero = {kZero, kZero};
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        link->m_originVelocity = kZero;
        link->m_angVelocity = kZero;
        link->m_velocity = zero;
        link->m_velocityChange = zero;
        link->m_savedVelocity = zero;
    }
    for (int i = 0, count = JointCount(); i < count; i++) {
        phGuestVCall<17>(Joint(i));
    }
}

/** phArticulatedBody::ClearForces (5B50) @ 0x82255B50 | size: 0x110 — then joint slot 16 */
void phArticulatedBody::ClearForces() {
    const phSpatialVector zero = {kZero, kZero};
    const phLinkForce noForce = {kZero, kZero};
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        link->m_force = noForce;
        link->m_impulse = noForce;
        link->m_unk3D0 = zero;
        link->m_unk430 = zero;
    }
    for (int i = 0, count = JointCount(); i < count; i++) {
        phGuestVCall<16>(Joint(i));
    }
}

extern "C" float g_unk825CBCE0[];  // @ 0x825CBCE0  gravity vector

/** phArticulatedBody::ApplyGravity (5C60) @ 0x82255C60 | size: 0xF4 */
void phArticulatedBody::ApplyGravity() {
    const phVec4 gravity = *reinterpret_cast<const phVec4*>(g_unk825CBCE0) * m_gravityFactor;
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        const phVec4 force = gravity * link->m_mass;
        phAdd3(&link->m_force.m_angular, phCross3(link->m_matrix.row[3], force));
        link->m_force.m_linear = link->m_force.m_linear + force;
    }
}

// ── Inertia ─────────────────────────────────────────────────────────────────

/**
 * phArticulatedBody::UpdateChainInertia (5D58) @ 0x82255D58 | size: 0x1B8
 *
 * Starts from each link's own inertia, adds what every joint passes on from the
 * child to its parent, from the last joint to the first, then from the parent to the
 * child, and inverts the sums.
 */
void phArticulatedBody::UpdateChainInertia() {
    for (int i = 0, count = m_linkCount; i < count; i++) {
        phArticulatedLink* link = Link(i);
        phArticulatedCollider_8E48_fw(link);
        link->m_chainInertia = link->m_inertia;
    }

    const int jointCount = JointCount();
    for (int i = jointCount - 1; i >= 0; i--) {
        uint8_t* joint = static_cast<uint8_t*>(Joint(i));
        phArticulatedLink* parent = Link(m_parentLink[i]);
        phSpatialMatrix* childInertia = reinterpret_cast<phSpatialMatrix*>(joint + 0xF0);
        phSpatialMatrix* parentShare = reinterpret_cast<phSpatialMatrix*>(joint + 0x30);
        *childInertia = Link(i + 1)->m_chainInertia;
        phGuestVCall<20>(joint);
        phGuestVCall<21>(joint, parentShare);
        phSpatialMatrix_Add(&parent->m_chainInertia, parentShare);
    }

    for (int i = 0; i < jointCount; i++) {
        uint8_t* joint = static_cast<uint8_t*>(Joint(i));
        phArticulatedLink* child = Link(i + 1);
        phJoint1Dof_5558(joint + 0x30, &Link(m_parentLink[i])->m_chainInertia);
        phGuestVCall<19>(joint);
        phSpatialMatrix childShare;
        phGuestVCall<22>(joint, &childShare);
        phSpatialMatrix_Add(&child->m_chainInertia, &childShare);
    }

    for (int i = 0, count = m_linkCount; i < count; i++) {
        phArticulatedLink* link = Link(i);
        phJoint3Dof_B498_h(&link->m_chainInertia, &link->m_invChainInertia);
    }
}

/**
 * phArticulatedBody::UpdateResponse (77F0) @ 0x822577F0 | size: 0x128
 *
 * Fills m_axisResponse of every link for a unit impulse along x, y and z at an
 * offset on one link.
 */
void phArticulatedBody::UpdateResponse(int link, const phVec4* offset) {
    for (int axis = 0; axis < 3; axis++) {
        for (int i = 0; i < m_linkCount; i++) {
            Link(i)->m_responseAxis = axis;
        }
        phArticulatedCollider_71C8_w(this, link, &kAxes[axis], offset);
    }
    for (int i = 0; i < m_linkCount; i++) {
        Link(i)->m_responseAxis = 0;
    }
}

/** phArticulatedBody::UpdateAngResponse (7918) @ 0x82257918 | size: 0x118 — for angular impulses */
void phArticulatedBody::UpdateAngResponse(int link) {
    for (int axis = 0; axis < 3; axis++) {
        for (int i = 0; i < m_linkCount; i++) {
            Link(i)->m_responseAxis = axis;
        }
        phArticulatedCollider_7368_w(this, link, &kAxes[axis]);
    }
    for (int i = 0; i < m_linkCount; i++) {
        Link(i)->m_responseAxis = 0;
    }
}

/**
 * phArticulatedBody::GetResponseMatrix (phJoint_7A30_fw) @ 0x82257A30 | size: 0x19C
 *
 * Velocity change of the point at `offset` of one link for a unit impulse along
 * each axis, from the m_axisResponse that UpdateResponse stored. Row 3 of `out`
 * is not written, and the w components have no meaning.
 */
void phArticulatedBody::GetResponseMatrix(int link, const phVec4* offset, phMat44* out) const {
    const phSpatialVector* response = Link(link)->m_axisResponse;

    // Cross product with the offset: angular velocity to velocity of the point.
    out->row[0] = {0.0f, offset->z, -offset->y, -out->row[0].w};
    out->row[1] = {-offset->z, 0.0f, offset->x, -out->row[1].w};
    out->row[2] = {offset->y, -offset->x, 0.0f, -out->row[2].w};

    const phVec4& angX = response[0].m_angular;
    const phVec4& angY = response[1].m_angular;
    const phVec4& angZ = response[2].m_angular;
    const phMat44 angular = {{{angX.x, angY.x, angZ.x, 0.0f},
                              {angX.y, angY.y, angZ.y, 0.0f},
                              {angX.z, angY.z, angZ.z, 0.0f},
                              {0.0f, 0.0f, 0.0f, 0.0f}}};
    Matrix_MultiplyColumns(out, &angular);

    const phVec4& linX = response[0].m_linear;
    const phVec4& linY = response[1].m_linear;
    const phVec4& linZ = response[2].m_linear;
    out->row[0] = out->row[0] + phVec4{linX.x, linY.x, linZ.x, 0.0f};
    out->row[1] = out->row[1] + phVec4{linX.y, linY.y, linZ.y, 0.0f};
    out->row[2] = out->row[2] + phVec4{linX.z, linY.z, linZ.z, 0.0f};
}

// ── Motion ──────────────────────────────────────────────────────────────────

/** phArticulatedBody::ApplyVelocityChange (5FE0) @ 0x82255FE0 | size: 0x114 */
void phArticulatedBody::ApplyVelocityChange() {
    phArticulatedCollider_6300_w(this);
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        link->m_velocity.m_angular = link->m_velocity.m_angular + link->m_velocityChange.m_angular;
        link->m_velocity.m_linear = link->m_velocity.m_linear + link->m_velocityChange.m_linear;
        UpdateOriginVelocity(link);
    }
}

/**
 * phArticulatedBody::BuildRotation (phBoundCapsule_6D98_g) @ 0x82256D98 | size: 0xF8
 *
 * Rotation about a unit axis, with the axes in columns. The original passes the
 * body in r3 and does not use it.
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
        const phVec4 spin = link->m_angVelocity;
        const float speedSq = phDot3(spin, spin);
        link->m_matrix.row[3] = link->m_matrix.row[3] + link->m_originVelocity * timeStep;
        if (speedSq <= kMinSpinSq) {
            continue;
        }

        const float speed = sqrtf(speedSq);
        const phVec4 axis = spin * (1.0f / speed);
        phMat44 rotation;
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
        link->m_velocity = link->m_savedVelocity;
        UpdateOriginVelocity(link);
    }
}

/** phArticulatedBody::UpdateJointStates (6D30) @ 0x82256D30 | size: 0x68 — joint slot 11 */
void phArticulatedBody::UpdateJointStates(float value) {
    for (int i = 0, count = JointCount(); i < count; i++) {
        m_jointState[i] = phGuestVCall<11, uint8_t>(Joint(i), value);
    }
}

/**
 * phArticulatedBody::UpdateLinkVelocities (8450) @ 0x82258450 | size: 0xE8
 *
 * Joint slot 0 sets the child's velocity at the origin.
 */
void phArticulatedBody::UpdateLinkVelocities() {
    for (int i = 0, count = JointCount(); i < count; i++) {
        phArticulatedLink* child = Link(i + 1);
        phGuestVCall<0>(Joint(i));
        UpdateVelocity(child);
    }
}

/** phArticulatedBody::SetRootVelocity (8A30) @ 0x82258A30 | size: 0xE0 — the other links keep their relative motion */
void phArticulatedBody::SetRootVelocity(const phVec4* velocity) {
    const phVec4 change = *velocity - Link(0)->m_originVelocity;
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        link->m_originVelocity = link->m_originVelocity + change;
        UpdateVelocity(link);
    }
}

/** phArticulatedBody::SetRootAngVelocity (8B10) @ 0x82258B10 | size: 0x188 — turns the body as a whole */
void phArticulatedBody::SetRootAngVelocity(const phVec4* angVelocity) {
    const phVec4 change = *angVelocity - Link(0)->m_angVelocity;
    for (int i = 0; i < m_linkCount; i++) {
        phArticulatedLink* link = Link(i);
        link->m_originVelocity = phCross3(change, link->m_matrix.row[3]) + link->m_originVelocity;
        link->m_angVelocity = change + link->m_angVelocity;
        UpdateVelocity(link);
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
        void* joint = Joint(i);
        const int dofCount = phGuestVCall<3, int>(joint);
        for (int dof = 0; dof < dofCount; dof++, total++) {
            joints[total] = i;
            int32_t index;
            float first, value, second, third;
            phGuestVCall<4>(joint, dof, &index, &first, &value, &second, &third);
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
