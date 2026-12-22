/**
 * memory.hpp — RAGE memory management system
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * atSingleton template class and memory allocation utilities.
 */

#pragma once

#include <cstdint>
#include <cstring>

// Forward declarations
extern "C" void rage_free(void* ptr);
extern "C" void* XMemAlloc(uint32_t size, uint32_t flags);           // @ 0x820C01B8 (was rage_AllocInternal), src/crt/heap.c
extern void atSingleton_dtor_7628(void* obj);
// memset is provided by <cstring>

/**
 * atSingleton
 *
 * Catch-all for objects whose class has not been identified. The disassembler
 * gave this name to unrelated functions, so only the vtable at +0x00 can be
 * relied on; many "objects" are plain arrays {data, u16 count, u16 capacity}.
 */
struct atSingleton {
    void* vtable;           // +0x00 - Virtual function table
    uint16_t flags;         // +0x04 - Element count when this is an array header
    uint16_t refCount;      // +0x06 - Capacity when this is an array header

    const char* GetDebugName();
    void UpdatePage();
    void SetEnabled(int enableFlag);
    void OnPauseCheck();
    void Shutdown();
    void DestroyTarget();
    int OnTransition(int transitionType);
};

// Global data
extern uint32_t g_grcDevicePtr;  // @ 0x8260637C (SDA +25468)
