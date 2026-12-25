/**
 * ph_spatial_math.cpp — six-dimensional vectors and matrices of the
 * articulated bodies, and the 3x3 solvers that they use.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cmath>

#include "ph_spatial_math.hpp"
#include "rage/math/rounded_product.hpp"

namespace {

/** total += other, axis rows only. */
void AddRows3(phMat44* total, const phMat44& other) {
    for (int i = 0; i < 3; i++) {
        total->row[i] = total->row[i] + other.row[i];
    }
}

/** out = other - out, axis rows only. */
void SubtractFrom3(phMat44* out, const phMat44& other) {
    for (int i = 0; i < 3; i++) {
        out->row[i] = phSplat(0.0f) - out->row[i] + other.row[i];
    }
}

void Negate3(phMat44* m) {
    for (int i = 0; i < 3; i++) {
        m->row[i] = phSplat(0.0f) - m->row[i];
    }
}

void Multiply3(phMat44* out, const phMat44& a, const phMat44& b) {
    phMatrix33_Multiply(&out->row[0].x, &a.row[0].x, &b.row[0].x);
}

} // namespace

namespace rage {

// ── Vectors ─────────────────────────────────────────────────────────────────

/**
 * phSpatialVector_Cross @ 0x822553B8 | size: 0xC0
 *
 * angular = angular x other[0], linear = linear x other[0] + angular x other[1].
 * `other` is a second motion, or a force that the motion carries along; for a
 * force the result is one too.
 */
void phSpatialVector_Cross(phSpatialVector* inOut, const phVec4* other) {
    alignas(16) const phVec4 angular = inOut->m_angular;
    inOut->m_linear = phCross3(inOut->m_linear, other[0]);
    phAdd3(&inOut->m_linear, phCross3Scalar(angular, other[1]));
    inOut->m_angular = phCross3(angular, other[0]);
}

// ── Matrices ────────────────────────────────────────────────────────────────

/** phSpatialMatrix::Copy (phArticulatedCollider_5F10_wrh) @ 0x82255F10 | size: 0xCC */
void phSpatialMatrix::Copy(const phSpatialMatrix& other) {
    *this = other;
}

/** phSpatialMatrix::Add @ 0x82255478 | size: 0xDC — fourth rows stay */
void phSpatialMatrix::Add(const phSpatialMatrix& other) {
    AddRows3(&m_upper, other.m_upper);
    AddRows3(&m_cross, other.m_cross);
    AddRows3(&m_lower, other.m_lower);
}

/** phSpatialMatrix::SubtractFrom (phJoint1Dof_5558) @ 0x82255558 | size: 0x184 — this = other - this */
void phSpatialMatrix::SubtractFrom(const phSpatialMatrix& other) {
    SubtractFrom3(&m_upper, other.m_upper);
    SubtractFrom3(&m_lower, other.m_lower);
    SubtractFrom3(&m_cross, other.m_cross);
}

/** phSpatialMatrix::Multiply (util_56E0) @ 0x822556E0 | size: 0x10C — `in` and `out` are pairs of vectors */
void phSpatialMatrix::Multiply(const phVec4* in, phVec4* out) const {
    const phVec4 first = phToWorld(m_cross, in[0]);
    const phVec4 second = phToLocal(m_cross, in[1]);
    out[0] = first + phToLocal(m_upper, in[1]);
    out[1] = second + phToLocal(m_lower, in[0]);
}

/**
 * phSpatialMatrix::SetOuterProduct (phJoint1Dof_B710) @ 0x8225B710 | size: 0xCC
 *
 * scale * force * transpose(force). Fourth rows stay.
 */
void phSpatialMatrix::SetOuterProduct(const phLinkForce& force, float scale) {
    const phVec4 linear = force.m_linear * scale;
    m_upper.row[0] = linear * force.m_linear.x;
    m_upper.row[1] = linear * force.m_linear.y;
    m_upper.row[2] = linear * force.m_linear.z;
    m_cross.row[0] = linear * force.m_angular.x;
    m_cross.row[1] = linear * force.m_angular.y;
    m_cross.row[2] = linear * force.m_angular.z;

    const phVec4 angular = force.m_angular * scale;
    m_lower.row[0] = angular * force.m_angular.x;
    m_lower.row[1] = angular * force.m_angular.y;
    m_lower.row[2] = angular * force.m_angular.z;
}

/**
 * phSpatialMatrix::GetTranslated (phJoint3Dof_4568) @ 0x82254568 | size: 0x294
 *
 * This inertia about another point; `offset` leads from the new point to the old one.
 */
void phSpatialMatrix::GetTranslated(phSpatialMatrix* out, const phVec4* offset) const {
    const phVec4& p = *offset;
    alignas(16) const phMat44 transposed = {
        {{0.0f, -p.z, p.y, 0.0f}, {p.z, 0.0f, -p.x, 0.0f}, {-p.y, p.x, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}}};

    out->m_upper = m_upper;
    out->m_cross = transposed;
    Negate3(&out->m_cross);
    Matrix_MultiplyColumns(&out->m_cross, &m_upper);
    AddRows3(&out->m_cross, m_cross);

    out->m_lower = out->m_cross;
    Matrix_MultiplyColumns(&out->m_lower, &transposed);
    for (int i = 0; i < 3; i++) {
        const phVec4 arm = phToLocal(m_cross, transposed.row[i]);
        out->m_lower.row[i] = out->m_lower.row[i] - phVec4{arm.x, arm.y, arm.z, transposed.row[i].x};
    }
    AddRows3(&out->m_lower, m_lower);
}

/**
 * phSpatialMatrix::GetInverse (phJoint3Dof_B498_h) @ 0x8225B498 | size: 0x274
 *
 * Block elimination for a symmetric positive matrix. In the result m_lower
 * answers a force with a linear velocity and m_upper a moment with an angular one.
 */
void phSpatialMatrix::GetInverse(phSpatialMatrix* out) const {
    alignas(16) phMat44 invLower;
    phMatrix33_InvertSymmetric(&m_lower, &invLower);
    alignas(16) phMat44 crossTransposed = m_cross;
    phTranspose3(&crossTransposed);

    alignas(16) phMat44 elimination;  // transpose(m_cross) / m_lower
    Multiply3(&elimination, crossTransposed, invLower);

    out->m_lower = elimination;
    Matrix_MultiplyColumns(&out->m_lower, &m_cross);
    SubtractFrom3(&out->m_lower, m_upper);
    phMatrix33_InvertPositive(&out->m_lower.row[0].x, 4);

    Multiply3(&out->m_cross, out->m_lower, elimination);

    out->m_upper = m_cross;
    Matrix_MultiplyColumns(&out->m_upper, &out->m_cross);
    out->m_upper.row[0].x += 1.0f;
    out->m_upper.row[1].y += 1.0f;
    out->m_upper.row[2].z += 1.0f;
    alignas(16) const phMat44 sum = out->m_upper;
    Multiply3(&out->m_upper, invLower, sum);

    Negate3(&out->m_cross);
}

} // namespace rage

