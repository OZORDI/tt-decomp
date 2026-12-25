/**
 * host_heap.h - the heap of the host build
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. All memory of the game comes from here, so that its addresses fit into
 * 32 bits; see host_address.h.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "platform/platform.h"

/** The heap of the host has no fixed size. A heap that the game makes only to reserve memory is not needed there. */
#define HOST_HEAP_IS_UNLIMITED (!TT_PLATFORM_XBOX360)

/** Where the original goes on with memory that it does not know, and damages other memory, the host does nothing. */
#define HOST_IGNORES_UNKNOWN_MEMORY (!TT_PLATFORM_XBOX360)

#ifdef __cplusplus
extern "C" {
#endif

/** `alignment` is a power of two, or 0 for 16. Never fails for size 0. Null if there is no memory. */
void* hostHeap_Allocate(size_t size, size_t alignment);
void* hostHeap_AllocateZeroed(size_t size, size_t alignment);
/** As realloc. */
void* hostHeap_Reallocate(void* memory, size_t size);
/** Also accepts null, and memory that comes from malloc(). */
void  hostHeap_Free(void* memory);
/** The size that was asked for. Only for memory of this heap. */
uint32_t hostHeap_GetSize(const void* memory);
/** Free memory without what is left in the blocks for small sizes. */
uint32_t hostHeap_GetAvailable(void);
/** Where all memory of this heap is. */
void hostHeap_GetRange(void** start, size_t* size);
/** All memory of the heap, used and free. */
uint32_t hostHeap_GetTotal(void);

#ifdef __cplusplus
}
#endif
