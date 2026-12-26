/**
 * anim_math.hpp - matrix, quaternion and angle helpers used by the animation code
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Matrices are 16 floats, row major, with the translation in elements 12..14.
 * Rows and vectors always have four lanes in memory. Only x, y and z carry
 * meaning, but most of these functions work on whole vectors, as the vector unit
 * does, and so they write the fourth lane too.
 * Quaternions are x, y, z, w.
 */
#pragma once

#include "rage/math/rounded_product.hpp"

// ── Matrices ────────────────────────────────────────────────────────────────

/** out = local * parent, treating both as 3x4 transforms. out may alias either. @ 0x820DEDC0 */
void Matrix_Multiply(void* out, void* local, void* parent);

/** matrix = matrix * transform, in place. @ 0x820C3AD8 */
void Matrix_PostMultiply(void* matrix, void* transform);

/** matrix = transform * matrix, in place. @ 0x820DECD8 */
void Matrix_PreMultiply(float* matrix, const float* transform);

/** Inverse of a rotation + translation matrix. out must not alias matrix. @ 0x820D50A0 */
void Matrix_InvertOrthonormal(float* out, const float* matrix);

/** In-place version of Matrix_InvertOrthonormal. @ 0x820D5040 */
void Matrix_InvertOrthonormalInPlace(float* matrix);

/**
 * General inverse. Returns false, leaving out alone, when the determinant is
 * too small against the largest element. out must not alias matrix. @ 0x820D7B90
 */
bool Matrix_Invert(float* out, const float* matrix);

/** In-place version of Matrix_Invert. @ 0x820D7B30 */
void Matrix_InvertInPlace(float* matrix);

/** Turns a transform half a revolution about the y axis (matrix * rotY(PI)). @ 0x820C3D48 */
void Matrix_RotateYHalfTurn(float* matrix);

/** Rebuilds an orthonormal 3x3 basis, keeping the direction of row 2. @ 0x820C9220 */
void Matrix_Orthonormalize(float* matrix);

/** Writes the 3x3 rotation for x, y, z Euler angles (applied in that order). @ 0x82118278 */
void Matrix_FromEulersXYZ(void* matrix, void* eulers);

/** The same with the rotations about z, x and y in that order. @ 0x8214D4F0 */
void Matrix_FromEulersZXY(float* matrix, const float* eulers);

/** Reads back Euler angles that are applied in the order z, y, x. @ 0x8211CE98 */
void Matrix_GetEulersZYX(const float* matrix, float* eulers);

/** Reads back the x, y, z Euler angles that 0x82118278 would build from. @ 0x82137B08 */
void Matrix_GetEulersXYZ(const float* matrix, float* eulers);

/** Same as above for the rotation order in which y is outermost. @ 0x82234360 */
void Matrix_GetEulersXZY(const float* matrix, float* eulers);

/** matrix = transform * matrix, rotation part only. @ 0x82137A60 */
void Matrix_PreMultiplyRotation(float* matrix, const float* transform);

// ── Quaternions ─────────────────────────────────────────────────────────────

/** Writes the 3x3 rotation for a unit quaternion. @ 0x8223AD30 */
void Quat_ToMatrix(float* matrix, const float* quat);

/**
 * The code of Quat_ToMatrix, for places where the original has it inline.
 * Scaling the quaternion by sqrt(2) first turns every "2ab" term into "ab".
 */
inline void Quat_ToMatrixInline(float* matrix, const float* quat) {
    constexpr float kSqrtTwo = 1.4142135381698608f;  // @ 0x82079B3C
    const float x = quat[0] * kSqrtTwo;
    const float y = quat[1] * kSqrtTwo;
    const float z = quat[2] * kSqrtTwo;
    const float w = quat[3] * kSqrtTwo;

    const float xx = rage::RoundedProduct(x, x);
    const float yy = rage::RoundedProduct(y, y);
    const float zz = rage::RoundedProduct(z, z);
    const float xy = rage::RoundedProduct(y, x);
    const float xz = rage::RoundedProduct(z, x);
    const float yz = rage::RoundedProduct(z, y);
    const float wx = rage::RoundedProduct(w, x);
    const float wy = rage::RoundedProduct(w, y);
    const float wz = rage::RoundedProduct(w, z);

    matrix[0]  = 1.0f - (yy + zz);
    matrix[1]  = xy + wz;
    matrix[2]  = xz - wy;
    matrix[4]  = xy - wz;
    matrix[5]  = 1.0f - (xx + zz);
    matrix[6]  = wx + yz;
    matrix[8]  = xz + wy;
    matrix[9]  = yz - wx;
    matrix[10] = 1.0f - (xx + yy);
}

/** Quaternion for the rotation part of a matrix. @ 0x8223B218 */
void Quat_FromMatrix(float* quat, const float* matrix);

/** out = a * b. out must not alias an input. @ 0x8223B8D0 */
void Quat_Multiply(float* out, const float* a, const float* b);

