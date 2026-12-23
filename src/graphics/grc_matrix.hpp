/**
 * grc_matrix.hpp — Products and inverses of matrices whose vectors are rows
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/camera/camera_viewport.hpp"

// These two are expanded inline in the original.
/** Leaves w of the axes alone. */
inline void grcSetIdentity(rage::cmMatrix34& matrix) {
    for (int row = 0; row < 3; ++row) {
        rage::cmVec4& axis = matrix.m_aRows[row];
        axis.x = row == 0 ? 1.0f : 0.0f;
        axis.y = row == 1 ? 1.0f : 0.0f;
        axis.z = row == 2 ? 1.0f : 0.0f;
    }
    matrix.m_aRows[3] = {};
}
inline void grcSetIdentity(cameraMatrix44& matrix) {
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            matrix.m[row][column] = row == column ? 1.0f : 0.0f;
        }
    }
}

/** Inverse of a matrix with a translation, whatever its axes are. The result stays as it was if there is none.
 *  See Matrix_Invert. */
void grcInvert(rage::cmMatrix34& result, const rage::cmMatrix34& matrix);
/** The same in place. See Matrix_InvertInPlace. */
void grcInvert(rage::cmMatrix34& matrix);

/** pResult = pVector * matrix, four components each. @ 0x8223ECB0 */
void grcTransform(float* pResult, const float* pVector, const cameraMatrix44& matrix);
/** The same with the arguments the other way round. The result must not be the vector. @ 0x8214EA10 */
void grcTransform(const cameraMatrix44& matrix, const float* pVector, float* pResult);
/** result = left * right. @ 0x8223EFA8 */
void grcMultiply(cameraMatrix44& result, const cameraMatrix44& right, const cameraMatrix44& left);
/** left = left * right. @ 0x8223ED88 */
void grcMultiply(cameraMatrix44& left, const cameraMatrix44& right);
