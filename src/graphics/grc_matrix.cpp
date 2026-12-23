/**
 * grc_matrix.cpp — Products and inverses of matrices whose vectors are rows
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "graphics/grc_matrix.hpp"

#include <cmath>

using rage::cmMatrix34;
using rage::cmVec4;

static float GetLargest(const cmVec4& v) {
    const float x = std::fabs(v.x);
    const float y = std::fabs(v.y);
    const float z = std::fabs(v.z);
    const float xy = x - y >= 0.0f ? x : y;
    return xy - z >= 0.0f ? xy : z;
}

/** grcInvert @ 0x820D7B90 | size: 0x250 */
void grcInvert(cmMatrix34& result, const cmMatrix34& matrix) {
    const cmVec4& x = matrix.m_aRows[0];
    const cmVec4& y = matrix.m_aRows[1];
    const cmVec4& z = matrix.m_aRows[2];
    const cmVec4 position = matrix.m_aRows[3];

    const float yz = y.y * z.z - y.z * z.y;
    const float xz = y.x * z.z - z.x * y.z;
    const float xy = y.x * z.y - z.x * y.y;
    const float determinant = x.z * xy + (x.x * yz - x.y * xz);

    const float largestX = GetLargest(x);
    const float largestY = GetLargest(y);
    const float largestZ = GetLargest(z);
    const float largestXY = largestX - largestY >= 0.0f ? largestX : largestY;
    const float largest = largestXY - largestZ >= 0.0f ? largestXY : largestZ;
    if (!(std::fabs(determinant) > largest * 3.6e-07f)) {
        return;
    }

    const float scale = 1.0f / determinant;
    float inverse[3][3];
    inverse[0][0] = scale * yz;
    inverse[1][0] = -(scale * xz);
    inverse[2][0] = scale * xy;
    inverse[0][1] = -((x.y * z.z - z.y * x.z) * scale);
    inverse[1][1] = scale * (z.z * x.x - x.z * z.x);
    inverse[2][1] = -(scale * (z.y * x.x - x.y * z.x));
    inverse[0][2] = (y.z * x.y - y.y * x.z) * scale;
    inverse[1][2] = -(scale * (y.z * x.x - y.x * x.z));
    inverse[2][2] = scale * (y.y * x.x - y.x * x.y);
    for (int row = 0; row < 3; ++row) {
        cmVec4& target = result.m_aRows[row];
        target.x = inverse[row][0];
        target.y = inverse[row][1];
        target.z = inverse[row][2];
    }
    const auto translate = [&](int column) {
        return -(position.z * inverse[2][column] +
                 (inverse[1][column] * position.y + position.x * inverse[0][column]));
    };
    cmVec4& target = result.m_aRows[3];
    target.x = translate(0);
    target.y = translate(1);
    target.z = translate(2);
}

/** grcInvert @ 0x820D7B30 | size: 0x60 */
void grcInvert(cmMatrix34& matrix) {
    const cmMatrix34 copy = matrix;
    grcInvert(matrix, copy);
}

/** grcTransform @ 0x8223ECB0 | size: 0xD8. 0x8214EA10 is the same with the matrix as the first argument and the
 *  result as the last; planes and spheres go through that one. */
void grcTransform(float* pResult, const float* pVector, const cameraMatrix44& matrix) {
    for (int column = 0; column < 4; ++column) {
        pResult[column] = pVector[0] * matrix.m[0][column] +
                          (matrix.m[2][column] * pVector[2] +
                           (matrix.m[3][column] * pVector[3] + matrix.m[1][column] * pVector[1]));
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