// ── 3x3 matrices ────────────────────────────────────────────────────────────

/** phMatrix33_InvertSymmetric (phJoint3Dof_B7E0) @ 0x8225B7E0 | size: 0xA0 — writes the 3x3 part only */
void phMatrix33_InvertSymmetric(const phMat44* in, phMat44* out) {
    const float xx = in->row[0].x, xy = in->row[1].x, yy = in->row[1].y;
    const float xz = in->row[2].x, yz = in->row[2].y, zz = in->row[2].z;

    const float cofactorXY = xz * yz - xy * zz;
    const float cofactorXZ = xy * yz - xz * yy;
    const float cofactorXX = yy * zz - yz * yz;
    const float invDeterminant = 1.0f / (xz * cofactorXZ + (xx * cofactorXX + xy * cofactorXY));

    out->row[0].x = invDeterminant * cofactorXX;
    out->row[1].y = invDeterminant * (xx * zz - xz * xz);
    out->row[2].z = invDeterminant * (xx * yy - xy * xy);
    out->row[0].y = out->row[1].x = invDeterminant * cofactorXY;
    out->row[0].z = out->row[2].x = invDeterminant * cofactorXZ;
    out->row[1].z = out->row[2].y = invDeterminant * (xy * xz - xx * yz);
}

/**
 * phMatrix33_InvertPositive (phJoint3Dof_0808_2hr) @ 0x82350808 | size: 0xF4
 *
 * Inverts a symmetric positive 3x3 matrix in place by its LDL factors. `stride`
 * is the number of floats in a row. Pivots are raised to 1e-5 of the trace.
 */
