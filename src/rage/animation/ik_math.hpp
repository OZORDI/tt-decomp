/**
 * ik_math.hpp - vectors and quaternions by value. Private to the ik_*.cpp files.
 */
#pragma once

#include "physics/ph_bound_layout.hpp"
#include "rage/animation/anim_math.hpp"

namespace rage {
namespace ik {

const phVec4 kIdentityQuat = {0.0f, 0.0f, 0.0f, 1.0f};  // @ 0x825CB840

inline float* Floats(phMat44& matrix) { return &matrix.row[0].x; }
inline const float* Floats(const phMat44& matrix) { return &matrix.row[0].x; }

inline phVec4 QuatOf(const phMat44& matrix) {
    alignas(16) phVec4 quat;
    Quat_FromMatrix(&quat.x, Floats(matrix));
    return quat;
}

inline phVec4 Conjugate(const phVec4& quat) {
    return {-quat.x, -quat.y, -quat.z, quat.w};
}

/** The product a * b for a = a * b. Inline in the original; the order of the terms is its order of rounding. */
inline phVec4 Product(const phVec4& a, const phVec4& b) {
    return {a.w * b.x + a.y * b.z + a.x * b.w - a.z * b.y,
            a.z * b.x + a.y * b.w + a.w * b.y - a.x * b.z,
            a.z * b.w + a.x * b.y + a.w * b.z - a.y * b.x,
            a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}

/** The product a * b for b = a * b: the same value in another order of rounding. */
inline phVec4 ProductInFront(const phVec4& a, const phVec4& b) {
    return {a.x * b.w + a.y * b.z + a.w * b.x - a.z * b.y,
            a.w * b.y + a.z * b.x + a.y * b.w - a.x * b.z,
            a.x * b.y + a.w * b.z + a.z * b.w - a.y * b.x,
            a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}

inline phVec4 Rotate(const phVec4& quat, const phVec4& vector) {
    alignas(16) phVec4 out = vector;  // the function reads w before it writes it
    Quat_RotateVector(&quat.x, &vector.x, &out.x);
    return out;
}

inline phVec4 Unrotate(const phVec4& quat, const phVec4& vector) {
    alignas(16) phVec4 out = vector;  // the function reads w before it writes it
    Quat_RotateVectorInverse(&quat.x, &vector.x, &out.x);
    return out;
}

/** a * conjugate(b) */
inline phVec4 Difference(const phVec4& a, const phVec4& b) {
    alignas(16) phVec4 out;
    Quat_MultiplyConjugate(&out.x, &a.x, &b.x);
    return out;
}

inline phVec4 TurnBetween(const phVec4& from, const phVec4& to) {
    alignas(16) phVec4 quat;
    Quat_FromTwoDirections(&quat.x, &from.x, &to.x);
    return quat;
}

}  // namespace ik
}  // namespace rage
