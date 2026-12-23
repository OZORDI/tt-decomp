/**
 * grc_matrix.cpp — Products and inverses of matrices whose vectors are rows
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "graphics/grc_matrix.hpp"

#include "rage/animation/anim_math.hpp"

using rage::cmMatrix34;

void grcInvert(cmMatrix34& result, const cmMatrix34& matrix) {
    Matrix_Invert(&result.m_aRows[0].x, &matrix.m_aRows[0].x);
}

void grcInvert(cmMatrix34& matrix) {
    Matrix_InvertInPlace(&matrix.m_aRows[0].x);
}

/** grcTransform @ 0x8223ECB0 | size: 0xD8 */
void grcTransform(float* pResult, const float* pVector, const cameraMatrix44& matrix) {
    for (int column = 0; column < 4; ++column) {
        pResult[column] = pVector[0] * matrix.m[0][column] +
                          (matrix.m[2][column] * pVector[2] +
                           (matrix.m[3][column] * pVector[3] + matrix.m[1][column] * pVector[1]));
    }
}

/** grcTransform @ 0x8214EA10 | size: 0xD4 */
void grcTransform(const cameraMatrix44& matrix, const float* pVector, float* pResult) {
    for (int column = 0; column < 4; ++column) {
        pResult[column] = pVector[0] * matrix.m[0][column] +
                          (pVector[1] * matrix.m[1][column] +
                           (pVector[3] * matrix.m[3][column] + pVector[2] * matrix.m[2][column]));
    }
}

/** grcMultiply @ 0x8223EFA8 | size: 0x60 */
void grcMultiply(cameraMatrix44& result, const cameraMatrix44& right, const cameraMatrix44& left) {
    for (int row = 0; row < 4; ++row) {
        grcTransform(result.m[row], left.m[row], right);
    }
}

/** grcMultiply @ 0x8223ED88 | size: 0x220 */
void grcMultiply(cameraMatrix44& left, const cameraMatrix44& right) {
    const cameraMatrix44 copy = left;
    for (int row = 0; row < 4; ++row) {
        const float* const source = copy.m[row];
        for (int column = 0; column < 4; ++column) {
            left.m[row][column] =
                source[3] * right.m[3][column] +
                (source[2] * right.m[2][column] + (source[0] * right.m[0][column] + source[1] * right.m[1][column]));
        }
    }
}
