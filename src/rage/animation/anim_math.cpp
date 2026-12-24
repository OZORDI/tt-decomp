/**
 * anim_math.cpp - matrix, quaternion and angle helpers used by the animation code
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/animation/anim_math.hpp"

#include <cmath>
#include <cstring>
#include <utility>

void ph_SinCos(float* outCos, float* outSin, float angle);  // @ 0x820D04F0

extern "C" float g_hitVectorFlip[4];  // @ 0x82606750 - all zero, the original's "0 - v" operand

static const float kPi      = 3.1415927410125732f;  // @ 0x82079B30
static const float kTwoPi   = 6.2831854820251465f;  // @ 0x8202C02C, and as a double @ 0x82079D30
static const float kInverseTwoPi = 0.15915493667125702f;  // @ 0x82079AE4
static const float kSqrtTwo = 1.4142135381698608f;  // @ 0x82079B3C

// ─────────────────────────────────────────────────────────────────────────────
// Matrices
// ─────────────────────────────────────────────────────────────────────────────

/**
 * Matrix_Multiply @ 0x820DEDC0 (was pongCreatureInst_EDC0_g) | size: 0x104
 *
 * Multiplies two 3x4 transforms: out = local * parent.
 */
void Matrix_Multiply(void* out, void* local, void* parent) {
    const float* a = (const float*)local;
    const float* b = (const float*)parent;
    float result[4][3];

    for (int row = 0; row < 4; row++) {
        for (int col = 0; col < 3; col++) {
            result[row][col] = a[row * 4 + 0] * b[col] +
                               a[row * 4 + 1] * b[col + 4] +
                               a[row * 4 + 2] * b[col + 8];
        }
    }
    for (int col = 0; col < 3; col++) {
        result[3][col] += b[col + 12];
    }

    float* dst = (float*)out;
    for (int row = 0; row < 4; row++) {
        memcpy(&dst[row * 4], result[row], sizeof(result[row]));
    }
}

/**
 * Matrix_PostMultiply @ 0x820C3AD8 (was LocomotionStateAnim_3AD8_g) | size: 0xF0
 *
 * Applies a further transform to a matrix in place: matrix = matrix * transform.
 */
void Matrix_PostMultiply(void* matrix, void* transform) {
    Matrix_Multiply(matrix, matrix, transform);
}

/**
 * Matrix_PreMultiply @ 0x820DECD8 | size: 0xE8
 *
 * Puts a transform in front of a matrix in place: matrix = transform * matrix.
 */
void Matrix_PreMultiply(float* matrix, const float* transform) {
    Matrix_Multiply(matrix, (void*)transform, matrix);
}

/** Matrix_PreMultiplyRotation @ 0x82137A60 (was util_7A60) | size: 0xA4. The w lanes are left as they were; the original spoils them. */
void Matrix_PreMultiplyRotation(float* matrix, const float* transform) {
    float rows[3][3];
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
            rows[row][col] = transform[row * 4] * matrix[col] + transform[row * 4 + 1] * matrix[col + 4] +
                             transform[row * 4 + 2] * matrix[col + 8];
        }
    }
    for (int row = 0; row < 3; row++) {
        memcpy(&matrix[row * 4], rows[row], sizeof(rows[row]));
    }
}

/**
 * Matrix_InvertOrthonormal @ 0x820D50A0 | size: 0x94
 *
 * Transposes the rotation and rotates the negated translation into it.
 */
void Matrix_InvertOrthonormal(float* out, const float* matrix) {
    const float* translation = &matrix[12];

    for (int row = 0; row < 3; row++) {
        const float* axis = &matrix[row * 4];
        out[row]      = axis[0];
        out[row + 4]  = axis[1];
        out[row + 8]  = axis[2];
        out[row + 12] = -(axis[0] * translation[0] + axis[1] * translation[1] + axis[2] * translation[2]);
    }
}

/**
 * Matrix_InvertOrthonormalInPlace @ 0x820D5040 | size: 0x60
 */
void Matrix_InvertOrthonormalInPlace(float* matrix) {
    float source[16];
    memcpy(source, matrix, sizeof(source));
    Matrix_InvertOrthonormal(matrix, source);
}

static float GetLargestOf3(const float* v) {
    const float x = fabsf(v[0]);
    const float y = fabsf(v[1]);
    const float z = fabsf(v[2]);
    const float xy = x - y >= 0.0f ? x : y;
    return xy - z >= 0.0f ? xy : z;
}

/**
 * Matrix_Invert @ 0x820D7B90 | size: 0x24C
 *
 * Inverts a 3x4 transform with the adjugate. The matrix counts as singular
 * when |determinant| is not above 3.6e-7 times its largest 3x3 element.
 */
