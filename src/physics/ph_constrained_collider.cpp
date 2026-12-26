/**
 * ph_constrained_collider.cpp — rage::phConstrainedCollider: a collider that can
 * move and turn in some directions only.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Two things restrict the object: the freedoms remove parts of every push, turn
 * and velocity, and the limits put back an object that has gone too far.
 */

#include "ph_constrained_collider.hpp"
#include "ph_collider_math.hpp"
#include "ph_field_access.hpp"
#include "ph_inst.hpp"
#include "ph_spatial_math.hpp"

#include "rage/animation/anim_math.hpp"
#include "rage/rage_allocator.h"

#include <float.h>
#include <math.h>

void ph_SinCos(float* outCos, float* outSin, float angle);  // @ 0x820D04F0
float ph_Atan2fSafe(float y, float x);                      // @ 0x820D0550
void Matrix_RotateLocalX(phMat44* matrix, float angle);     // @ 0x820D05A0
void Matrix_RotateLocalY(phMat44* matrix, float angle);     // @ 0x82111EA0
void Matrix_RotateLocalZ(phMat44* matrix, float angle);     // @ 0x82175D88

extern float g_gravity[];                                   // @ 0x825CBCE0  gravity vector

namespace rage {

namespace {


const phVec4 kZero = {0.0f, 0.0f, 0.0f, 0.0f};
const phVec4 kUp = {0.0f, 1.0f, 0.0f, 0.0f};  // @ 0x825CB7A0
const float  kHalfPi = 1.57079637f;           // @ 0x8202CFF0
const float  kPi = 3.14159274f;               // @ 0x82079B30
const float  kDefaultRestitution = 0.2f;      // @ 0x825C8084
const float  kMinPushSq = 1e-6f;              // @ 0x82079B10
const float  kMinLengthSq = 1e-12f;           // @ 0x82079C58

float Component(const phVec4& v, int axis) {
    return (&v.x)[axis];
}

/** The sign bit, so true for -0 as well. */
bool IsNegative(float value) {
    return __builtin_signbit(value) != 0;
}

/** Unit vector along `axis`, or against it. */
phVec4 AxisVector(int axis, float sign) {
    alignas(16) phVec4 v = kZero;
    (&v.x)[axis] = sign;
    return v;
}

/** Sets rows 0 to 2 to zero. */
void ClearRotation(phMat44* m) {
    m->row[0] = m->row[1] = m->row[2] = kZero;
}

/** Leaves of `v` what `freedom` allows. */
void Constrain(phVec4* v, int32_t freedom, const phVec4& axis) {
    if (freedom == phConstrainedCollider::FREEDOM_NONE) {
        *v = kZero;
    } else if (freedom == phConstrainedCollider::FREEDOM_ALONG_AXIS) {
        *v = axis * phDot3(*v, axis);
    } else if (freedom == phConstrainedCollider::FREEDOM_ACROSS_AXIS) {
        *v = phSubtractScaled(*v, axis, phDot3(*v, axis));
    }
}

/**
 * Axis, not of unit length, of the rotation from quaternion `rest` to `rotation`:
 * the first three components of conjugate(rest) * rotation.
 */
phVec4 AxisFromRest(const float* rotation, const float* rest) {
    const float x = rotation[0], y = rotation[1], z = rotation[2], w = rotation[3];
    const float restX = rest[0], restY = rest[1], restZ = rest[2], restW = rest[3];
    return {restW * x - phProduct(w, restX) - z * restY + y * restZ,
            y * restW - (restZ * x + phProduct(restY, w)) + z * restX,
            z * restW - (restX * y + phProduct(restZ, w)) + restY * x, 0.0f};
}

/** The same axis with the products added in the order of the original's code for a turn along the axis. */
phVec4 AxisFromRestAlongAxis(const float* rotation, const float* rest) {
    const float x = rotation[0], y = rotation[1], z = rotation[2], w = rotation[3];
    const float restX = rest[0], restY = rest[1], restZ = rest[2], restW = rest[3];
    return {restW * x - phProduct(restY, z) - w * restX + y * restZ,
            restW * y - phProduct(restZ, x) - restY * w + z * restX,
            restW * z - phProduct(restZ, w) - y * restX + restY * x, 0.0f};
}

/** Angle between two unit vectors. */
float AngleBetweenUnits(const phVec4& a, const phVec4& b) {
    const float cosine = phDot3(a, b);
    if (cosine >= 1.0f) {
        return 0.0f;
    }
    return cosine <= -1.0f ? kPi : static_cast<float>(acos(cosine));
}

/**
 * How far the collider is beyond its position limits, and the direction back.
 * Returns false within the limits. Part of CanMove and KeepPositionInLimits.
 *
 * Outside of a box it is the axis with the largest distance that counts, inside
 * of a forbidden box the side that is nearest.
 */
bool FindPositionError(const phConstrainedCollider* collider, phVec4* outDirection, float* outDepth) {
    const phVec4& position = collider->m_matrix.row[3];
    bool  found = false;
    float depth = 0.0f;
    phVec4 direction = kZero;

    if (collider->m_positionLimit == phConstrainedCollider::POSITION_INSIDE) {
        for (int axis = 0; axis < 3; axis++) {
            const float at = Component(position, axis);
            const float low = Component(collider->m_minPosition, axis);
            const float high = Component(collider->m_maxPosition, axis);
            if (low != FLT_MAX && at < low && (!found || low - at > depth)) {
                depth = low - at;
                direction = AxisVector(axis, 1.0f);
                found = true;
            }
            if (high != FLT_MAX && at > high && (!found || at - high > depth)) {
                depth = at - high;
                direction = AxisVector(axis, -1.0f);
                found = true;
            }
        }
    } else if (collider->m_positionLimit == phConstrainedCollider::POSITION_OUTSIDE) {
        // Here the object has to be above m_minPosition or below m_maxPosition on one axis
        for (int axis = 0; axis < 3; axis++) {
            const float at = Component(position, axis);
            const float above = Component(collider->m_minPosition, axis);
            const float below = Component(collider->m_maxPosition, axis);
            if ((above != FLT_MAX && at > above) || (below != FLT_MAX && at < below)) {
                *outDirection = direction;
                *outDepth = depth;
                return false;
            }
        }
        for (int axis = 0; axis < 3; axis++) {
            const float at = Component(position, axis);
            const float above = Component(collider->m_minPosition, axis);
            const float below = Component(collider->m_maxPosition, axis);
            if (above == FLT_MAX || below == FLT_MAX) {
                continue;
            }
            const float up = above - at;
            const float down = at - below;
            if (up > down) {
                if (!found || down < depth) {
                    depth = down;
                    direction = AxisVector(axis, -1.0f);
                    found = true;
                }
            } else if (!found || up < depth) {
                depth = up;
                direction = AxisVector(axis, 1.0f);
                found = true;
            }
        }
    }
    *outDirection = direction;
    *outDepth = depth;
    return found;
}

/** Part of KeepRotationInLimits: turns about one of the object's own axes. */
void RotateLocal(phMat44* matrix, int axis, float angle) {
    if (axis == 0) {
        Matrix_RotateLocalX(matrix, angle);
    } else if (axis == 1) {
        Matrix_RotateLocalY(matrix, angle);
    } else {
        Matrix_RotateLocalZ(matrix, angle);
    }
}

} // namespace

// ── Life cycle ──────────────────────────────────────────────────────────────

/** phConstrainedCollider::phConstrainedCollider @ 0x822DA7E8 | size: 0x130 — free in every direction and without limits */
phConstrainedCollider::phConstrainedCollider() {
    m_pushAxis = kUp;
    m_turnAxis = kUp;
    m_pushFreedom = FREEDOM_ALL;
    m_turnFreedom = FREEDOM_ALL;
    m_restRotation[0] = 0.0f;
    m_restRotation[1] = 0.0f;
    m_restRotation[2] = 0.0f;
    m_restRotation[3] = 1.0f;
    m_maxAngle = phSplat(kHalfPi);
    m_minAngle = phSplat(-kHalfPi);
    m_turnRestitution = kDefaultRestitution;
    m_turnLimit = 0;
    m_gravityPoint = kZero;
    m_maxPosition = phSplat(FLT_MAX);
    m_minPosition = phSplat(FLT_MAX);
    m_pushRestitution = kDefaultRestitution;
    m_positionLimit = 0;
}

/** phConstrainedCollider::~phConstrainedCollider @ 0x822DA918 | size: 0x48 | slot 0 */
phConstrainedCollider::~phConstrainedCollider() {}

// ── Freedoms ────────────────────────────────────────────────────────────────

/** phConstrainedCollider::ConstrainPush @ 0x822DBAA8 | size: 0xA0 */
void phConstrainedCollider::ConstrainPush(phVec4* push) const {
    Constrain(push, m_pushFreedom, m_pushAxis);
}

/** phConstrainedCollider::ConstrainTurn @ 0x822DBB48 | size: 0xA0 */
void phConstrainedCollider::ConstrainTurn(phVec4* turn) const {
    Constrain(turn, m_turnFreedom, m_turnAxis);
}

/** phConstrainedCollider::ConstrainVelocity @ 0x822DCB38 | size: 0xE0 | slot 67 */
void phConstrainedCollider::ConstrainVelocity() {
    if (m_pushFreedom >= FREEDOM_ALL) {
        return;
    }
    if (m_pushFreedom == FREEDOM_NONE) {
        m_velocity = kZero;
        m_momentum = kZero;
        return;
    }
    if (m_pushFreedom == FREEDOM_ALONG_AXIS) {
        m_velocity = m_pushAxis * phDot3(m_velocity, m_pushAxis);
    } else {
        m_velocity = phSubtractScaled(m_velocity, m_pushAxis, phDot3(m_velocity, m_pushAxis));
    }
    m_momentum = m_velocity * m_mass;
}

/** phConstrainedCollider::ConstrainAngVelocity @ 0x822DCC18 | size: 0x15C | slot 68 */
void phConstrainedCollider::ConstrainAngVelocity() {
    if (m_turnFreedom >= FREEDOM_ALL) {
        return;
    }
    if (m_turnFreedom == FREEDOM_NONE) {
        m_angVelocity = kZero;
        m_angMomentum = kZero;
        return;
    }
    if (m_turnFreedom == FREEDOM_ALONG_AXIS) {
        m_angVelocity = m_turnAxis * phDot3(m_angVelocity, m_turnAxis);
    } else {
        m_angVelocity = phSubtractScaled(m_angVelocity, m_turnAxis, phDot3(m_angVelocity, m_turnAxis));
    }
    m_angMomentum = phToWorld(m_matrix, phScale(m_angInertia, phToLocal(m_matrix, m_angVelocity)));
}

// ── Limits ──────────────────────────────────────────────────────────────────

/** phConstrainedCollider::CanMove @ 0x822DA960 | size: 0x298 — false beyond a position limit, unless `direction` leads back */
bool phConstrainedCollider::CanMove(const phVec4* direction) const {
    alignas(16) phVec4 back;
    float depth;
    return !FindPositionError(this, &back, &depth) || phDot3(*direction, back) > 0.0f;
}

/** phConstrainedCollider::KeepPositionInLimits @ 0x822DB098 | size: 0x300 — also turns back the velocity */
void phConstrainedCollider::KeepPositionInLimits() {
    alignas(16) phVec4 back;
    float depth;
    if (!FindPositionError(this, &back, &depth)) {
        return;
    }
    m_matrix.row[3] = phAddScaled(m_matrix.row[3], back, depth);

    const float speed = -phDot3(m_velocity, back);
    if (speed > 0.0f) {
        alignas(16) const phVec4 velocity = phAddScaled(m_velocity, back, (m_pushRestitution + 1.0f) * speed);
        SetVelocity(&velocity);
    }
}

/**
 * phConstrainedCollider::GetAngleFromRest @ 0x822DB9F8 | size: 0xAC
 *
 * Angle between the rotation and m_restRotation. `outRotation` gets the
 * quaternion of the rotation, with the sign that makes it nearest to the other.
 */
float phConstrainedCollider::GetAngleFromRest(float* outRotation) const {
    Quat_FromMatrix(outRotation, &m_matrix.row[0].x);
    const float dot = outRotation[2] * m_restRotation[2] + outRotation[1] * m_restRotation[1] +
                      outRotation[3] * m_restRotation[3] + outRotation[0] * m_restRotation[0];
    if (dot < 0.0f) {
        for (int i = 0; i < 4; i++) {
            outRotation[i] = -outRotation[i];
        }
    }
    return Quat_AngleBetween(outRotation, m_restRotation);
}

/** phConstrainedCollider::GetAngleAboutAxis @ 0x822DD1C8 | size: 0x70 */
float phConstrainedCollider::GetAngleAboutAxis(int axis) const {
    const phVec4* row = m_matrix.row;
    if (axis == 0) {
        return ph_Atan2fSafe(row[1].z, row[1].y);
    }
    if (axis == 1) {
        return -ph_Atan2fSafe(row[0].z, row[0].x);
    }
    return ph_Atan2fSafe(row[0].y, row[0].x);
}

/**
 * phConstrainedCollider::CanTurn @ 0x822DABF8 | size: 0x49C
 *
 * Whether a push at `offset` from the center may turn the object. Within the turn
 * limit the result is true. Beyond it the torque is compared with the axis of the
 * rotation from the rest position. With limits per axis the result is that of the
 * last axis beyond its limit.
 */
bool phConstrainedCollider::CanTurn(const phVec4* push, const phVec4* offset) const {
    bool result = true;
    if (m_turnLimit == TURN_FROM_REST) {
        if (m_turnFreedom == FREEDOM_ALL) {
            alignas(16) float rotation[4];
            Quat_FromMatrix(rotation, &m_matrix.row[0].x);
            if (Quat_AngleBetween(rotation, m_restRotation) > m_maxAngle.x) {
                result = phDot3(phCross3(*offset, *push), AxisFromRest(rotation, m_restRotation)) > 0.0f;
            }
        } else if (m_turnFreedom == FREEDOM_ACROSS_AXIS) {
            alignas(16) const phVec4 axis = phToWorld(m_matrix, m_turnAxis);
            if (AngleBetweenUnits(m_turnAxis, axis) > m_maxAngle.x) {
                result = phDot3(phCross3(*offset, *push), phCross3(axis, m_turnAxis)) > 0.0f;
            }
        } else if (m_turnFreedom == FREEDOM_ALONG_AXIS) {
            alignas(16) float rotation[4];
            if (GetAngleFromRest(rotation) > m_maxAngle.x) {
                alignas(16) const phVec4 fromRest = AxisFromRest(rotation, m_restRotation);
                alignas(16) const phVec4 torque = phCross3(*offset, *push);
                alignas(16) phVec4 local;
                Quat_RotateVectorInverse(m_restRotation, &torque.x, &local.x);
                result = IsNegative(phDot3(fromRest, m_turnAxis)) != IsNegative(phDot3(local, m_turnAxis));
            }
        }
    } else if (m_turnLimit == TURN_PER_AXIS) {
        for (int axis = 0; axis < 3; axis++) {
            const float high = Component(m_maxAngle, axis);
            const float low = Component(m_minAngle, axis);
            if (high <= 0.0f && low >= 0.0f) {
                continue;
            }
            const float angle = GetAngleAboutAxis(axis);
            const float belowLow = Angle_Wrap(low - angle);
            const float toHigh = Angle_Wrap(high - angle);
            if (belowLow > 0.0f || toHigh < 0.0f) {
                result = phDot3(phCross3(*offset, *push), m_matrix.row[axis]) > 0.0f;
            }
        }
    }
    return result;
}

/**
 * phConstrainedCollider::BounceTurn @ 0x822DB940 | size: 0xB8
 *
 * Turns back the part of the angular velocity against `axis`. The velocity is
 * compared in the frame of m_restRotation but changed along the axis itself.
 */
void phConstrainedCollider::BounceTurn(const phVec4* axis) {
    alignas(16) phVec4 local;
    Quat_RotateVectorInverse(m_restRotation, &m_angVelocity.x, &local.x);
    const float speed = -phDot3(local, *axis);
    if (speed > 0.0f) {
        alignas(16) const phVec4 angVelocity = phAddScaled(m_angVelocity, *axis, (m_turnRestitution + 1.0f) * speed);
        SetAngVelocity(&angVelocity);
    }
}

/** phConstrainedCollider::KeepRotationInLimits @ 0x822DB398 | size: 0x5A8 */
void phConstrainedCollider::KeepRotationInLimits() {
    if (m_turnLimit == TURN_FROM_REST) {
        if (m_turnFreedom == FREEDOM_ALL || m_turnFreedom == FREEDOM_ALONG_AXIS) {
            alignas(16) float rotation[4];
            alignas(16) float turnedBack[4];
            float* limited = rotation;
            float angle;
            if (m_turnFreedom == FREEDOM_ALL) {
                limited = turnedBack;
                Quat_FromMatrix(rotation, &m_matrix.row[0].x);
                angle = Quat_AngleBetween(rotation, m_restRotation);
                if (angle > m_maxAngle.x) {
                    // The original works both out a second time.
                    Quat_FromMatrix(rotation, &m_matrix.row[0].x);
                    angle = Quat_AngleBetween(rotation, m_restRotation);
                }
            } else {
                angle = GetAngleFromRest(rotation);
            }
            if (angle > m_maxAngle.x) {
                Quat_Slerp(limited, (angle - m_maxAngle.x) / angle, rotation, m_restRotation);
                Quat_ToMatrix(&m_matrix.row[0].x, limited);
                alignas(16) const phVec4 fromRest = m_turnFreedom == FREEDOM_ALL
                                                    ? AxisFromRest(limited, m_restRotation)
                                                    : AxisFromRestAlongAxis(limited, m_restRotation);
                BounceTurn(&fromRest);
            }
        } else if (m_turnFreedom == FREEDOM_ACROSS_AXIS) {
            alignas(16) const phVec4 axis = phToWorld(m_matrix, m_turnAxis);
            const float angle = AngleBetweenUnits(m_turnAxis, axis);
            if (angle > m_maxAngle.x) {
                alignas(16) const phVec4 back = phNormalize3(phCross3(axis, m_turnAxis));
                float cosine;
                float sine;
                ph_SinCos(&cosine, &sine, (angle - m_maxAngle.x) * 0.5f);
                alignas(16) const float turn[4] = {back.x * sine, back.y * sine, back.z * sine, cosine};
                alignas(16) phMat44 matrix;
                Quat_ToMatrix(&matrix.row[0].x, turn);
                Matrix_MultiplyColumns(&m_matrix, &matrix);
                BounceTurn(&back);
            }
        }
    } else if (m_turnLimit == TURN_PER_AXIS) {
        for (int axis = 0; axis < 3; axis++) {
            const float high = Component(m_maxAngle, axis);
            const float low = Component(m_minAngle, axis);
            if (high <= 0.0f && low >= 0.0f) {
                continue;
            }
            const float angle = GetAngleAboutAxis(axis);
            const float belowLow = Angle_Wrap(low - angle);
            const float toHigh = Angle_Wrap(high - angle);
            alignas(16) phVec4 back;
            if (belowLow > 0.0f && (toHigh > 0.0f || -toHigh > belowLow)) {
                RotateLocal(&m_matrix, axis, belowLow);
                back = AxisVector(axis, 1.0f);
            } else if (toHigh < 0.0f) {
                RotateLocal(&m_matrix, axis, toHigh);
                back = AxisVector(axis, -1.0f);
            } else {
                continue;
            }
            BounceTurn(&back);
        }
    }
}

// ── Response ────────────────────────────────────────────────────────────────

/**
 * phConstrainedCollider::GetPushResponse @ 0x822DC2F0 | size: 0x218
 *
 * Inverse mass as a matrix, for the directions in which the object can move. The
 * points are not read.
 */
void phConstrainedCollider::GetPushResponse(phMat44* out, const phVec4* pointA, const phVec4* pointB, int unused7,
                                            int unused8, const phVec4* direction) const {
    (void)pointA;
    (void)pointB;
    (void)unused7;
    (void)unused8;
    if (m_pushFreedom <= FREEDOM_NONE || !CanMove(direction)) {
        ClearRotation(out);
    } else if (m_pushFreedom == FREEDOM_ALONG_AXIS || m_pushFreedom == FREEDOM_ACROSS_AXIS) {
        const phVec4& axis = m_pushAxis;
        const bool across = m_pushFreedom == FREEDOM_ACROSS_AXIS;
        const float xy = axis.x * m_invMass * axis.y;
        const float xz = axis.z * axis.x * m_invMass;
        const float yz = axis.z * m_invMass * axis.y;
        out->row[0].x = across ? (1.0f - axis.x * axis.x) * m_invMass : m_invMass * axis.x * axis.x;
        out->row[1].y = across ? (1.0f - axis.y * axis.y) * m_invMass : m_invMass * axis.y * axis.y;
        out->row[2].z = across ? (1.0f - axis.z * axis.z) * m_invMass : m_invMass * axis.z * axis.z;
        out->row[0].y = out->row[1].x = across ? -xy : xy;
        out->row[0].z = out->row[2].x = across ? -xz : xz;
        out->row[1].z = out->row[2].y = across ? -yz : yz;
    } else {
        for (int i = 0; i < 3; i++) {  // w stays
            out->row[i].x = i == 0 ? m_invMass : 0.0f;
            out->row[i].y = i == 1 ? m_invMass : 0.0f;
            out->row[i].z = i == 2 ? m_invMass : 0.0f;
        }
    }
    out->row[3] = kZero;
}

/**
 * phConstrainedCollider::GetTurnResponse @ 0x822DC508 | size: 0x600
 *
 * Velocity change of `pointA` for a unit impulse at `pointB` that comes from
 * turning. Without `pointB` both points are `pointA`.
 */
void phConstrainedCollider::GetTurnResponse(phMat44* out, const phVec4* pointA, const phVec4* pointB, int unused7,
                                            int unused8, const phVec4* direction) const {
    (void)unused7;
    (void)unused8;
    alignas(16) phVec4 offsetA = *pointA - m_matrix.row[3];
    if (m_turnFreedom < FREEDOM_ALONG_AXIS || !CanTurn(direction, &offsetA)) {
        ClearRotation(out);
        out->row[3] = kZero;
        return;
    }
    alignas(16) const phVec4 offsetB = pointB != nullptr ? *pointB - m_matrix.row[3] : offsetA;

    if (m_turnFreedom == FREEDOM_ALL) {
        phGetInvInertiaAt(out, *this, offsetA, offsetB);
    } else if (m_turnFreedom == FREEDOM_ALONG_AXIS || m_turnFreedom == FREEDOM_ACROSS_AXIS) {
        alignas(16) phMat44 invInertia;
        GetInvInertiaMatrix(&invInertia, 0);
        const phVec4* row = invInertia.row;
        const phVec4 turn[3] = {
            phAddScaled(-(row[2] * offsetA.y), row[1], offsetA.z),
            phAddScaled(-(row[0] * offsetA.z), row[2], offsetA.x),
            phAddScaled(-(row[1] * offsetA.x), row[0], offsetA.y),
        };
        const phVec4 axisResponse = phCross3(m_turnAxis, offsetB);
        for (int i = 0; i < 3; i++) {
            // Scalar code in the original; the two cases add up the dot product in a different order.
            const phVec4& axis = m_turnAxis;
            const float alongY = turn[i].y * axis.y;
            if (m_turnFreedom == FREEDOM_ALONG_AXIS) {
                out->row[i] = axisResponse * fmaf(turn[i].x, axis.x, fmaf(turn[i].z, axis.z, alongY));
            } else {
                const float along = fmaf(turn[i].z, axis.z, fmaf(turn[i].x, axis.x, alongY));
                const phVec4 response = phCross3Scalar(phSubtractScaled(turn[i], axis, along), offsetB);
                out->row[i].x = response.x;  // w stays
                out->row[i].y = response.y;
                out->row[i].z = response.z;
            }
        }
    }
    out->row[3] = kZero;
}

/** phConstrainedCollider::GetInvMassMatrix @ 0x822DC258 | size: 0x98 | slot 15 */
void phConstrainedCollider::GetInvMassMatrix(phMat44* out, const phVec4* pointA, const phVec4* pointB, int unused7,
                                             int unused8, const phVec4* direction) const {
    GetPushResponse(out, pointA, pointB, unused7, unused8, direction);
    alignas(16) phMat44 turn;
    GetTurnResponse(&turn, pointA, pointB, unused7, unused8, direction);
    for (int i = 0; i < 3; i++) {
        out->row[i] = out->row[i] + turn.row[i];
    }
}

/**
 * phConstrainedCollider::ApplyPush @ 0x822DCF90 | size: 0x234 | slot 36
 *
 * Moves the object as an impulse would. The turn is the one that gives the point
 * the displacement which the turning adds.
 */
void phConstrainedCollider::ApplyPush(float scale, const phVec4* push, const phVec4* point, int component) {
    if (!(phDot3(*push, *push) > kMinPushSq)) {
        return;
    }
    alignas(16) const phVec4 direction = phNormalize3(*push);
    alignas(16) phMat44 response;
    GetPushResponse(&response, point, nullptr, 0, 0, &direction);
    m_push = m_push + phToWorld(response, *push) * scale;

    GetTurnResponse(&response, point, nullptr, 0, 0, &direction);
    alignas(16) const phVec4 displacement = phToWorld(response, *push);
    alignas(16) const phVec4 offset = *point - m_matrix.row[3];
    const float distanceSq = phDot3(offset, offset);
    if (distanceSq > kMinLengthSq) {
        m_turn = m_turn + phCross3(offset, displacement) * (scale / distanceSq);
    }
}

/** phConstrainedCollider::GetPointForceVelocity @ 0x822DBBE8 | size: 0x1D0 | slot 19 */
phVec4 phConstrainedCollider::GetPointForceVelocity(const phVec4* point, float timeStep, int /*component*/) const {
    alignas(16) phVec4 velocity = m_force * (m_invMass * timeStep);
    ConstrainPush(&velocity);
    if (phAnyNonZero3(m_torque)) {
        alignas(16) const phVec4 local = phToLocal(m_matrix, m_torque * timeStep);
        alignas(16) phVec4 angVelocity = phToWorld(m_matrix, phScale(local, m_invAngInertia));
        ConstrainTurn(&angVelocity);
        phAdd3(&velocity, phCross3Scalar(angVelocity, *point - m_matrix.row[3]));
    }
    return velocity;
}

/** phConstrainedCollider::GetForceAngVelocity @ 0x822DBDB8 | size: 0x120 | slot 20 */
phVec4 phConstrainedCollider::GetForceAngVelocity(float timeStep, int /*component*/) const {
    if (!phAnyNonZero3(m_torque)) {
        return kZero;
    }
    alignas(16) const phVec4 local = phToLocal(m_matrix, m_torque * timeStep);
    alignas(16) phVec4 angVelocity = phToWorld(m_matrix, phScale(local, m_invAngInertia));
    ConstrainTurn(&angVelocity);
    return angVelocity;
}

/**
 * phConstrainedCollider::GetPointAcceleration @ 0x822DBED8 | size: 0x380 | slot 21
 *
 * The angular acceleration is not constrained. The gyroscopic torque is left out
 * for an object that turns about one axis.
 */
void phConstrainedCollider::GetPointAcceleration(const phVec4* point, phVec4* out) const {
    alignas(16) const phVec4 offset = *point - m_matrix.row[3];
    *out = phCross3(m_angVelocity, phCross3(m_angVelocity, offset));
    alignas(16) phVec4 force = m_force;
    ConstrainPush(&force);
    *out = phAddScaled(*out, force, m_invMass);

    alignas(16) phVec4 torque;
    if (m_turnFreedom == FREEDOM_ALONG_AXIS) {
        torque = m_torque;
    } else if (m_turnFreedom == FREEDOM_ACROSS_AXIS || m_turnFreedom == FREEDOM_ALL) {
        torque = phCross3(m_angMomentum, m_angVelocity) + m_torque;
    } else {
        return;
    }
    const phVec4 local = phScale(phToLocal(m_matrix, torque), m_invAngInertia);
    alignas(16) const phVec4 angAcceleration =
        phAddScaled(phAddScaled(m_matrix.row[0] * local.x, m_matrix.row[1], local.y), m_matrix.row[2], local.z);
    *out = *out + phCross3(angAcceleration, offset);
}

// ── Steps ───────────────────────────────────────────────────────────────────

/** phConstrainedCollider::Update @ 0x822DCB08 | size: 0x30 | slot 5 */
void phConstrainedCollider::Update(float timeStep) {
    ConstrainPush(&m_push);
    ConstrainTurn(&m_turn);
    phCollider::Update(timeStep);
}

/** phConstrainedCollider::Move @ 0x822DCD78 | size: 0x3C | slot 6 */
void phConstrainedCollider::Move(float timeStep) {
    phCollider::Move(timeStep);
    KeepPositionInLimits();
    KeepRotationInLimits();
}

/** phConstrainedCollider::ApplyForces @ 0x822DCE28 | size: 0x40 | slot 8 */
void phConstrainedCollider::ApplyForces(float timeStep) {
    phCollider::ApplyForces(timeStep);
    ConstrainVelocity();
}

/** phConstrainedCollider::MoveInstance @ 0x822DCDB8 | size: 0x6C | slot 11 */
void phConstrainedCollider::MoveInstance() {
    ConstrainPush(&m_push);
    ConstrainTurn(&m_turn);
    ApplyPushAndTurn();
    CopyMatrixToInstance();
    phGuestPtr<phInst>(m_pInstance)->PoseWasChanged();
    KeepPositionInLimits();
}

/** phConstrainedCollider::ApplyLevelGravity @ 0x822DCE68 | size: 0x124 | slot 22 — acts at m_gravityPoint */
void phConstrainedCollider::ApplyLevelGravity() {
    alignas(16) phVec4 force = {g_gravity[0], g_gravity[1], g_gravity[2], g_gravity[3]};
    const float factor = phGuestPtr<const phInst>(m_pInstance)->Archetype()->GetGravityFactor();
    force = force * (m_mass * factor);
    alignas(16) phVec4 point = phTransformPoint(m_matrix, m_gravityPoint);
    point.w = m_gravityPoint.x;  // left over in the original
    ApplyForce(&force, &point, 0);
}

} // namespace rage
