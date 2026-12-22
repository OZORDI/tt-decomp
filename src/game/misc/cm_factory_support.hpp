/**
 * cm_factory_support.hpp — Private operator-factory allocation support.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Source-organization pass: bodies and ABI declarations retain their existing
 * behavior. Address annotations are retained; relocation does not verify an
 * unresolved lift or convert a guest-memory contract into a native layout.
 */

#pragma once

#include "cm_operators.hpp"
#include <stdint.h>
#include <stddef.h>

typedef void* (*AllocFn)(void* self, uint32_t size, uint32_t alignment);

// Dependencies used by this implementation group.

extern "C" {
void sysMemAllocator_InitMainThread(void);
}

extern uint32_t* g_sda_base;

/**
 * Helper: allocate from TLS heap with 16-byte alignment.
 * Used by all cmOperatorCtor factory functions below.
 */
static void* cmOperatorCtor_Allocate(uint32_t size) {
    sysMemAllocator_InitMainThread();
    uint32_t* sdaCtx = (uint32_t*)(uintptr_t)g_sda_base[0];
    void** allocator = (void**)(uintptr_t)sdaCtx[1];
    AllocFn alloc = (AllocFn)allocator[1];
    return alloc(allocator, size, 16);
}