void phMatrix33_InvertPositive(float* matrix, int stride) {
    float* row0 = matrix;
    float* row1 = matrix + stride;
    float* row2 = matrix + stride * 2;
    const float minPivot = (row1[1] + row2[2] + row0[0]) * 1.0e-5f;  // @ 0x8202D18C

    row0[0] = phSelect(minPivot - row0[0], minPivot, row0[0]);
    const float inv0 = 1.0f / row0[0];
    const float low10 = row1[0] * inv0;
    const float low20 = row2[0] * inv0;
    const float rest1 = row1[1] - row1[0] * low10;
    const float rest12 = row2[1] - row1[0] * low20;
    const float rest2 = row2[2] - row2[0] * low20;

    const float pivot1 = phSelect(minPivot - rest1, minPivot, rest1);
    const float inv1 = 1.0f / pivot1;
    const float low21 = inv1 * rest12;
    const float scaled10 = rage::RoundedProduct(inv1, low10);
    const float back20 = low21 * low10 - low20;
    const float pivot2 = rest2 - low21 * rest12;
    const float inv2 = 1.0f / phSelect(minPivot - pivot2, minPivot, pivot2);

    row2[2] = inv2;
    row1[2] = row2[1] = -(inv2 * low21);
    row1[1] = inv1 - row2[1] * low21;
    row0[2] = row2[0] = back20 * inv2;
    row0[1] = row1[0] = -rage::RoundedProduct(row2[0], low21) - scaled10;
    row0[0] = row2[0] * back20 + rage::RoundedProduct(scaled10, low10) + inv0;
}

/**
 * Matrix_RotationBetween (phBoundCapsule_B1F8) @ 0x8225B1F8 | size: 0x234
 *
 * Rotation that turns `from` to `to`, with the axes in columns. The vectors
 * need not have unit length. Parallel vectors give the identity, opposite ones too.
 */
void Matrix_RotationBetween(phMat44* out, const phVec4* from, const phVec4* to) {
    alignas(16) phVec4 axis = phCross3(*from, *to);
    const float axisLength = phLengthFromSquare(phDot3(axis, axis));
    if (axisLength < 1.0e-12f) {  // @ 0x82079C58
        *out = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}}};
        return;
    }

    axis = phDivide3(axis, axisLength);
    const float invLengths = 1.0f / sqrtf(phDot3(*to, *to) * phDot3(*from, *from));
    const float s = axisLength * invLengths;
    const float c = rage::RoundedProduct(phDot3(*from, *to), invLengths);
    const float t = 1.0f - c;
    const float x = axis.x, y = axis.y, z = axis.z;
    const float xs = rage::RoundedProduct(x, s), ys = rage::RoundedProduct(y, s), zs = rage::RoundedProduct(z, s);
    const float xy = rage::RoundedProduct(x * t, y), xz = rage::RoundedProduct(x * t, z);
    const float yz = rage::RoundedProduct(t * z, y);
    out->row[0].x = x * x * t + c;
    out->row[0].y = xy - zs;
    out->row[0].z = ys + xz;
    out->row[1].x = zs + xy;
    out->row[1].y = t * y * y + c;
    out->row[1].z = yz - xs;
    out->row[2].x = xz - ys;
    out->row[2].y = xs + yz;
    out->row[2].z = t * z * z + c;
    out->row[3].x = 0.0f;
    out->row[3].y = 0.0f;
    out->row[3].z = 0.0f;
}