bool Matrix_Invert(float* out, const float* m) {
    const float kSingularScale = 3.6000000136482413e-07f;  // @ 0x82079D3C

    const float yz = m[5] * m[10] - m[6] * m[9];
    const float xz = m[4] * m[10] - m[8] * m[6];
    const float xy = m[4] * m[9] - m[8] * m[5];
    const float determinant = m[2] * xy + (m[0] * yz - m[1] * xz);

    const float largestX = GetLargestOf3(m);
    const float largestY = GetLargestOf3(m + 4);
    const float largestZ = GetLargestOf3(m + 8);
    const float largestXY = largestX - largestY >= 0.0f ? largestX : largestY;
    const float largest = largestXY - largestZ >= 0.0f ? largestXY : largestZ;
    if (!(fabsf(determinant) > largest * kSingularScale)) {
        return false;
    }

    const float position[3] = {m[12], m[13], m[14]};
    const float scale = 1.0f / determinant;
    float inverse[3][3];
    inverse[0][0] = scale * yz;
    inverse[1][0] = -(scale * xz);
    inverse[2][0] = scale * xy;
    inverse[0][1] = -((m[1] * m[10] - m[9] * m[2]) * scale);
    inverse[1][1] = scale * (m[10] * m[0] - m[2] * m[8]);
    inverse[2][1] = -(scale * (m[9] * m[0] - m[1] * m[8]));
    inverse[0][2] = (m[6] * m[1] - m[5] * m[2]) * scale;
    inverse[1][2] = -(scale * (m[6] * m[0] - m[4] * m[2]));
    inverse[2][2] = scale * (m[5] * m[0] - m[4] * m[1]);
    for (int column = 0; column < 3; column++) {
        for (int row = 0; row < 3; row++) {
            out[row * 4 + column] = inverse[row][column];
        }
        out[12 + column] = -(position[2] * inverse[2][column] +
                             (inverse[1][column] * position[1] + position[0] * inverse[0][column]));
    }
    return true;
}

/**
 * Matrix_InvertInPlace @ 0x820D7B30 | size: 0x60
 *
 * The original ignores the "singular" result too, so such a matrix is kept.
 */
void Matrix_InvertInPlace(float* matrix) {
    float source[16];
    memcpy(source, matrix, sizeof(source));
    Matrix_Invert(matrix, source);
}

/**
 * Matrix_RotateYHalfTurn @ 0x820C3D48 | size: 0x58
 *
 * The original builds the matrix with the "rotate about y" helper 0x820C3F98
 * and an angle of PI, so it keeps that angle's tiny sine.
 */
void Matrix_RotateYHalfTurn(float* matrix) {
    const float s = sinf(kPi);
    const float c = cosf(kPi);
    float halfTurn[16] = {
        c,    0.0f, -s,   0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        s,    0.0f, c,    0.0f,
        0.0f, 0.0f, 0.0f, 0.0f,
    };
    Matrix_PostMultiply(matrix, halfTurn);
}

/** out = a x b, scaled to unit length; a zero-length result stays zero. */
static void NormalizedCross(float* out, const float* a, const float* b) {
    const float x = a[1] * b[2] - a[2] * b[1];
    const float y = a[2] * b[0] - a[0] * b[2];
    const float z = a[0] * b[1] - a[1] * b[0];
    const float lengthSq = x * x + y * y + z * z;
    const float scale = (lengthSq == 0.0f) ? 0.0f : 1.0f / sqrtf(lengthSq);
    out[0] = x * scale;
    out[1] = y * scale;
    out[2] = z * scale;
}

/**
 * Matrix_Orthonormalize @ 0x820C9220 | size: 0x120
 *
 * Row 0 becomes row1 x row2, row 1 becomes row2 x row0, and all three are
 * scaled to unit length. The original uses the reciprocal square root
 * estimate with one refinement step, so the last bits can differ.
 */
void Matrix_Orthonormalize(float* matrix) {
    float* row0 = &matrix[0];
    float* row1 = &matrix[4];
    float* row2 = &matrix[8];

    NormalizedCross(row0, row1, row2);
    NormalizedCross(row1, row2, row0);

    const float lengthSq = row2[0] * row2[0] + row2[1] * row2[1] + row2[2] * row2[2];
    const float scale = (lengthSq == 0.0f) ? 0.0f : 1.0f / sqrtf(lengthSq);
    row2[0] *= scale;
    row2[1] *= scale;
    row2[2] *= scale;
}

/**
 * Matrix_FromEulersXYZ @ 0x82118278 (was LocomotionStateAnim_8278_g) | size: 0x138
 *
 * Builds a 3x3 rotation from Euler angles. Row 3 is left alone.
 */
