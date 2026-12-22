/**
 * cm_math_factories.cpp — Existing cm operators implementations grouped by owner.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Source-organization pass: bodies and ABI declarations retain their existing
 * behavior. Address annotations are retained; relocation does not verify an
 * unresolved lift or convert a guest-memory contract into a native layout.
 */

#include "cm_operators.hpp"
#include <stdint.h>
#include <stddef.h>
#include "cm_factory_support.hpp"

// Dependencies used by this implementation group.

extern "C" {
extern const void* rage_cmAdd_vtable;

extern const void* rage_cmSubtract_vtable;

extern const void* rage_cmMultiply_vtable;

extern const void* rage_cmDivide_vtable;

extern const void* rage_cmModulo_vtable;

extern const void* rage_cmMax_vtable;

extern const void* rage_cmMin_vtable;

extern const void* rage_cmNegate_vtable;

extern const void* rage_cmSine_vtable;

extern const void* rage_cmCosine_vtable;

extern const void* rage_cmArcCosine_vtable;

extern const void* rage_cmTangent_vtable;

extern const void* rage_cmArcTangent_vtable;

extern const void* rage_cmAbs_vtable;

extern const void* rage_cmSign_vtable;

extern const void* rage_cmInverse_vtable;

extern const void* rage_cmLerp_vtable;

extern const void* rage_cmAngleLerp_vtable;

extern const void* rage_cmRange_vtable;

extern const void* rage_cmClamp_vtable;

extern const void* rage_cmAngleDiff_vtable;

extern const void* rage_cmAbsAngleDiff_vtable;

extern const void* rage_cmClampRange_vtable;

extern const void* rage_cmSlowIn_vtable;

extern const void* rage_cmSlowOut_vtable;

extern const void* rage_cmSlowInOut_vtable;
}

// ── rage::cmAdd factory ──────────────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_6AB8_1 @ 0x82266AB8 | size: 0x94
 *
 * Allocates 32 bytes, zero-initializes, sets numInputs=2,
 * and installs rage::cmAdd vtable.
 */
