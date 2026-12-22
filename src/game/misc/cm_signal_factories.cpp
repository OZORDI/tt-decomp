/**
 * cm_signal_factories.cpp — Existing cm operators implementations grouped by owner.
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
void sysMemAllocator_InitMainThread(void);

extern const void* rage_cmIntegrate_vtable;
}

extern uint32_t* g_sda_base;

extern "C" {
extern const void* rage_cmNoise_vtable;

extern const void* rage_cmVectorNoise_vtable;

extern const void* rage_cmSphericalNoise_vtable;

extern const void* rage_cmGNoise_vtable;

extern const void* rage_cmVectorGNoise_vtable;

extern const void* rage_cmInfo_vtable;

extern const void* rage_cmDevArg_vtable;

extern const void* rage_cmLocalRestart_vtable;

extern const void* rage_cmDifferential_vtable;
}

// @ 0x82600000 (r13)

/**
 * cmWorldRefreshableCtor::Destructor @ 0x82268438 | size: 0xa0
 *
 * Constructor variant that allocates and initializes a rage::cmIntegrate object.
 * This is one of 18 template instantiations of cmWorldRefreshableCtor for different
 * operator types.
 *
 * The function:
 * 1. Ensures thread context is initialized
 * 2. Allocates 40 bytes with 16-byte alignment from the RAGE allocator
 * 3. Zero-initializes the object
 * 4. Sets the vtable to rage::cmIntegrate
 * 5. Clears the "initialized" flag bit at offset +8
 *
 * @return Pointer to the newly constructed rage::cmIntegrate object, or nullptr on failure
 */
void* cmWorldRefreshableCtor_Destructor() {
    // Initialize main thread context if not already done
    sysMemAllocator_InitMainThread();

    // Get allocator context from SDA base
    // SDA offset 0 points to allocator context struct
    uint32_t* allocatorCtx = (uint32_t*)(uintptr_t)g_sda_base[0];

    // Get allocator object from context offset +4
    void** allocator = (void**)(uintptr_t)allocatorCtx[1];

    // Call allocator->Allocate(40, 16) via vtable slot 1
    typedef void* (*AllocateFn)(void* self, uint32_t size, uint32_t alignment);
    AllocateFn allocate = (AllocateFn)allocator[1];
    void* obj = allocate(allocator, 40, 16);

    if (obj != nullptr) {
        // Zero-initialize the object fields
        uint32_t* fields = (uint32_t*)obj;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 0; // +20
        fields[6] = 0; // +24
        fields[7] = 2; // +28 - set to 2 (likely a type/state enum)
        fields[8] = 0; // +32
        fields[9] = 0; // +36

        // Set vtable pointer to rage::cmIntegrate
        fields[0] = (uint32_t)(uintptr_t)&rage_cmIntegrate_vtable;

        // Clear bit 0 of the field at offset +8 (clear "initialized" flag)
        fields[2] = fields[2] & ~1u;
    }

    return obj;
}

// ── rage::cmNoise inline constructor ─────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_7BB8_1 @ 0x82267BB8 | size: 0x78
 *
 * Allocates 12 bytes, zero-initializes, and sets vtable to rage::cmNoise.
 */