void Matrix_FromEulersXYZ(void* matrix, void* eulers) {
    const float* angles = (const float*)eulers;
    const float sx = sinf(angles[0]);
    const float cx = cosf(angles[0]);
    const float sy = sinf(angles[1]);
    const float cy = cosf(angles[1]);
    const float sz = sinf(angles[2]);
    const float cz = cosf(angles[2]);

    float* m = (float*)matrix;
    m[0]  = cz * cy;
    m[1]  = sz * cy;
    m[2]  = -sy;
    m[4]  = cz * sy * sx - sz * cx;
    m[5]  = sz * sy * sx + cz * cx;
    m[6]  = cy * sx;
    m[8]  = cz * sy * cx + sz * sx;
    m[9]  = sz * sy * cx - cz * sx;
    m[10] = cy * cx;
}

/** Matrix_FromEulersZXY @ 0x8214D4F0 | size: 0x124 */
void Matrix_FromEulersZXY(float* m, const float* eulers) {
    float sx = 0.0f, cx = 1.0f, sy = 0.0f, cy = 1.0f, sz = 0.0f, cz = 1.0f;
    if (eulers[0] != 0.0f) ph_SinCos(&cx, &sx, eulers[0]);
    if (eulers[1] != 0.0f) ph_SinCos(&cy, &sy, eulers[1]);
    if (eulers[2] != 0.0f) ph_SinCos(&cz, &sz, eulers[2]);

    m[0]  = fmaf(sz * sy, sx, cz * cy);
    m[1]  = sz * cx;
    m[2]  = fmaf(sz * cy, sx, -(cz * sy));
    m[4]  = fmaf(cz * sy, sx, -(sz * cy));
    m[5]  = cz * cx;
    m[6]  = fmaf(cz * cy, sx, sz * sy);
    m[8]  = sy * cx;
    m[9]  = -sx;
    m[10] = cy * cx;
}

/** atan2 that defines the angle of the zero vector as 0. */
static float SafeAtan2(float y, float x) {
    return (x == 0.0f && y == 0.0f) ? 0.0f : atan2f(y, x);
}

/**
 * Matrix_GetEulersXYZ @ 0x82137B08 | size: 0xF0
 */
void Matrix_GetEulersXYZ(const float* matrix, float* eulers) {
    float basis[16];
    memcpy(basis, matrix, sizeof(basis));
    Matrix_Orthonormalize(basis);

    eulers[2] = SafeAtan2(basis[1], basis[0]);
    eulers[1] = asinf(-basis[2]);
    eulers[0] = SafeAtan2(basis[6], basis[10]);
}

/**
 * Matrix_GetEulersZYX @ 0x8211CE98 (was phBoundCapsule_CE98_g) | size: 0xF8
 */
void Matrix_GetEulersZYX(const float* matrix, float* eulers) {
    alignas(16) float basis[16];
    memcpy(basis, matrix, sizeof(basis));
    Matrix_Orthonormalize(basis);

    eulers[2] = SafeAtan2(-basis[4], basis[0]);
    eulers[1] = asinf(basis[8]);
    eulers[0] = SafeAtan2(-basis[9], basis[10]);
}

/**
 * Matrix_GetEulersXZY @ 0x82234360 | size: 0xF0
 */
void Matrix_GetEulersXZY(const float* matrix, float* eulers) {
    float basis[16];
    memcpy(basis, matrix, sizeof(basis));
    Matrix_Orthonormalize(basis);

    eulers[2] = asinf(-basis[4]);
    eulers[1] = SafeAtan2(basis[8], basis[0]);
    eulers[0] = SafeAtan2(basis[6], basis[5]);
}

// ─────────────────────────────────────────────────────────────────────────────
// Quaternions
// ─────────────────────────────────────────────────────────────────────────────

/**
 * Quat_ToMatrix @ 0x8223AD30 | size: 0xAC
 *
 * Scaling the quaternion by sqrt(2) first turns every "2ab" term into "ab".
 */
void Quat_ToMatrix(float* matrix, const float* quat) {
    const float x = quat[0] * kSqrtTwo;
    const float y = quat[1] * kSqrtTwo;
    const float z = quat[2] * kSqrtTwo;
    const float w = quat[3] * kSqrtTwo;

    matrix[0]  = 1.0f - (y * y + z * z);
    matrix[1]  = y * x + w * z;
    matrix[2]  = z * x - w * y;
    matrix[4]  = y * x - w * z;
    matrix[5]  = 1.0f - (x * x + z * z);
    matrix[6]  = w * x + z * y;
    matrix[8]  = z * x + w * y;
    matrix[9]  = z * y - w * x;
    matrix[10] = 1.0f - (x * x + y * y);
}

/**
 * Quat_FromMatrix @ 0x8223B218 | size: 0x2A0
 *
 * Solves for the largest of w, x, y and z first, then derives the others from it.
 */
