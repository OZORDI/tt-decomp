/**
 * ph_collider_math.hpp — small matrix helpers of the collider files. Private to
 * src/physics.
 *
 * The original builds these results from three-lane dot products, which leaves
 * a copy of x in the w lane. The copy is kept because w is stored with the rest.
 */
#pragma once

#include "ph_bound_layout.hpp"

namespace rage {

/** (row0 . v, row1 . v, row2 . v): a world vector in the frame of the matrix. */
inline phVec4 phToLocal(const phMat44& m, const phVec4& v) {
    const float x = phDot3(m.row[0], v);
    return {x, phDot3(m.row[1], v), phDot3(m.row[2], v), x};
}

/** v.x*row0 + v.y*row1 + v.z*row2: a vector of the matrix's frame in the world. */
inline phVec4 phToWorld(const phMat44& m, const phVec4& v) {
    const float x = v.x * m.row[0].x + v.y * m.row[1].x + v.z * m.row[2].x;
    return {x, v.x * m.row[0].y + v.y * m.row[1].y + v.z * m.row[2].y,
            v.x * m.row[0].z + v.y * m.row[1].z + v.z * m.row[2].z, x};
}

inline phVec4 phScale(const phVec4& a, const phVec4& b) {
    return {a.x * b.x, a.y * b.y, a.z * b.z, a.w * b.w};
}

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

} // namespace rage

void phVec4_AccumulatePush(phVec4* total, const phVec4* push);  // @ 0x8223ACB0, in ph_collider.cpp