// cmOperatorCtor_vfn_0_7BB8_1 @ 0x82267BB8
void* cmOperatorCtor_cmNoise() {
    void* mem = cmOperatorCtor_Allocate(12);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[0] = (uint32_t)(uintptr_t)&rage_cmNoise_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmVectorNoise inline constructor ───────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_7C30_1 @ 0x82267C30 | size: 0x78
 *
 * Allocates 12 bytes, zero-initializes, and sets vtable to rage::cmVectorNoise.
 */
// cmOperatorCtor_vfn_0_7C30_1 @ 0x82267C30
void* cmOperatorCtor_cmVectorNoise() {
    void* mem = cmOperatorCtor_Allocate(12);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[0] = (uint32_t)(uintptr_t)&rage_cmVectorNoise_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmSphericalNoise inline constructor ────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_7CA8_1 @ 0x82267CA8 | size: 0x78
 *
 * Allocates 12 bytes, zero-initializes, and sets vtable to rage::cmSphericalNoise.
 */
// cmOperatorCtor_vfn_0_7CA8_1 @ 0x82267CA8
void* cmOperatorCtor_cmSphericalNoise() {
    void* mem = cmOperatorCtor_Allocate(12);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[0] = (uint32_t)(uintptr_t)&rage_cmSphericalNoise_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmGNoise inline constructor ────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_7D20_1 @ 0x82267D20 | size: 0x78
 *
 * Allocates 12 bytes, zero-initializes, and sets vtable to rage::cmGNoise.
 */
// cmOperatorCtor_vfn_0_7D20_1 @ 0x82267D20
void* cmOperatorCtor_cmGNoise() {
    void* mem = cmOperatorCtor_Allocate(12);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[0] = (uint32_t)(uintptr_t)&rage_cmGNoise_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmVectorGNoise inline constructor ──────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_7D98_1 @ 0x82267D98 | size: 0x78
 *
 * Allocates 12 bytes, zero-initializes, and sets vtable to rage::cmVectorGNoise.
 */
// cmOperatorCtor_vfn_0_7D98_1 @ 0x82267D98
void* cmOperatorCtor_cmVectorGNoise() {
    void* mem = cmOperatorCtor_Allocate(12);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[0] = (uint32_t)(uintptr_t)&rage_cmVectorGNoise_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmLocalRestart inline constructor ──────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_8F08_1 @ 0x82268F08 | size: 0x78
 *
 * Allocates 12 bytes, zero-initializes, and sets vtable to rage::cmLocalRestart.
 */
// cmOperatorCtor_vfn_0_8F08_1 @ 0x82268F08
void* cmOperatorCtor_cmLocalRestart() {
    void* mem = cmOperatorCtor_Allocate(12);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[0] = (uint32_t)(uintptr_t)&rage_cmLocalRestart_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmDevArg inline constructor ────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_94F0_1 @ 0x822694F0 | size: 0x78
 *
 * Allocates 20 bytes, zero-initializes, and sets vtable to rage::cmDevArg.
 */
// cmOperatorCtor_vfn_0_94F0_1 @ 0x822694F0
void* cmOperatorCtor_cmDevArg() {
    void* mem = cmOperatorCtor_Allocate(20);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[0] = (uint32_t)(uintptr_t)&rage_cmDevArg_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmInfo inline constructor ──────────────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_9608_1 @ 0x82269608 | size: 0x78
 *
 * Allocates 12 bytes, zero-initializes, and sets vtable to rage::cmInfo.
 */
// cmOperatorCtor_vfn_0_9608_1 @ 0x82269608
void* cmOperatorCtor_cmInfo() {
    void* mem = cmOperatorCtor_Allocate(12);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[0] = (uint32_t)(uintptr_t)&rage_cmInfo_vtable;
        return mem;
    }
    return nullptr;
}

// ── rage::cmDifferential inline constructor ──────────────────────────────────

/**
 * cmOperatorCtor_vfn_0_7E10_1 @ 0x82267E10 | size: 0x8c
 *
 * Allocates 24 bytes, zero-initializes, sets field+20 to 1,
 * and sets vtable to rage::cmDifferential.
 */
// cmOperatorCtor_vfn_0_7E10_1 @ 0x82267E10
void* cmOperatorCtor_cmDifferential() {
    void* mem = cmOperatorCtor_Allocate(24);
    if (mem != nullptr) {
        uint32_t* fields = (uint32_t*)mem;
        fields[1] = 0; // +4
        fields[2] = 0; // +8
        fields[3] = 0; // +12
        fields[4] = 0; // +16
        fields[5] = 1; // +20 — initial state/mode value
        fields[0] = (uint32_t)(uintptr_t)&rage_cmDifferential_vtable;
        return mem;
    }
    return nullptr;
}
