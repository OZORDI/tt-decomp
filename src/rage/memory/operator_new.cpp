/**
 * operator_new.cpp — The engine's operator new
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/rage_allocator.h"

extern "C" void sysMemAllocator_InitMainThread();   // @ 0x820C0038

/**
 * rage_Alloc @ 0x820DEC88 | size: 0x50 — operator new
 *
 * Its counterpart, operator delete, is rage_free (0x820C00C0). The memory is not cleared: the usual allocator, a
 * sysMemSimpleAllocator, fills every new block with 0xCD, see FillNewMemory (0x821862A0).
 */
extern "C" void* rage_Alloc(uint32_t byteCount) {
    sysMemAllocator_InitMainThread();
    sysMemAllocator* const allocator = rage_GetThreadAllocator();
    return allocator->vtable->Allocate(allocator, byteCount, 16);
}