void Quat_FromMatrix(float* quat, const float* m) {
    enum { kLargestX, kLargestY, kLargestZ, kLargestW } largest;
    const float trace = m[0] + m[5] + m[10];

    if (trace >= m[0] && trace >= m[5]) {
        largest = (trace >= m[10]) ? kLargestW : kLargestZ;
    } else if (!(trace >= m[0]) && m[0] >= m[5]) {
        largest = (m[0] >= m[10]) ? kLargestX : kLargestZ;
    } else {
        largest = (m[5] >= m[10]) ? kLargestY : kLargestZ;
    }

    switch (largest) {
    case kLargestW: {
        const float root = sqrtf(trace + 1.0f) * 0.5f;
        const float scale = 0.25f / root;
        quat[3] = root;
        quat[0] = (m[6] - m[9]) * scale;
        quat[1] = (m[8] - m[2]) * scale;
        quat[2] = (m[1] - m[4]) * scale;
        break;
    }
    case kLargestX: {
        const float root = sqrtf(m[0] * 2.0f - trace + 1.0f) * 0.5f;
        const float scale = 0.25f / root;
        quat[0] = root;
        quat[3] = (m[6] - m[9]) * scale;
        quat[1] = (m[4] + m[1]) * scale;
        quat[2] = (m[8] + m[2]) * scale;
        break;
    }
    case kLargestY: {
        const float root = sqrtf(m[5] * 2.0f - trace + 1.0f) * 0.5f;
        const float scale = 0.25f / root;
        quat[1] = root;
        quat[3] = (m[8] - m[2]) * scale;
        quat[0] = (m[4] + m[1]) * scale;
        quat[2] = (m[9] + m[6]) * scale;
        break;
    }
    case kLargestZ: {
        const float root = sqrtf(m[10] * 2.0f - trace + 1.0f) * 0.5f;
        const float scale = 0.25f / root;
        quat[2] = root;
        quat[3] = (m[1] - m[4]) * scale;
        quat[0] = (m[8] + m[2]) * scale;
        quat[1] = (m[9] + m[6]) * scale;
        break;
    }
    }
}

/**
 * Quat_Multiply @ 0x8223B8D0 | size: 0xD4
 */