// cmOperatorCtor_vfn_0_6AB8_1 @ 0x82266AB8
void* cmOperatorCtor_cmAdd() {
    void* mem = cmOperatorCtor_Allocate(32);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 0; // +20
        fields[6] = 0; // +24
        fields[7] = 2; // +28  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmAdd_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmSubtract factory ─────────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_6B50_1 @ 0x82266B50 | size: 0x94
 *
 * Allocates 32 bytes, zero-initializes, sets numInputs=2,
 * and installs rage::cmSubtract vtable.
 */
// cmOperatorCtor_vfn_0_6B50_1 @ 0x82266B50
void* cmOperatorCtor_cmSubtract() {
    void* mem = cmOperatorCtor_Allocate(32);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 0; // +20
        fields[6] = 0; // +24
        fields[7] = 2; // +28  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmSubtract_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmMultiply factory ─────────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_6BE8_1 @ 0x82266BE8 | size: 0x94
 *
 * Allocates 32 bytes, zero-initializes, sets numInputs=2,
 * and installs rage::cmMultiply vtable.
 */
// cmOperatorCtor_vfn_0_6BE8_1 @ 0x82266BE8
void* cmOperatorCtor_cmMultiply() {
    void* mem = cmOperatorCtor_Allocate(32);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 0; // +20
        fields[6] = 0; // +24
        fields[7] = 2; // +28  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmMultiply_vtable;
        return mem;
    }
    return nullptr;
}

// @ 0x82053DDC

// ── rage::cmDivide factory ───────────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_6C80_1 @ 0x82266C80 | size: 0x94
 *
 * Allocates 32 bytes, zero-initializes, sets numInputs=2,
 * and installs rage::cmDivide vtable. Binary arithmetic operator.
 */
// cmOperatorCtor_vfn_0_6C80_1 @ 0x82266C80
void* cmOperatorCtor_cmDivide() {
    void* mem = cmOperatorCtor_Allocate(32);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 0; // +20
        fields[6] = 0; // +24
        fields[7] = 2; // +28  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmDivide_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmModulo factory ───────────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_6D18_1 @ 0x82266D18 | size: 0x94
 *
 * Allocates 32 bytes, zero-initializes, sets numInputs=2,
 * and installs rage::cmModulo vtable. Binary arithmetic operator.
 */
// cmOperatorCtor_vfn_0_6D18_1 @ 0x82266D18
void* cmOperatorCtor_cmModulo() {
    void* mem = cmOperatorCtor_Allocate(32);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 0; // +20
        fields[6] = 0; // +24
        fields[7] = 2; // +28  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmModulo_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmMax factory ──────────────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_6DB0_1 @ 0x82266DB0 | size: 0x94
 *
 * Allocates 32 bytes, zero-initializes, sets numInputs=2,
 * and installs rage::cmMax vtable. Binary comparison operator.
 */
// cmOperatorCtor_vfn_0_6DB0_1 @ 0x82266DB0
void* cmOperatorCtor_cmMax() {
    void* mem = cmOperatorCtor_Allocate(32);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 0; // +20
        fields[6] = 0; // +24
        fields[7] = 2; // +28  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmMax_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmMin factory ──────────────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_6E48_1 @ 0x82266E48 | size: 0x94
 *
 * Allocates 32 bytes, zero-initializes, sets numInputs=2,
 * and installs rage::cmMin vtable. Binary comparison operator.
 */
// cmOperatorCtor_vfn_0_6E48_1 @ 0x82266E48
void* cmOperatorCtor_cmMin() {
    void* mem = cmOperatorCtor_Allocate(32);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 0; // +20
        fields[6] = 0; // +24
        fields[7] = 2; // +28  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmMin_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmNegate factory ───────────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_6EE0_1 @ 0x82266EE0 | size: 0x8C
 *
 * Allocates 24 bytes, zero-initializes, sets numInputs=1,
 * and installs rage::cmNegate vtable. Unary arithmetic operator.
 */
// cmOperatorCtor_vfn_0_6EE0_1 @ 0x82266EE0
void* cmOperatorCtor_cmNegate() {
    void* mem = cmOperatorCtor_Allocate(24);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 1; // +20  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmNegate_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmSine factory ─────────────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_6F70_1 @ 0x82266F70 | size: 0x8C
 *
 * Allocates 24 bytes, zero-initializes, sets numInputs=1,
 * and installs rage::cmSine vtable. Unary trigonometric operator.
 */
// cmOperatorCtor_vfn_0_6F70_1 @ 0x82266F70
void* cmOperatorCtor_cmSine() {
    void* mem = cmOperatorCtor_Allocate(24);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 1; // +20  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmSine_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmCosine factory ───────────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_7090_1 @ 0x82267090 | size: 0x8C
 *
 * Allocates 24 bytes, zero-initializes, sets numInputs=1,
 * and installs rage::cmCosine vtable. Unary trigonometric operator.
 */
// cmOperatorCtor_vfn_0_7090_1 @ 0x82267090
void* cmOperatorCtor_cmCosine() {
    void* mem = cmOperatorCtor_Allocate(24);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 1; // +20  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmCosine_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmArcCosine factory ────────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_7000_1 @ 0x82267000 | size: 0x8C
 *
 * Allocates 24 bytes, zero-initializes, sets numInputs=1,
 * and installs rage::cmArcCosine vtable. Unary trigonometric operator.
 */
// cmOperatorCtor_vfn_0_7000_1 @ 0x82267000
void* cmOperatorCtor_cmArcCosine() {
    void* mem = cmOperatorCtor_Allocate(24);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 1; // +20  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmArcCosine_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmTangent factory ──────────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_7120_1 @ 0x82267120 | size: 0x8C
 *
 * Allocates 24 bytes, zero-initializes, sets numInputs=1,
 * and installs rage::cmTangent vtable. Unary trigonometric operator.
 */
// cmOperatorCtor_vfn_0_7120_1 @ 0x82267120
void* cmOperatorCtor_cmTangent() {
    void* mem = cmOperatorCtor_Allocate(24);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 1; // +20  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmTangent_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmArcTangent factory ───────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_71B0_1 @ 0x822671B0 | size: 0x94
 *
 * Allocates 32 bytes, zero-initializes, sets numInputs=2,
 * and installs rage::cmArcTangent vtable. Binary trigonometric operator (atan2).
 */
// cmOperatorCtor_vfn_0_71B0_1 @ 0x822671B0
void* cmOperatorCtor_cmArcTangent() {
    void* mem = cmOperatorCtor_Allocate(32);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 0; // +20
        fields[6] = 0; // +24
        fields[7] = 2; // +28  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmArcTangent_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmAbs inline constructor ───────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_7248_1 @ 0x82267248 | size: 0x8c
 *
 * Allocates 24 bytes, zero-initializes, sets field+20 to 1 (numInputs),
 * and sets vtable to rage::cmAbs.
 */
// cmOperatorCtor_vfn_0_7248_1 @ 0x82267248
void* cmOperatorCtor_cmAbs() {
    void* mem = cmOperatorCtor_Allocate(24);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 1; // +20  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmAbs_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmSign inline constructor ──────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_72D8_1 @ 0x822672D8 | size: 0x8c
 *
 * Allocates 24 bytes, zero-initializes, sets field+20 to 1 (numInputs),
 * and sets vtable to rage::cmSign.
 */
// cmOperatorCtor_vfn_0_72D8_1 @ 0x822672D8
void* cmOperatorCtor_cmSign() {
    void* mem = cmOperatorCtor_Allocate(24);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 1; // +20  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmSign_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmInverse inline constructor ───────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_7368_1 @ 0x82267368 | size: 0x8c
 *
 * Allocates 24 bytes, zero-initializes, sets field+20 to 1 (numInputs),
 * and sets vtable to rage::cmInverse.
 */
// cmOperatorCtor_vfn_0_7368_1 @ 0x82267368
void* cmOperatorCtor_cmInverse() {
    void* mem = cmOperatorCtor_Allocate(24);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 1; // +20  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmInverse_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmLerp inline constructor ──────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_73F8_1 @ 0x822673F8 | size: 0x9c
 *
 * Allocates 40 bytes, zero-initializes, sets field+36 to 3 (numInputs),
 * and sets vtable to rage::cmLerp.
 */
// cmOperatorCtor_vfn_0_73F8_1 @ 0x822673F8
void* cmOperatorCtor_cmLerp() {
    void* mem = cmOperatorCtor_Allocate(40);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 0; // +20
        fields[6] = 0; // +24
        fields[7] = 0; // +28
        fields[8] = 0; // +32
        fields[9] = 3; // +36  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmLerp_vtable;
        return mem;
    }
    return nullptr;
}

// @ 0x8202D0F0  (gdDrillSoftShotData +112)

// ── rage::cmAngleLerp factory ────────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_7498_1 @ 0x82267498 | size: 0x9c
 *
 * Allocates 40 bytes, zero-initializes, sets numInputs=3,
 * and installs rage::cmAngleLerp vtable.
 */
// cmOperatorCtor_vfn_0_7498_1 @ 0x82267498
void* cmOperatorCtor_cmAngleLerp() {
    void* mem = cmOperatorCtor_Allocate(40);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 0; // +20
        fields[6] = 0; // +24
        fields[7] = 0; // +28
        fields[8] = 0; // +32
        fields[9] = 3; // +36  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmAngleLerp_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmRange factory ────────────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_7538_1 @ 0x82267538 | size: 0x9c
 *
 * Allocates 40 bytes, zero-initializes, sets numInputs=3,
 * and installs rage::cmRange vtable.
 */
// cmOperatorCtor_vfn_0_7538_1 @ 0x82267538
void* cmOperatorCtor_cmRange() {
    void* mem = cmOperatorCtor_Allocate(40);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 0; // +20
        fields[6] = 0; // +24
        fields[7] = 0; // +28
        fields[8] = 0; // +32
        fields[9] = 3; // +36  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmRange_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmClamp factory ────────────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_75D8_1 @ 0x822675D8 | size: 0x9c
 *
 * Allocates 40 bytes, zero-initializes, sets numInputs=3,
 * and installs rage::cmClamp vtable.
 */
// cmOperatorCtor_vfn_0_75D8_1 @ 0x822675D8
void* cmOperatorCtor_cmClamp() {
    void* mem = cmOperatorCtor_Allocate(40);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 0; // +20
        fields[6] = 0; // +24
        fields[7] = 0; // +28
        fields[8] = 0; // +32
        fields[9] = 3; // +36  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmClamp_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmAngleDiff factory ────────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_7678_1 @ 0x82267678 | size: 0x94
 *
 * Allocates 32 bytes, zero-initializes, sets numInputs=2,
 * and installs rage::cmAngleDiff vtable.
 */
// cmOperatorCtor_vfn_0_7678_1 @ 0x82267678
void* cmOperatorCtor_cmAngleDiff() {
    void* mem = cmOperatorCtor_Allocate(32);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 0; // +20
        fields[6] = 0; // +24
        fields[7] = 2; // +28  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmAngleDiff_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmAbsAngleDiff factory ─────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_7710_1 @ 0x82267710 | size: 0x94
 *
 * Allocates 32 bytes, zero-initializes, sets numInputs=2,
 * and installs rage::cmAbsAngleDiff vtable.
 */
// cmOperatorCtor_vfn_0_7710_1 @ 0x82267710
void* cmOperatorCtor_cmAbsAngleDiff() {
    void* mem = cmOperatorCtor_Allocate(32);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 0; // +20
        fields[6] = 0; // +24
        fields[7] = 2; // +28  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmAbsAngleDiff_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmClampRange factory ───────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_77A8_1 @ 0x822677A8 | size: 0x9c
 *
 * Allocates 40 bytes, zero-initializes, sets numInputs=3,
 * and installs rage::cmClampRange vtable.
 */
// cmOperatorCtor_vfn_0_77A8_1 @ 0x822677A8
void* cmOperatorCtor_cmClampRange() {
    void* mem = cmOperatorCtor_Allocate(40);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 0; // +20
        fields[6] = 0; // +24
        fields[7] = 0; // +28
        fields[8] = 0; // +32
        fields[9] = 3; // +36  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmClampRange_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmSlowIn factory ───────────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_7848_1 @ 0x82267848 | size: 0x8c
 *
 * Allocates 24 bytes, zero-initializes, sets numInputs=1,
 * and installs rage::cmSlowIn vtable.
 */
// cmOperatorCtor_vfn_0_7848_1 @ 0x82267848
void* cmOperatorCtor_cmSlowIn() {
    void* mem = cmOperatorCtor_Allocate(24);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 1; // +20  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmSlowIn_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmSlowOut factory ──────────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_78D8_1 @ 0x822678D8 | size: 0x8c
 *
 * Allocates 24 bytes, zero-initializes, sets numInputs=1,
 * and installs rage::cmSlowOut vtable.
 */
// cmOperatorCtor_vfn_0_78D8_1 @ 0x822678D8
void* cmOperatorCtor_cmSlowOut() {
    void* mem = cmOperatorCtor_Allocate(24);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 1; // +20  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmSlowOut_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmSlowInOut factory ────────────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_7968_1 @ 0x82267968 | size: 0x8c
 *
 * Allocates 24 bytes, zero-initializes, sets numInputs=1,
 * and installs rage::cmSlowInOut vtable.
 */
// cmOperatorCtor_vfn_0_7968_1 @ 0x82267968
void* cmOperatorCtor_cmSlowInOut() {
    void* mem = cmOperatorCtor_Allocate(24);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 1; // +20  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmSlowInOut_vtable;
        return mem;
    }
    return nullptr;
}