namespace {

/** Largest |lane| of x, y and z; the first one wins. Returns -1 if none is above `*largest`. */
int FindLargestLane(const phVec4& v, float* largest) {
    const float lanes[3] = {fabsf(v.x), fabsf(v.y), fabsf(v.z)};
    int index = -1;
    for (int i = 0; i < 3; i++) {
        if (*largest < lanes[i]) {
            *largest = lanes[i];
            index = i;
        }
    }
    return index;
}

inline float& Lane(phVec4& v, int index) {
    return (&v.x)[index];
}

inline float Lane(const phVec4& v, int index) {
    return (&v.x)[index];
}

inline phVec4 Column(const phMat44& m, int index) {
    return {Lane(m.row[0], index), Lane(m.row[1], index), Lane(m.row[2], index), 0.0f};
}

/** Of the matrix {{a, b}, {c, d}}. */
inline float Determinant2(float a, float b, float c, float d) {
    return a * d - rage::RoundedProduct(b, c);
}

inline bool WithinTolerance(float value, float tolerance) {
    return value <= tolerance && value >= -tolerance;
}

} // namespace

/**
 * phMatrix33_SolveRows (phSimulator_09B0_v12) @ 0x822509B0 | size: 0x850
 *
 * Finds x with x.x * rows[0] + x.y * rows[1] + x.z * rows[2] = target. If the
 * rows are not independent, x is the shortest solution for the part of the
 * target that they span. Returns whether x solves the system.
 */