void Quat_Multiply(float* out, const float* a, const float* b) {
    out[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
    out[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] + a[1] * b[3] + a[3] * b[1] - a[0] * b[2];
    out[2] = a[3] * b[2] + a[2] * b[3] + a[0] * b[1] - a[1] * b[0];
}

/**
 * Quat_MultiplyConjugate @ 0x8223B9A8 | size: 0xD4
 */
void Quat_MultiplyConjugate(float* out, const float* a, const float* b) {
    out[3] = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    out[0] = a[0] * b[3] - a[3] * b[0] - a[1] * b[2] + a[2] * b[1];
    out[1] = a[1] * b[3] - a[3] * b[1] - a[2] * b[0] + a[0] * b[2];
    out[2] = a[2] * b[3] - a[3] * b[2] - a[0] * b[1] + a[1] * b[0];
}

/**
 * Quat_RotateVector @ 0x8223BBB0 | size: 0xFC
 *
 * v' = 2 (q.v) q + (2w^2 - 1) v + 2w (q x v)
 */
void Quat_RotateVector(const float* quat, const float* vec, float* out) {
    const float alongAxis = (quat[0] * vec[0] + quat[1] * vec[1] + quat[2] * vec[2]) * 2.0f;
    const float alongVec  = quat[3] * quat[3] * 2.0f - 1.0f;
    const float alongPerp = quat[3] * 2.0f;
    const float perp[3] = {
        quat[1] * vec[2] - quat[2] * vec[1],
        quat[2] * vec[0] - quat[0] * vec[2],
        quat[0] * vec[1] - quat[1] * vec[0],
    };
    const float source[3] = { vec[0], vec[1], vec[2] };

    for (int axis = 0; axis < 3; axis++) {
        out[axis] = quat[axis] * alongAxis + source[axis] * alongVec + perp[axis] * alongPerp;
    }
}

/**
 * Quat_RotateVectorInverse @ 0x8223BCB0 | size: 0xFC
 *
 * v' = 2 (q.v) q + (2w^2 - 1) v - 2w (q x v)
 */
void Quat_RotateVectorInverse(const float* quat, const float* vec, float* out) {
    const float inverse[4] = { -quat[0], -quat[1], -quat[2], quat[3] };
    Quat_RotateVector(inverse, vec, out);
}

/**
 * QuatPose_Combine @ 0x8223BDB0 | size: 0x6C
 */
void QuatPose_Combine(QuatPose* out, const QuatPose* a, const QuatPose* b) {
    Quat_RotateVector(a->m_rotation, b->m_translation, out->m_translation);
    for (int axis = 0; axis < 3; axis++) {
        out->m_translation[axis] += a->m_translation[axis];
    }
    Quat_Multiply(out->m_rotation, a->m_rotation, b->m_rotation);
}

/**
 * QuatPose_CombineInverse @ 0x8223BE20 | size: 0xB0
 *
 * The inverse pose of b is conjugate(b.rotation) with the translation
 * -(conjugate(b.rotation) rotating b.translation); that is then combined with a.
 */
void QuatPose_CombineInverse(QuatPose* out, const QuatPose* a, const QuatPose* b) {
    out->m_rotation[0] = -b->m_rotation[0];
    out->m_rotation[1] = -b->m_rotation[1];
    out->m_rotation[2] = -b->m_rotation[2];
    out->m_rotation[3] = b->m_rotation[3];

    float inverseTranslation[3];
    Quat_RotateVector(out->m_rotation, b->m_translation, inverseTranslation);
    for (int axis = 0; axis < 3; axis++) {
        inverseTranslation[axis] = g_hitVectorFlip[axis] - inverseTranslation[axis];
    }

    Quat_RotateVector(a->m_rotation, inverseTranslation, out->m_translation);
    for (int axis = 0; axis < 3; axis++) {
        out->m_translation[axis] += a->m_translation[axis];
    }
    Quat_MultiplyConjugate(out->m_rotation, a->m_rotation, b->m_rotation);
}

/**
 * Quat_Normalize @ 0x820C42D8 | size: 0x64
 */
void Quat_Normalize(float* quat) {
    const float lengthSquared = quat[0] * quat[0] + quat[1] * quat[1] +
                                quat[2] * quat[2] + quat[3] * quat[3];
    const float scale = lengthSquared == 0.0f ? 0.0f : 1.0f / sqrtf(lengthSquared);
    for (int lane = 0; lane < 4; lane++) {
        quat[lane] *= scale;
    }
}

/** Quat_GetAngle @ 0x820C4340 (was util_4340) | size: 0x90 */
float Quat_GetAngle(const float* quat) {
    const float w = quat[3];
    if (!(w > -1.0f)) {
        return 3.1415927f;
    }
    return w < 1.0f ? 2.0f * acosf(w) : 0.0f;
}

/** phBoundCapsule_B0E0_p45 @ 0x8223B0E0 | size: 0xB8. The project's name for it is wrong. */
void Quat_ToAxisAngle(const float* quat, float* axis, float* angle) {
    *angle = Quat_GetAngle(quat);
    const float lengthSquared = quat[0] * quat[0] + quat[1] * quat[1] + quat[2] * quat[2];
    const float scale = lengthSquared > 1.0e-5f ? 1.0f / sqrtf(lengthSquared) : 0.0f;
    for (int lane = 0; lane < 3; lane++) {
        axis[lane] = quat[lane] * scale;
    }
}

/** Quat_FromAxisAngle (phBoundCapsule_B198_fw) @ 0x8223B198 | size: 0x7C */
void Quat_FromAxisAngle(float* quat, const float* axis, float angle) {
    float cosine;
    float sine;
    ph_SinCos(&cosine, &sine, 0.5f * angle);
    quat[0] = axis[0] * sine;
    quat[1] = axis[1] * sine;
    quat[2] = axis[2] * sine;
    quat[3] = cosine;
}

static inline float Dot3(const float* a, const float* b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static inline void Cross3(float* out, const float* a, const float* b) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

/** out = v / |v|; a zero vector stays zero. */
static inline void Normalize3(float* out, const float* v) {
    const float lengthSquared = Dot3(v, v);
    const float scale = lengthSquared == 0.0f ? 0.0f : 1.0f / sqrtf(lengthSquared);
    for (int lane = 0; lane < 3; lane++) {
        out[lane] = v[lane] * scale;
    }
}

static inline void SetIdentityQuat(float* quat) {
    quat[0] = quat[1] = quat[2] = 0.0f;
    quat[3] = 1.0f;
}

static const float kSameDirection = 1.0e-6f;  // @ 0x82079B10, limit for the difference of a cosine from 1

/**
 * Quat_FromTwoDirections (crIKSolverGleicherLimb_B4B8) @ 0x8223B4B8 | size: 0x1F0
 *
 * (from x to, 1 + from . to) is twice the half angle form, up to the length.
 */
bool Quat_FromTwoDirections(float* quat, const float* from, const float* to) {
    float unitFrom[3];
    float unitTo[3];
    Normalize3(unitFrom, from);
    Normalize3(unitTo, to);
    const float cosine = Dot3(unitFrom, unitTo);
    if (fabsf(cosine - 1.0f) < kSameDirection) {
        SetIdentityQuat(quat);
        return true;
    }

    const float w = cosine + 1.0f;
    const bool isUnique = !(fabsf(w) < kSameDirection);
    if (!isUnique) {
        // Half a turn about an axis across `from`. The comparisons are signed, so
        // for a direction along -z this can still give a zero axis.
        const bool isZLargest = !(from[0] >= from[1]) ? !(from[1] >= from[2]) : !(from[0] >= from[2]);
        unitTo[0] = 0.0f;
        unitTo[1] = isZLargest ? 1.0f : 0.0f;
        unitTo[2] = isZLargest ? 0.0f : 1.0f;
    }
    Cross3(quat, unitFrom, unitTo);
    quat[3] = w;
    Quat_Normalize(quat);
    return isUnique;
}

/** Quat_FromTwoDirectionsAbout (util_B6A8) @ 0x8223B6A8 | size: 0x228 */
void Quat_FromTwoDirectionsAbout(float* quat, const float* from, const float* to, const float* axis) {
    // Only the parts across the axis count.
    const float fromAlong = Dot3(from, axis);
    const float toAlong = Dot3(to, axis);
    float across[3];
    float unitFrom[3];
    float unitTo[3];
    for (int lane = 0; lane < 3; lane++) {
        across[lane] = from[lane] - axis[lane] * fromAlong;
    }
    Normalize3(unitFrom, across);
    for (int lane = 0; lane < 3; lane++) {
        across[lane] = to[lane] - axis[lane] * toAlong;
    }
    Normalize3(unitTo, across);

    const float cosine = Dot3(unitFrom, unitTo);
    if (fabsf(cosine - 1.0f) < kSameDirection) {
        SetIdentityQuat(quat);
        return;
    }
    if (fabsf(cosine + 1.0f) < kSameDirection) {
        Quat_FromAxisAngle(quat, axis, kPi);
        return;
    }
    const float angle = (float)acos((double)cosine);
    float normal[3];
    Cross3(normal, unitFrom, unitTo);
    if (Dot3(normal, axis) >= 0.0f) {
        Quat_FromAxisAngle(quat, axis, angle);
    } else {
        const float reverseAxis[4] = {-axis[0], -axis[1], -axis[2], 0.0f};
        Quat_FromAxisAngle(quat, reverseAxis, angle);
    }
}

/**
 * Quat_GetTwist (phBoundCapsule_BA80_h) @ 0x8223BA80 | size: 0x130
 *
 * Turns the axis back to where it was by the shortest way; what is left of the
 * rotation is about the axis.
 */
float Quat_GetTwist(const float* quat, const float* axis) {
    float turnedAxis[4];
    float back[4];
    float twist[4];
    Quat_RotateVector(quat, axis, turnedAxis);
    Quat_FromTwoDirections(back, turnedAxis, axis);
    twist[0] = back[3] * quat[0] + back[0] * quat[3] + back[1] * quat[2] - back[2] * quat[1];
    twist[1] = back[3] * quat[1] + back[1] * quat[3] + back[2] * quat[0] - back[0] * quat[2];
    twist[2] = back[3] * quat[2] + back[2] * quat[3] + back[0] * quat[1] - back[1] * quat[0];
    twist[3] = back[3] * quat[3] - back[0] * quat[0] - back[1] * quat[1] - back[2] * quat[2];

    const float angle = (float)atan2((double)Dot3(twist, axis), (double)twist[3]) * 2.0f;
    if (angle > kPi) {
        return angle - kTwoPi;
    }
    return angle < -kPi ? angle + kTwoPi : angle;
}

/** util_4248 @ 0x820C4248 | size: 0x90 */
void Quat_ScaleAngle(float* quat, float scale) {
    float axis[3];
    float angle;
    Quat_ToAxisAngle(quat, axis, &angle);
    const float lengthSquared = axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2];
    if (lengthSquared > 0.999f && angle * angle > 0.0f) {
        Quat_FromAxisAngle(quat, axis, angle * scale);
    }
}

/**
 * Quat_AngleBetween @ 0x82137BF8 | size: 0xAC
 *
 * A dot product outside (-1, 1) counts as no rotation.
 */
float Quat_AngleBetween(const float* a, const float* b) {
    const float dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    if (dot <= -1.0f || dot >= 1.0f) {
        return 0.0f;
    }
    return 2.0f * (float)acos(fabs((double)dot));
}

/**
 * Quat_Slerp @ 0x8223AED0 | size: 0x11C
 *
 * The caller has to flip one input when the dot product is negative.
 */
void Quat_Slerp(float* out, float t, const float* a, const float* b) {
    const float halfAngle = Quat_AngleBetween(a, b) * 0.5f;
    const float sine = (float)sin((double)halfAngle);

    if (sine == 0.0f) {
        memmove(out, a, 4 * sizeof(float));
        return;
    }

    const float step = halfAngle * t;
    const float invSine = 1.0f / sine;
    const float weightA = (float)sin((double)(halfAngle - step)) * invSine;
    const float weightB = (float)sin((double)step) * invSine;
    for (int lane = 0; lane < 4; lane++) {
        out[lane] = a[lane] * weightA + b[lane] * weightB;
    }
    Quat_Normalize(out);
}

/** Quat_SlerpInPlace @ 0x8223AFF0 | size: 0xF0. For equal inputs it changes nothing. */
void Quat_SlerpInPlace(float* a, float t, const float* b) {
    const float halfAngle = Quat_AngleBetween(a, b) * 0.5f;
    const float sine = (float)sin((double)halfAngle);
    if (sine == 0.0f) {
        return;
    }
    const float step = halfAngle * t;
    const float invSine = 1.0f / sine;
    const float weightA = (float)sin((double)(halfAngle - step)) * invSine;
    const float weightB = (float)sin((double)step) * invSine;
    for (int lane = 0; lane < 4; lane++) {
        a[lane] = a[lane] * weightA + b[lane] * weightB;
    }
    Quat_Normalize(a);
}

/** Quat_SlerpShort @ 0x82137CA8 (was phBoundCapsule_7CA8_fw) | size: 0xC4 */
void Quat_SlerpShort(float* out, float t, const float* a, const float* b) {
    const float dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    if (dot < 0.0f) {
        const float opposite[4] = {-b[0], -b[1], -b[2], -b[3]};
        Quat_Slerp(out, t, a, opposite);
    } else {
        Quat_Slerp(out, t, a, b);
    }
}

/**
 * Matrix_Interpolate @ 0x8223ADE0 | size: 0xF0
 */
void Matrix_Interpolate(float* out, const float* a, const float* b, float t) {
    float rotationA[4];
    float rotationB[4];
    Quat_FromMatrix(rotationA, a);
    Quat_FromMatrix(rotationB, b);

    const float dot = rotationA[0] * rotationB[0] + rotationA[1] * rotationB[1] +
                      rotationA[2] * rotationB[2] + rotationA[3] * rotationB[3];
    if (dot < 0.0f) {
        for (int lane = 0; lane < 4; lane++) {
            rotationA[lane] = -rotationA[lane];
        }
    }

    Quat_Slerp(rotationA, t, rotationA, rotationB);
    Quat_ToMatrix(out, rotationA);
    for (int lane = 12; lane < 16; lane++) {
        out[lane] = a[lane] + (b[lane] - a[lane]) * t;
    }
}

/** Normalizes three lanes; a zero vector stays zero. */
static void NormalizeAxis(float* axis) {
    const float lengthSquared = axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2];
    const float scale = (lengthSquared == 0.0f) ? 0.0f : 1.0f / sqrtf(lengthSquared);
    for (int lane = 0; lane < 3; lane++) {
        axis[lane] *= scale;
    }
}

