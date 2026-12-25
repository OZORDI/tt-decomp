/**
 * ph_collider_math.hpp — small matrix helpers of the collider files. Private to
 * src/physics.
 *
 * The original builds these results from three-lane dot products, which leaves
 * a copy of x in the w lane. The copy is kept because w is stored with the rest.
 */
#pragma once

#include "ph_archetype.hpp"
#include "ph_bound_layout.hpp"
#include "ph_collider.hpp"

#include <float.h>
#include <math.h>

void phMatrix33_Multiply(float* out, const float* a, const float* b);  // @ 0x820D4F88  out = a * b

namespace rage {

extern const phVec4 g_phUnitAxes[3];  // @ 0x825CB790  x, y and z

/** (row0 . v, row1 . v, row2 . v): a world vector in the frame of the matrix. */
inline phVec4 phToLocal(const phMat44& m, const phVec4& v) {
    const float x = phDot3(m.row[0], v);
    return {x, phDot3(m.row[1], v), phDot3(m.row[2], v), x};
}

/** v.x*row0 + v.y*row1 + v.z*row2: a vector of the matrix's frame in the world. */
inline phVec4 phToWorld(const phMat44& m, const phVec4& v) {
    const phVec4* row = m.row;
    const float x = phSumProducts(v, row[0].x, row[1].x, row[2].x);
    return {x, phSumProducts(v, row[0].y, row[1].y, row[2].y), phSumProducts(v, row[0].z, row[1].z, row[2].z), x};
}

/** Unit vector along the first three floats of `in`, or the y axis if they are nearly zero. */
void phVec3_NormalizeOrUp(const float* in, phVec4* out);  // @ 0x8224E398

/** a += b in x, y and z. */
inline void phAdd3(phVec4* a, const phVec4& b) {
    a->x += b.x;
    a->y += b.y;
    a->z += b.z;
}

/** out rows 0 to 2 = columns x, y and z of the four rows of `m`. Row 3 stays. */
inline void phTransposeRotation(phMat44* out, const phMat44& m) {
    const phVec4 x = {m.row[0].x, m.row[1].x, m.row[2].x, m.row[3].x};
    const phVec4 y = {m.row[0].y, m.row[1].y, m.row[2].y, m.row[3].y};
    const phVec4 z = {m.row[0].z, m.row[1].z, m.row[2].z, m.row[3].z};
    out->row[0] = x;
    out->row[1] = y;
    out->row[2] = z;
}

/**
 * Velocity change that turning gives the point at `offsetA` from the center for a
 * unit impulse at `offsetB`. Part of phCollider::GetInvMassMatrix and
 * phConstrainedCollider::GetTurnResponse. Row 3 is not written.
 */
inline void phGetInvInertiaAt(phMat44* out, const phCollider& collider, const phVec4& offsetA, const phVec4& offsetB) {
    alignas(16) phMat44 arms;
    alignas(16) phMat44 response;  // row 3 is not used
    for (int axis = 0; axis < 3; axis++) {
        arms.row[axis] = phCross3(collider.m_matrix.row[axis], offsetA);
        response.row[axis] = phCross3(collider.m_matrix.row[axis], offsetB) * (&collider.m_invAngInertia.x)[axis];
    }
    arms.row[3] = collider.m_matrix.row[3];
    alignas(16) phMat44 armColumns;
    phTransposeRotation(&armColumns, arms);
    phMatrix33_Multiply(&out->row[0].x, &armColumns.row[0].x, &response.row[0].x);
}

/** Keeps the direction of row 1. A row of zeros makes the rotation the identity. */
inline void phOrthonormalizeRotation(phMat44* matrix) {
    phVec4* row = matrix->row;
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

/**
 * Deceleration that phCollider and phArticulatedCollider derive from three
 * damping vectors (constant, linear and quadratic) in the axes of the object.
 * It stops the motion within the step at most. `type` is the first of the three.
 */
inline phVec4 phDampingAcceleration(const phArchetypeDamp* archetype, int type, const phVec4& velocity, float timeStep) {
    const auto vectorOf = [archetype](int index) {
        const float* const damping = archetype->m_damping[index];
        return phVec4{damping[0], damping[1], damping[2], damping[3]};
    };
    phVec4 result = {0.0f, 0.0f, 0.0f, 0.0f};
    if (archetype->IsDampingEnabled(type + 2)) {
        const phVec4 speeds = {fabsf(velocity.x), fabsf(velocity.y), fabsf(velocity.z), velocity.w};
        result = phRoundedScale(phRoundedScale(speeds, velocity), vectorOf(type + 2));
    }
    if (archetype->IsDampingEnabled(type + 1)) {
        result = result + phRoundedScale(vectorOf(type + 1), velocity);
    }
    if (archetype->IsDampingEnabled(type)) {
        const phVec4 constant = vectorOf(type);
        result.x += velocity.x > 0.0f ? constant.x : -constant.x;
        result.y += velocity.y > 0.0f ? constant.y : -constant.y;
        result.z += velocity.z > 0.0f ? constant.z : -constant.z;
    }
    const float stepsPerSecond = timeStep == 0.0f ? FLT_MAX : 1.0f / timeStep;
    for (int axis = 0; axis < 3; axis++) {
        const float speed = (&velocity.x)[axis];
        if (fabsf((&result.x)[axis]) * timeStep > fabsf(speed)) {
            (&result.x)[axis] = speed * stepsPerSecond;
        }
    }
    return result;
}

} // namespace rage

void phVec4_AccumulatePush(phVec4* total, const phVec4* push);  // @ 0x8223ACB0, in ph_collider.cpp
