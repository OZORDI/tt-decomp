/**
 * operator_new.cpp — The engine's operator new
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstdint>

#include "platform/host_heap.h"

/**
 * rage_Alloc @ 0x820DEC88 (was xe_EC88) | size: 0x50 — operator new
 *
 * The original makes sure the calling thread has an allocator (0x820C0038) and
 * returns that allocator's virtual slot 1, Allocate(byteCount, 16). Its
 * counterpart, operator delete, is rage_free @ 0x820C00C0.
 *
 * The memory is not cleared: that allocator is a sysMemSimpleAllocator, which
 * fills every new block with 0xCD, see FillNewMemory (0x821862A0).
 *
 * Host substitution: the memory comes from src/platform/host_heap.c, and rage_free
 * gives it back there.
 */
extern "C" void* rage_Alloc(uint32_t byteCount) {
    return hostHeap_Allocate(byteCount, 16);
}