static void CrossAxes(float* out, const float* a, const float* b) {
    const float x = a[1] * b[2] - a[2] * b[1];
    const float y = a[2] * b[0] - a[0] * b[2];
    const float z = a[0] * b[1] - a[1] * b[0];
    out[0] = x;
    out[1] = y;
    out[2] = z;
}

/**
 * Matrix_LookAlong @ 0x820D5138 | size: 0x100
 */
void Matrix_LookAlong(float* matrix, const float* direction, const float* up) {
    float* right = &matrix[0];
    float* top   = &matrix[4];
    float* back  = &matrix[8];

    for (int lane = 0; lane < 3; lane++) {
        back[lane] = -direction[lane];
    }
    NormalizeAxis(back);
    CrossAxes(right, up, back);
    NormalizeAxis(right);
    CrossAxes(top, back, right);
}

// ─────────────────────────────────────────────────────────────────────────────
// Angles
// ─────────────────────────────────────────────────────────────────────────────

/**
 * Angle_Wrap @ 0x820DF0A8 | size: 0x80
 */
float Angle_Wrap(float angle) {
    const float half = (angle < 0.0f) ? -kPi : kPi;
    const float wrapped = (float)fmod((double)(half + angle), (double)kTwoPi) - half;
    return (wrapped == -kPi) ? kPi : wrapped;
}

