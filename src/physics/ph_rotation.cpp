/**
 * ph_rotation.cpp — rotations of vectors and matrices
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "ph_rotation.hpp"

#include "ph_bound_layout.hpp"
#include "physics/ph_math.hpp"
#include "rage/animation/anim_math.hpp"


/**
 * Matrix_FromUnitAxisAngle @ 0x820C40A8 | size: 0x13C
 * Rodrigues rotation about a unit axis. Writes the 3x3 part only.
 */
void Matrix_FromUnitAxisAngle(phMat44* matrix, const float* axis, float angle) {
    const float c = cosf(angle);
    const float s = sinf(angle);
    const float t = 1.0f - c;
    const float x = axis[0], y = axis[1], z = axis[2];

    matrix->row[0].x = x * x * t + c;
    matrix->row[1].y = y * y * t + c;
    matrix->row[2].z = z * z * t + c;
    matrix->row[0].y = x * t * y + s * z;
    matrix->row[1].x = x * t * y - s * z;
    matrix->row[0].z = x * t * z - s * y;
    matrix->row[2].x = x * t * z + s * y;
    matrix->row[1].z = t * z * y + s * x;
    matrix->row[2].y = t * z * y - s * x;
}

/**
 * Matrix_FromAxisAngle @ 0x820C3DA0 | size: 0x170
 * As above for an axis of any length. Writes the 3x3 part only.
 */
void Matrix_FromAxisAngle(phMat44* matrix, const float* axis, float angle) {
    if (angle == 0.0f) {
        for (int i = 0; i < 3; i++) {
            matrix->row[i].x = i == 0 ? 1.0f : 0.0f;
            matrix->row[i].y = i == 1 ? 1.0f : 0.0f;
            matrix->row[i].z = i == 2 ? 1.0f : 0.0f;
        }
        return;
    }

    const float x = axis[0], y = axis[1], z = axis[2];
    if (x == 0.0f && y == 0.0f) {
        ph_BuildRotationMatrixZ(matrix, z > 0.0f ? angle : -angle);
    } else if (x == 0.0f && z == 0.0f) {
        ph_BuildRotationMatrixY(matrix, y > 0.0f ? angle : -angle);
    } else if (y == 0.0f && z == 0.0f) {
        ph_BuildRotationMatrixX(matrix, x > 0.0f ? angle : -angle);
    } else {
        const phVec4 unit = phNormalize3({x, y, z, 0.0f});
        Matrix_FromUnitAxisAngle(matrix, &unit.x, angle);
    }
}

/** Turns two basis rows by `angle` in the plane they span. */
static void RotateRowPair(phVec4* first, phVec4* second, float angle) {
    float c, s;
    ph_SinCos(&c, &s, angle);
    const phVec4 oldFirst = *first;
    const phVec4 oldSecond = *second;
    *second = phSubtractScaled(oldSecond * c, oldFirst, s);
    *first = phAddScaled(oldFirst * c, oldSecond, s);
}

/** Rotates a matrix about its own x axis. @ 0x820D05A0 | size: 0xB4 */
void Matrix_RotateLocalX(phMat44* matrix, float angle) {
    RotateRowPair(&matrix->row[1], &matrix->row[2], angle);
}

/** Rotates a matrix about its own y axis. @ 0x82111EA0 | size: 0xB0 */
void Matrix_RotateLocalY(phMat44* matrix, float angle) {
    RotateRowPair(&matrix->row[2], &matrix->row[0], angle);
}

/** Rotates a matrix about its own z axis. @ 0x82175D88 | size: 0xB0 */
void Matrix_RotateLocalZ(phMat44* matrix, float angle) {
    RotateRowPair(&matrix->row[0], &matrix->row[1], angle);
}

/** Rotates a vector about the x axis. @ 0x8223AB00 | size: 0x6C */
void Vector_RotateX(float* vec, float angle) {
    const float s = sinf(angle);
    const float c = cosf(angle);
    const float y = vec[1], z = vec[2];
    vec[1] = y * c - z * s;
    vec[2] = z * c + y * s;
}

/** Rotates a vector about the y axis. @ 0x8223AB70 | size: 0x6C */
void Vector_RotateY(float* vec, float angle) {
    const float s = sinf(angle);
    const float c = cosf(angle);
    const float x = vec[0], z = vec[2];
    vec[0] = x * c + z * s;
    vec[2] = z * c - x * s;
}

/**
 * Matrix_GetEulers @ 0x820D0658 | size: 0xE8
 * Angles about x, y and z of an orthonormalised copy of `matrix`.
 */
void Matrix_GetEulers(const phMat44* matrix, float* outAngles) {
    phMat44 basis = *matrix;
    Matrix_Orthonormalize(&basis.row[0].x);
    // atan2(0, 0) is avoided: both angles are 0 in that case.
    const float zy = basis.row[0].y, zx = basis.row[1].y;
    const float yy = basis.row[2].x, yx = basis.row[2].z;
    const float aboutZ = (zx != 0.0f || zy != 0.0f) ? atan2f(zy, zx) : 0.0f;
    const float aboutY = (yx != 0.0f || yy != 0.0f) ? atan2f(yy, yx) : 0.0f;
    outAngles[0] = asinf(-basis.row[2].y);
    outAngles[1] = aboutY;
    outAngles[2] = aboutZ;
}