bool phMatrix33_SolveRows(const phMat44* rows, const phVec4* target, phVec4* out) {
    const float kMinElement = 1.0e-8f;             // @ 0x82079F94
    const float kRelativeTolerance = 6.0e-4f;      // @ 0x82079F90
    const phMat44& m = *rows;

    float largest = 0.0f;
    int pivotRow = -1;
    int pivotColumn = -1;
    for (int i = 0; i < 3; i++) {
        const int column = FindLargestLane(m.row[i], &largest);
        if (column >= 0) {
            pivotRow = i;
            pivotColumn = column;
        }
    }
    if (largest < kMinElement || pivotRow == -1 || pivotColumn == -1) {
        *out = phSplat(0.0f);
        return WithinTolerance(target->x, kMinElement) && WithinTolerance(target->y, kMinElement) &&
               WithinTolerance(target->z, kMinElement);
    }

    const float tolerance = largest * kRelativeTolerance;
    const float toleranceSq = tolerance * tolerance;
    const phVec4 &rowX = m.row[0], &rowY = m.row[1], &rowZ = m.row[2];
    const phVec4 cofactors[3] = {
        {Determinant2(rowY.y, rowY.z, rowZ.y, rowZ.z), -Determinant2(rowY.x, rowY.z, rowZ.x, rowZ.z), Determinant2(rowY.x, rowY.y, rowZ.x, rowZ.y), 0.0f},
        {-Determinant2(rowX.y, rowX.z, rowZ.y, rowZ.z), Determinant2(rowX.x, rowX.z, rowZ.x, rowZ.z), -Determinant2(rowX.x, rowX.y, rowZ.x, rowZ.y), 0.0f},
        {Determinant2(rowX.y, rowX.z, rowY.y, rowY.z), -Determinant2(rowX.x, rowX.z, rowY.x, rowY.z), Determinant2(rowX.x, rowX.y, rowY.x, rowY.y), 0.0f},
    };
    float cofactorSize[3];
    int cofactorColumn[3];
    float largestCofactor = 0.0f;
    int cofactorRow = -1;
    for (int i = 0; i < 3; i++) {
        cofactorSize[i] = 0.0f;
        cofactorColumn[i] = FindLargestLane(cofactors[i], &cofactorSize[i]);
        if (largestCofactor < cofactorSize[i]) {
            largestCofactor = cofactorSize[i];
            cofactorRow = i;
        }
    }

    const float determinant =
        m.row[0].x * cofactors[0].x + (m.row[0].z * cofactors[0].z + m.row[0].y * cofactors[0].y);
    const float scaledCofactor = largestCofactor * tolerance;
    const float toleranceCubed = toleranceSq * tolerance;
    const float minDeterminant = phSelect(toleranceCubed - scaledCofactor, toleranceCubed, scaledCofactor);
    if (fabsf(determinant) > minDeterminant && cofactorSize[(pivotRow + 1) % 3] > toleranceSq &&
        cofactorSize[(pivotRow + 2) % 3] > toleranceSq) {
        const float x = phDot3(cofactors[0], *target);  // also in w
        *out = phDivide3({x, phDot3(cofactors[1], *target), phDot3(cofactors[2], *target), x}, determinant);
        return true;
    }

    if (largestCofactor > toleranceSq) {
        // Two independent rows: solve in their plane.
        const phVec4& normal = cofactors[cofactorRow];
        alignas(16) const phVec4 inPlane = phSubtractScaled(*target, normal, phDot3(*target, normal) / phDot3(normal, normal));
        const int row1 = (cofactorRow + 1) % 3, row2 = (cofactorRow + 2) % 3;
        const int dropped = cofactorColumn[cofactorRow];
        const int column1 = (dropped + 1) % 3, column2 = (dropped + 2) % 3;
        const phVec4& a = m.row[row1];
        const phVec4& b = m.row[row2];

        Lane(*out, cofactorRow) = 0.0f;
        const float invDeterminant = 1.0f / Determinant2(Lane(a, column1), Lane(a, column2), Lane(b, column1), Lane(b, column2));
        Lane(*out, row1) =
            (Lane(b, column2) * Lane(inPlane, column1) - Lane(b, column1) * Lane(inPlane, column2)) * invDeterminant;
        Lane(*out, row2) =
            -((Lane(a, column2) * Lane(inPlane, column1) - Lane(a, column1) * Lane(inPlane, column2)) * invDeterminant);

        // Remove the part that has no effect.
        alignas(16) const phVec4 null = phCross3(Column(m, column1), Column(m, column2));
        *out = phSubtractScaled(*out, null, phDot3(*out, null) / phDot3(null, null));

        // The target has to depend on the same combination of columns.
        float columnSize[2];
        for (int i = 0; i < 2; i++) {
            const int column = i == 0 ? column1 : column2;
            columnSize[i] = fabsf(Lane(cofactors[2], column)) + fabsf(Lane(cofactors[1], column)) +
                            fabsf(Lane(cofactors[0], column));
        }
        const int checked = columnSize[0] < columnSize[1] ? column2 : column1;
        const float size0 = fabsf(Lane(m.row[0], dropped));
        const float size1 = fabsf(Lane(m.row[1], dropped));
        const float size2 = fabsf(Lane(m.row[2], dropped));
        int row = 2;
        if (size0 > size1) {
            if (size0 > size2) {
                row = 0;
            }
        } else if (size1 > size2) {
            row = 1;
        }
        const float left = rage::RoundedProduct(Lane(*target, checked), Lane(m.row[row], dropped));
        const float right = rage::RoundedProduct(Lane(*target, dropped), Lane(m.row[row], checked));
        const float size = phSelect(fabsf(left) - fabsf(right), fabsf(left), fabsf(right));
        return fabsf(left - right) <= phSelect(1.0f - size, 1.0f, size) * tolerance;
    }

    // All rows are parallel.
    const phVec4& pivot = m.row[pivotRow];
    alignas(16) const phVec4 along = pivot * (phDot3(*target, pivot) / phDot3(pivot, pivot));
    alignas(16) const phVec4 column = Column(m, pivotColumn);
    *out = column * (Lane(along, pivotColumn) / phDot3(column, column));
    return fabsf(target->y * pivot.x - target->x * pivot.y) <= toleranceSq &&
           fabsf(target->z * pivot.x - target->x * pivot.z) <= toleranceSq;
}

