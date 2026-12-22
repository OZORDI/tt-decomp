/**
 * ph_articulated_link.cpp — rage::phArticulatedLink, one rigid part of a
 * phArticulatedBody.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cmath>

#include "ph_physics.hpp"

void Matrix_FromUnitAxisAngle(phMat44* matrix, const float* axis, float angle);  // @ 0x820C40A8, in ph_bound_misnamed.cpp

namespace rage {

static const float kMinLengthSq = 1.0e-12f;  // @ 0x82079C58

/** phArticulatedLink::Init (phArticulatedCollider_6B10_fw) @ 0x82126B10 | size: 0xC0 — returns the link */
phArticulatedLink* phArticulatedLink::Init() {
    ClearMotion();
    m_force = phZeroForce();
    m_impulse = phZeroForce();
    m_velocityForce = phZeroForce();
    m_expectedChange = phZeroMotion();
    m_responseAxis = 0;
    return this;
}

/** phArticulatedLink::ClearMotion (phArticulatedCollider_6BD0_2hr) @ 0x82126BD0 | size: 0xAC */
void phArticulatedLink::ClearMotion() {
    m_velocity = phSplat(0.0f);
    m_angVelocity = phSplat(0.0f);
    m_motion = phZeroMotion();
    m_velocityForce = phZeroForce();
    m_expectedChange = phZeroMotion();
    m_savedMotion = phZeroMotion();
}

/** phArticulatedLink::UpdateMotion (util_D048) @ 0x8211D048 | size: 0x94 — from the velocities of the link's position */
void phArticulatedLink::UpdateMotion() {
    m_motion.m_angular = m_angVelocity;
    m_motion.m_linear = m_velocity;
    phAdd3(&m_motion.m_linear, phCross3(m_matrix.row[3], m_angVelocity));
}

/** phArticulatedLink::ResetPose (phJoint1Dof_8DD8_p44) @ 0x82258DD8 | size: 0x6C */
void phArticulatedLink::ResetPose() {
    m_matrix.row[3] = m_startMatrix.row[3];
    UpdateMotion();
    for (int i = 0; i < 3; i++) {
        m_matrix.row[i] = m_startMatrix.row[i];
    }
}

/**
 * phInertia_RotateDiagonal (phArticulatedCollider_9108_2hr) @ 0x82259108 | size: 0x16C
 *
 * matrix * diagonal * transpose(matrix), 3x3 part only.
 */
void phInertia_RotateDiagonal(const phMat44* matrix, const phVec4* diagonal, phMat44* out) {
    const phVec4* r = matrix->row;
    const phVec4& d = *diagonal;
    out->row[0].x = d.x * r[0].x * r[0].x + (d.z * r[0].z * r[0].z + d.y * r[0].y * r[0].y);
    out->row[0].y = out->row[1].x =
        r[0].y * d.y * r[1].y + (r[0].x * d.x * r[1].x + r[0].z * d.z * r[1].z);
    out->row[0].z = out->row[2].x =
        r[2].x * r[0].x * d.x + (r[0].y * d.y * r[2].y + r[2].z * r[0].z * d.z);
    out->row[1].y = d.x * r[1].x * r[1].x + (d.z * r[1].z * r[1].z + d.y * r[1].y * r[1].y);
    out->row[1].z = out->row[2].y =
        r[2].x * d.x * r[1].x + (d.y * r[1].y * r[2].y + r[2].z * d.z * r[1].z);
    out->row[2].z = d.x * r[2].x * r[2].x + (d.z * r[2].z * r[2].z + d.y * r[2].y * r[2].y);
}

/**
 * phArticulatedLink::UpdateInertia (phArticulatedCollider_8E48_fw) @ 0x82258E48 | size: 0x178
 *
 * m_inertia about the collider's position from mass, m_angInertia and pose.
 */
void phArticulatedLink::UpdateInertia() {
    // w of these rows is not written
    phMat44& upper = m_inertia.m_upper;
    upper.row[0].x = m_mass, upper.row[0].y = 0.0f, upper.row[0].z = 0.0f;
    upper.row[1].x = 0.0f, upper.row[1].y = m_mass, upper.row[1].z = 0.0f;
    upper.row[2].x = 0.0f, upper.row[2].y = 0.0f, upper.row[2].z = m_mass;
    upper.row[3].x = 0.0f, upper.row[3].y = 0.0f, upper.row[3].z = 0.0f;

    const phVec4& p = m_matrix.row[3];
    const float momentX = p.x * m_mass;
    const float momentY = p.y * m_mass;
    const float momentZ = p.z * m_mass;
    phMat44& cross = m_inertia.m_cross;
    cross.row[0].x = 0.0f, cross.row[0].y = -momentZ, cross.row[0].z = momentY;
    cross.row[1].x = momentZ, cross.row[1].y = 0.0f, cross.row[1].z = -momentX;
    cross.row[2].x = -momentY, cross.row[2].y = momentX, cross.row[2].z = 0.0f;
    cross.row[3].x = 0.0f, cross.row[3].y = 0.0f, cross.row[3].z = 0.0f;

    phMat44& lower = m_inertia.m_lower;
    phInertia_RotateDiagonal(&m_matrix, &m_angInertia, &lower);
    const float xx = p.x * momentX, yy = p.y * momentY, zz = p.z * momentZ;
    lower.row[0].x = lower.row[0].x + zz + yy;
    lower.row[1].y = zz + xx + lower.row[1].y;
    lower.row[2].z = lower.row[2].z + yy + xx;
    lower.row[0].y = lower.row[1].x = lower.row[0].y - p.y * momentX;
    lower.row[0].z = lower.row[2].x = lower.row[0].z - p.z * momentX;
    lower.row[1].z = lower.row[2].y = lower.row[1].z - p.z * momentY;
    lower.row[3] = phSplat(0.0f);
}

/** phArticulatedLink::Rotate (phBoundCapsule_8FC0_g) @ 0x82258FC0 | size: 0x144 — the axes only; axis times angle */
void phArticulatedLink::Rotate(const phVec4* rotation) {
    phVec4 axis = *rotation;
    const float angleSq = phDot3(axis, axis);
    if (!(angleSq > kMinLengthSq)) {
        return;
    }
    const float angle = sqrtf(angleSq);
    axis = axis * (1.0f / angle);
    phTranspose3(&m_matrix);
    phMat44 turn;
    Matrix_FromUnitAxisAngle(&turn, &axis.x, angle);
    Matrix_MultiplyColumns(&m_matrix, &turn);
    phTranspose3(&m_matrix);
}

/**
 * phArticulatedLink::OrthonormalizeMatrix (phJoint1Dof_9278_p42) @ 0x82259278 | size: 0x1B0
 *
 * Keeps the direction of row 1. A row of zeros makes the rotation the identity.
 */
void phArticulatedLink::OrthonormalizeMatrix() {
    phVec4* row = m_matrix.row;
    if (!phAnyNonZero3(row[0]) || !phAnyNonZero3(row[1]) || !phAnyNonZero3(row[2])) {
        for (int i = 0; i < 3; i++) {  // w stays
            row[i].x = i == 0 ? 1.0f : 0.0f;
            row[i].y = i == 1 ? 1.0f : 0.0f;
            row[i].z = i == 2 ? 1.0f : 0.0f;
        }
        return;
    }
    row[1] = phNormalize3(row[1]);
    row[2] = phNormalize3(phCross3(row[0], row[1]));
    row[0] = phCross3(row[1], row[2]);
}

} // namespace rage