/**
 * Angle_IsCloser @ 0x823DA190 | size: 0x64
 */
bool Angle_IsCloser(float angle, float candidate, float other) {
    return fabsf(Angle_Wrap(angle - candidate)) < fabsf(Angle_Wrap(angle - other));
}

/**
 * Angle_ClampToRange @ 0x823DA1F8 | size: 0xE8
 *
 * A range at least a full turn wide lets every angle through. When the
 * wrapped range crosses PI the upper test uses high + 2 PI, exactly as the
 * original does, so an angle below low is still moved to the nearer end.
 */
float Angle_ClampToRange(float angle, float low, float high) {
    const float kFullRange = 6.28318452835083f;  // @ 0x8207A08C - just under 2 PI

    angle = Angle_Wrap(angle);
    if (fabsf(high - low) > kFullRange) {
        return angle;
    }

    low  = Angle_Wrap(low);
    high = Angle_Wrap(high);
    const float upperLimit = (high < low) ? high + kTwoPi : high;
    if (angle >= low && angle <= upperLimit) {
        return angle;
    }
    return Angle_IsCloser(angle, low, high) ? low : high;
}

/**
 * StaysAtLow @ 0x823DA3E0 (was LocomotionStateAnim_A3E0_w) | size: 0x12C
 *
 * Which end an angle outside of a range goes to. The nearer one if the last
 * angle was inside, otherwise the last end with an advantage of 10 degrees.
 */
