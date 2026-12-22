/**
 * memory_internal.hpp — functions shared by the files split from memory.cpp
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#pragma once

#include "../memory.hpp"

#include <cstddef>
#include <cstdint>
#include <initializer_list>

extern void CCalChannel_60A8_p46(void *obj, uint32_t param);
extern void grcDevice_Shutdown(void *obj);
extern void MmFreePhysicalMemory(uint32_t flags, void *address);
extern "C" void* rage_strDuplicate(const char* str);  // @ 0x820C29E0
extern void datBase_InitChain_057A4(atSingleton* obj);
extern void *crAnimation_Construct(const char *name, int flag1, int flag2);

/** Field of a guest-layout object at a byte offset. */
template <typename T>
T& Field(void* object, size_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
}

/** Pointer held in a 32-bit field of a guest-layout object. */
inline void* GuestPointer(uint32_t address) {
    return reinterpret_cast<void*>(static_cast<uintptr_t>(address));
}

/** Virtual function `slot` of a guest-layout object (vtable at +0x00). */
template <typename Function>
Function GuestVirtual(const void* object, uint32_t slot) {
    const auto* vtable = static_cast<const uint32_t*>(GuestPointer(*static_cast<const uint32_t*>(object)));
    return reinterpret_cast<Function>(static_cast<uintptr_t>(vtable[slot]));
}
