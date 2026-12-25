/**
 * rounded_product.hpp — a product that is rounded before anything is added to it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The build joins a * b + c into one operation that rounds once, as the original's compiler did (-ffp-contract=fast in
 * CMakeLists.txt). In some places the original rounds the product first (fmuls or vmulfp, then the sum), because it needs
 * the product twice or gets it from another function. The compiler would join these too as soon as it has inlined them.
 * Pragmas and __arithmetic_fence do not prevent that; an empty asm statement does, and adds no instruction.
 *
 * Only for places where the original's code shows the separate product. Test: tools/host/test_rounded_product.py
 */
#pragma once

#include "platform/platform.h"

namespace rage {

inline float RoundedProduct(float a, float b) {
    float product = a * b;
#ifdef TT_ASM_FLOAT_REGISTER
    __asm__("" : "+" TT_ASM_FLOAT_REGISTER(product));
#endif
    return product;
}

}  // namespace rage
