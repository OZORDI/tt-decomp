/**
 * host_address.h - 32-bit addresses on a 64-bit host
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Some structures keep the layout of the console, where a pointer has
 * 32 bits: the resources of Direct3D, for example. On the host such a field holds the low half of a
 * pointer. That is enough, because everything the game can point to lies in one range of 4 GB:
 *
 *   - macOS loads a program at 0x100000000 plus a small random offset. Its globals, functions and
 *     stacks are in the range that begins there, and src/platform/host_heap.c takes the memory for
 *     the game's heap from the same range.
 *   - Elsewhere the range begins at 0; the program has to be linked at a fixed low address (-no-pie).
 *
 * HostAddress stops the program if a pointer is outside the range, so a wrong address is never stored.
 * In the build for the original processor both functions only convert the type.
 */
#pragma once

#include <stdint.h>

#include "platform/platform.h"

#if TT_PLATFORM_XBOX360
#define HOST_ADDRESS_RANGE 0u
#elif TT_PLATFORM_APPLE
#define HOST_ADDRESS_RANGE 0x100000000u
#else
#define HOST_ADDRESS_RANGE 0u
#endif

#ifdef __cplusplus
extern "C" {
#endif

/** Reports a pointer that does not fit into 32 bits, and ends the program. */
void hostAddress_Fail(const void* pointer);

static inline uint32_t HostAddress(const void* pointer)
{
#if !TT_PLATFORM_XBOX360
    if (pointer != 0 && ((uint64_t)(uintptr_t)pointer & 0xFFFFFFFF00000000u) != HOST_ADDRESS_RANGE) {
        hostAddress_Fail(pointer);
    }
#endif
    return (uint32_t)(uintptr_t)pointer;
}

static inline void* HostPointer(uint32_t address)
{
#if TT_PLATFORM_XBOX360
    return (void*)(uintptr_t)address;
#else
    return address != 0 ? (void*)(uintptr_t)(HOST_ADDRESS_RANGE | address) : (void*)0;
#endif
}

#ifdef __cplusplus
}

template <typename T>
inline T* HostPointerTo(uint32_t address) {
    return static_cast<T*>(HostPointer(address));
}
#endif