static bool StaysAtLow(float angle, float low, float high, float last) {
    const float kEpsilon = 1e-6f;
    const float kAdvantage = 0.174532935f;  // 10 degrees

    const float upperLimit = (high < low) ? high + kTwoPi : high;
    if (last > low + kEpsilon && last < upperLimit - kEpsilon) {
        return Angle_IsCloser(angle, low, high);
    }
    if (Angle_IsCloser(last, low, high)) {
        return fabsf(Angle_Wrap(angle - low)) < fabsf(Angle_Wrap(angle - high)) + kAdvantage;
    }
    return fabsf(Angle_Wrap(angle - low)) + kAdvantage < fabsf(Angle_Wrap(angle - high));
}

/** Angle_ClampToRangeSteady @ 0x823DA2E0 (was LocomotionStateAnim_A2E0_w) | size: 0x100 */
float Angle_ClampToRangeSteady(float angle, float low, float high, float last, float /*tolerance*/) {
    const float kFullRange = 6.28318452835083f;  // @ 0x8207A08C - just under 2 PI

    angle = Angle_Wrap(angle);
    if (fabsf(high - low) > kFullRange) {
        return angle;
    }

    low  = Angle_Wrap(low);
    high = Angle_Wrap(high);
    last = Angle_Wrap(last);
    const float upperLimit = (high < low) ? high + kTwoPi : high;
    if (angle >= low && angle <= upperLimit) {
        return angle;
    }
    return StaysAtLow(angle, low, high, last) ? low : high;
}

/** Eulers_Clamp @ 0x82137FD8 (was LocomotionStateAnim_7FD8_w) | size: 0x138 */
void Eulers_Clamp(float* eulers, const float* low, const float* high, const float* last) {
    const float kSteadyAngle = 0.174532935f;  // 10 degrees; Angle_ClampToRangeSteady does not use it
    const float kPoleMargin = 0.0872664675f;  // 5 degrees

    for (int axis = 0; axis < 3; axis++) {
        const float angle = fabsf((float)fmod((double)eulers[axis], (double)kPi));
        if (fabsf(angle - kPi * 0.5f) < kPoleMargin) {
            memcpy(eulers, last, 4 * sizeof(float));
            return;
        }
    }
    for (int axis = 0; axis < 3; axis++) {
        eulers[axis] = Angle_ClampToRangeSteady(eulers[axis], low[axis], high[axis], last[axis], kSteadyAngle);
    }
}

/**
 * Quat_ClampEulers @ 0x82138110 (was LocomotionStateAnim_8110_g) | size: 0x8C
 *
 * Goes through Euler angles: each is limited on its own, so the result can
 * be far from the input for rotations near the poles.
 */
void Quat_ClampEulers(float* quat, const float* lowEulers, const float* highEulers) {
    alignas(16) float matrix[16];
    alignas(16) float eulers[4];
    Quat_ToMatrix(matrix, quat);
    Matrix_GetEulersXYZ(matrix, eulers);
    for (int axis = 0; axis < 3; axis++) {
        eulers[axis] = Angle_ClampToRange(eulers[axis], lowEulers[axis], highEulers[axis]);
    }
    Matrix_FromEulersXYZ(matrix, eulers);
    Quat_FromMatrix(quat, matrix);
}

/**
 * Angle_SoftenChange @ 0x8213C420 (was phBoundCapsule_C420_fw) | size: 0x118
 *
 * Beyond the limit the speed is (1 + cos(x)) / 2, where x goes from 0 at the
 * limit to pi at an angle of pi. This is its integral.
 */
float Angle_SoftenChange(float softLimit, float angle, float change) {
    float low = angle;
    float high = angle + change;
    const bool isIncrease = !(change < 0.0f);
    if (!isIncrease) {
        std::swap(low, high);
    }

    float result = 0.0f;
    if (high > softLimit) {
        const float softLow = low < softLimit ? softLimit : low;
        const float range = kPi - softLimit;
        const float sineHigh = sinf((high - softLimit) * kPi / range);
        const float sineLow = sinf((softLow - softLimit) * kPi / range);
        result = (range * sineHigh * kInverseTwoPi + high * 0.5f) - (sineLow * range * kInverseTwoPi + softLow * 0.5f);
    }
    if (low < softLimit) {
        result += (high > softLimit ? softLimit : high) - low;
    }
    return isIncrease ? result : -result;
}