// ── Matrices with their axes in columns, and perpendicular vectors ──────────

/**
 * Matrix_MultiplyColumns @ 0x820C3BC8 | size: 0xA4
 * matrix = matrix * right, for matrices whose axes are columns. The fourth
 * row stays; the w of the others receives the old x, as in the original.
 */
void Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right) {
    const phVec4* rows = right->row;
    const phVec4 columnX = {rows[0].x, rows[1].x, rows[2].x, 0.0f};
    const phVec4 columnY = {rows[0].y, rows[1].y, rows[2].y, 0.0f};
    const phVec4 columnZ = {rows[0].z, rows[1].z, rows[2].z, 0.0f};
    for (int i = 0; i < 3; i++) {
        const phVec4 row = matrix->row[i];
        matrix->row[i] = {phDot3(row, columnX), phDot3(row, columnY), phDot3(row, columnZ), row.x};
    }
}

/**
 * Vector_GetPerpendicular @ 0x8225B128 | size: 0xDC
 * A unit vector at right angles to `axis`. w of the output is only scaled.
 */
void Vector_GetPerpendicular(const phVec4* axis, phVec4* out) {
    const float x = axis->x, y = axis->y, z = axis->z;
    if (!(x > 0.5f) && !(x < -0.5f) && !(y > 0.5f) && !(y < -0.5f)) {
        *out = {0.0f, z, -y, out->w};
    } else {
        *out = {y, -x, 0.0f, out->w};
    }
    *out = phNormalize3(*out);
}

/**
 * Vector_GetTangents (phJoint3Dof_A978_2h) @ 0x8223A978 | size: 0xD8
 *
 * Another pair of unit vectors at right angles to `axis`, which make a
 * right-handed system with it if it has unit length: axis x first = second.
 */
void Vector_GetTangents(const phVec4* axis, phVec4* outFirst, phVec4* outSecond) {
    if (fabsf(axis->x) >= fabsf(axis->y)) {
        *outFirst = {-axis->z, 0.0f, axis->x, outFirst->w};
    } else {
        *outFirst = {0.0f, axis->z, -axis->y, outFirst->w};
    }
    *outFirst = phNormalize3(*outFirst);
    *outSecond = phCross3(*axis, *outFirst);
}

/**
 * Vector_GetPerpendicularPair @ 0x8225AFF8 | size: 0x12C
 * As above, and a second unit vector: axis x first. The original returns `axis`.
 */
void Vector_GetPerpendicularPair(const phVec4* axis, phVec4* outFirst, phVec4* outSecond) {
    Vector_GetPerpendicular(axis, outFirst);
    *outSecond = phNormalize3(phCross3(*axis, *outFirst));
}

/**
 * phMat44_InvertOrthonormalInPlace (pongCreatureInst_ED10_wrh) @ 0x8233ED10 | size: 0xC0
 *
 * The w lanes of rows 0 and 1 receive x and y of the old translation, and that of
 * row 2 keeps z.
 */
void phMat44_InvertOrthonormalInPlace(phMat44* matrix) {
    const phMat44 m = *matrix;
    matrix->row[0] = {m.row[0].x, m.row[1].x, m.row[2].x, m.row[3].x};
    matrix->row[1] = {m.row[0].y, m.row[1].y, m.row[2].y, m.row[3].y};
    matrix->row[2] = {m.row[0].z, m.row[1].z, m.row[2].z, m.row[3].z};
    const phVec4& position = m.row[3];
    const auto along = [&](const phVec4& axis) {  // scalar code, unlike phDot3
        return fmaf(position.z, axis.z, fmaf(position.x, axis.x, position.y * axis.y));
    };
    matrix->row[3] = {0.0f - along(m.row[0]), 0.0f - along(m.row[1]), 0.0f - along(m.row[2]), 0.0f - position.w};
}