/** out = a * conjugate(b). out must not alias an input. @ 0x8223B9A8 */
void Quat_MultiplyConjugate(float* out, const float* a, const float* b);

/** out = vec rotated by quat. out must not alias an input. @ 0x8223BBB0 */
void Quat_RotateVector(const float* quat, const float* vec, float* out);

/** out = vec rotated by the inverse of quat. out must not alias an input. @ 0x8223BCB0 */
void Quat_RotateVectorInverse(const float* quat, const float* vec, float* out);

/** Scales a quaternion to unit length; a zero one is left alone. @ 0x820C42D8 */
void Quat_Normalize(float* quat);

/** Angle of a rotation, from 0 to 2 pi; pi for w = -1. @ 0x820C4340 */
float Quat_GetAngle(const float* quat);

/** Splits a rotation into its axis and angle; the axis of a tiny one is zero. @ 0x8223B0E0 */
void Quat_ToAxisAngle(const float* quat, float* axis, float* angle);

/** Builds a rotation about a unit axis. @ 0x8223B198 */
void Quat_FromAxisAngle(float* quat, const float* axis, float angle);

/**
 * Shortest rotation that turns one direction into another. Returns false for
 * opposite directions, where it picks one of many. @ 0x8223B4B8
 */
bool Quat_FromTwoDirections(float* quat, const float* from, const float* to);

/** Rotation about a unit axis that turns one direction into the plane of another. @ 0x8223B6A8 */
void Quat_FromTwoDirectionsAbout(float* quat, const float* from, const float* to, const float* axis);

/** Angle that a rotation turns about a unit axis, from -pi to pi. @ 0x8223BA80 */
float Quat_GetTwist(const float* quat, const float* axis);

/** Multiplies the angle of a rotation; one without an angle or axis is left alone. @ 0x820C4248 */
void Quat_ScaleAngle(float* quat, float scale);

/** Full rotation angle between two unit quaternions, sign of the dot product ignored. @ 0x82137BF8 */
float Quat_AngleBetween(const float* a, const float* b);

/** out = spherical interpolation from a to b. out may alias a. @ 0x8223AED0 */
void Quat_Slerp(float* out, float t, const float* a, const float* b);

/** The same, with the result in place of a. @ 0x8223AFF0 */
void Quat_SlerpInPlace(float* a, float t, const float* b);
/** The same, the short way round. @ 0x82137CA8 */
void Quat_SlerpShort(float* out, float t, const float* a, const float* b);

/** Interpolates rotation (short way round) and translation from a to b. @ 0x8223ADE0 */
void Matrix_Interpolate(float* out, const float* a, const float* b, float t);

/** Rotation plus translation, as the pose blending code stores it. */
struct QuatPose {
    float m_rotation[4];     // +0x00
    float m_translation[4];  // +0x10  the fourth lane is unused
};

/** out = b followed by a. @ 0x8223BDB0 */
void QuatPose_Combine(QuatPose* out, const QuatPose* a, const QuatPose* b);

/** out = inverse(b) followed by a. @ 0x8223BE20 */
void QuatPose_CombineInverse(QuatPose* out, const QuatPose* a, const QuatPose* b);

/**
 * Rotation whose -Z axis points along direction, with +Y as near to up as
 * possible. The translation row is not written. @ 0x820D5138
 */
void Matrix_LookAlong(float* matrix, const float* direction, const float* up);

// ── Angles (radians) ────────────────────────────────────────────────────────

/** Wraps an angle into (-PI, PI]. @ 0x820DF0A8 */
float Angle_Wrap(float angle);

/** True when candidate lies nearer to angle than other does, going the short way round. @ 0x823DA190 */
bool Angle_IsCloser(float angle, float candidate, float other);

/** Clamps an angle to the arc from low to high, or returns the nearer end. @ 0x823DA1F8 */
float Angle_ClampToRange(float angle, float low, float high);

/**
 * The same, but an angle whose last value was at one end stays at that end
 * unless the other is nearer by 10 degrees. The original does not read the
 * tolerance it is given. @ 0x823DA2E0
 */
float Angle_ClampToRangeSteady(float angle, float low, float high, float last, float tolerance);

/**
 * How far an angle really goes when it should change by `change`. Up to
 * `softLimit` it goes all the way. What is beyond is squeezed: a change to pi
 * gets half way there, and starts and ends smoothly. @ 0x8213C420
 */
float Angle_SoftenChange(float softLimit, float angle, float change);

/** Limits a rotation to a range of x, y, z Euler angles. @ 0x82138110 */
void Quat_ClampEulers(float* quat, const float* lowEulers, const float* highEulers);

/**
 * Limits x, y, z Euler angles. If one of them is within 5 degrees of a pole,
 * where the angles jump, the last ones are taken instead. @ 0x82137FD8
 */
void Eulers_Clamp(float* eulers, const float* low, const float* high, const float* last);

extern const QuatPose g_identityQuatPose;  // @ 0x825CB850  no rotation, no offset
