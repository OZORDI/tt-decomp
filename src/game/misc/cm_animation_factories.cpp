/**
 * cm_animation_factories.cpp — Existing cm operators implementations grouped by owner.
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
extern const void* rage_cmAnimCamOrientation_vtable;

extern const void* rage_cmAnimCamFov_vtable;

extern const void* rage_cmAnimBonePosition_vtable;

extern const void* rage_cmAnimBoneOrientation_vtable;

extern const void* rage_cmAnimDuration_vtable;

extern const void* rage_cmAnimCamFStop_vtable;
}

// @ 0x82053FEC

// ── rage::cmAnimCamOrientation inline constructor ────────────────────────────

/**
 * cmOperatorCtor_vfn_0_5AD0_1 @ 0x82185AD0 | size: 0x94
 *
 * Allocates 32 bytes, zero-initializes, sets field+28 to 2 (numInputs),
 * and sets vtable to rage::cmAnimCamOrientation.
 */
// cmOperatorCtor_vfn_0_5AD0_1 @ 0x82185AD0
void* cmOperatorCtor_cmAnimCamOrientation() {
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
        fields[0] = (uint32_t)(uintptr_t)&rage_cmAnimCamOrientation_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmAnimCamFov inline constructor ────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_5B68_1 @ 0x82185B68 | size: 0x94
 *
 * Allocates 32 bytes, zero-initializes, sets field+28 to 2 (numInputs),
 * and sets vtable to rage::cmAnimCamFov.
 */
// cmOperatorCtor_vfn_0_5B68_1 @ 0x82185B68
void* cmOperatorCtor_cmAnimCamFov() {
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
        fields[0] = (uint32_t)(uintptr_t)&rage_cmAnimCamFov_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmAnimBonePosition inline constructor ──────────────────────────────

/**
 * cmOperatorCtor_vfn_0_5C00_1 @ 0x82185C00 | size: 0x9c
 *
 * Allocates 40 bytes, zero-initializes, sets field+36 to 3 (numInputs),
 * and sets vtable to rage::cmAnimBonePosition.
 */
// cmOperatorCtor_vfn_0_5C00_1 @ 0x82185C00
void* cmOperatorCtor_cmAnimBonePosition() {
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
        fields[0] = (uint32_t)(uintptr_t)&rage_cmAnimBonePosition_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmAnimBoneOrientation inline constructor ───────────────────────────

/**
 * cmOperatorCtor_vfn_0_5CA0_1 @ 0x82185CA0 | size: 0x9c
 *
 * Allocates 40 bytes, zero-initializes, sets field+36 to 3 (numInputs),
 * and sets vtable to rage::cmAnimBoneOrientation.
 */
// cmOperatorCtor_vfn_0_5CA0_1 @ 0x82185CA0
void* cmOperatorCtor_cmAnimBoneOrientation() {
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
        fields[0] = (uint32_t)(uintptr_t)&rage_cmAnimBoneOrientation_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmAnimDuration inline constructor ──────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_5D40_1 @ 0x82185D40 | size: 0x8c
 *
 * Allocates 24 bytes, zero-initializes, sets field+20 to 1 (numInputs),
 * and sets vtable to rage::cmAnimDuration.
 */
// cmOperatorCtor_vfn_0_5D40_1 @ 0x82185D40
void* cmOperatorCtor_cmAnimDuration() {
    void* mem = cmOperatorCtor_Allocate(24);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 1; // +20  numInputs
        fields[0] = (uint32_t)(uintptr_t)&rage_cmAnimDuration_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmAnimCamFStop inline constructor ──────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_5DD0_1 @ 0x82185DD0 | size: 0x94
 *
 * Allocates 32 bytes, zero-initializes, sets field+28 to 2 (numInputs),
 * and sets vtable to rage::cmAnimCamFStop.
 */
// cmOperatorCtor_vfn_0_5DD0_1 @ 0x82185DD0
void* cmOperatorCtor_cmAnimCamFStop() {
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
        fields[0] = (uint32_t)(uintptr_t)&rage_cmAnimCamFStop_vtable;
        return mem;
    }
    return nullptr;
}
