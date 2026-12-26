/**
 * quat_product.hpp - products of quaternions that the original has inline
 */
#pragma once

#include "physics/ph_bound_layout.hpp"
#include "rage/math/rounded_product.hpp"

namespace rage {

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
            a.w * b.w - RoundedProduct(a.x, b.x) - a.y * b.y - a.z * b.z};
}

}  // namespace rage
