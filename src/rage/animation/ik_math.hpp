/**
 * ik_math.hpp - vectors and quaternions by value. Private to the ik_*.cpp files.
 */
#pragma once

#include "physics/ph_bound_layout.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/math/rounded_product.hpp"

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

/**
 * The order in which the terms of one component of a * b are added, which decides how it is rounded. For x they are
 * W: a.w * b.x, Own: a.x * b.w, Cross: a.y * b.z; the fourth, a.z * b.y, is always taken off last.
 */
enum class TermOrder { kWOwnCross, kWCrossOwn, kOwnWCross, kOwnCrossW, kCrossWOwn, kCrossOwnW };

struct ProductOrder {
    TermOrder x;
    TermOrder y;
    TermOrder z;
};

__attribute__((always_inline)) inline float ProductComponent(TermOrder order, float aW, float aOwn, float aNext,
                                                             float aLast, float bW, float bOwn, float bNext,
                                                             float bLast) {
    switch (order) {
        case TermOrder::kWOwnCross: return RoundedProduct(aW, bOwn) + aOwn * bW + aNext * bLast - aLast * bNext;
        case TermOrder::kWCrossOwn: return RoundedProduct(aW, bOwn) + aNext * bLast + aOwn * bW - aLast * bNext;
        case TermOrder::kOwnWCross: return RoundedProduct(aOwn, bW) + aW * bOwn + aNext * bLast - aLast * bNext;
        case TermOrder::kOwnCrossW: return RoundedProduct(aOwn, bW) + aNext * bLast + aW * bOwn - aLast * bNext;
        case TermOrder::kCrossWOwn: return RoundedProduct(aNext, bLast) + aW * bOwn + aOwn * bW - aLast * bNext;
        case TermOrder::kCrossOwnW: return RoundedProduct(aNext, bLast) + aOwn * bW + aW * bOwn - aLast * bNext;
    }
    return 0.0f;
}

/** The product a * b, rounded in the given order. */
__attribute__((always_inline)) inline phVec4 Product(const phVec4& a, const phVec4& b, const ProductOrder& order) {
    return {ProductComponent(order.x, a.w, a.x, a.y, a.z, b.w, b.x, b.y, b.z),
            ProductComponent(order.y, a.w, a.y, a.z, a.x, b.w, b.y, b.z, b.x),
            ProductComponent(order.z, a.w, a.z, a.x, a.y, b.w, b.z, b.x, b.y),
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
