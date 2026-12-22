/**
 * swf_internal.hpp — declarations shared by the swf*.cpp files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/swf.hpp"
#include "rage/memory.h"
#include <new>      // For placement new
#include <cstring>  // For strcmp
#include <cstdlib>  // For strtol

// External functions
extern "C" {
    extern "C" void rage_free(void* ptr);                  // @ 0x820C00C0 — canonical heap free (see src/crt/heap.c)
    void swfContext_Cleanup(void* ctx);         // @ 0x823F9B80 — cleanup stub (no-op in final binary)
    uint8_t atSingleton_Find(void* ptr);        // @ 0x820F90D0 — singleton registry lookup, returns nonzero if found
    void atHashMap_Clear(void* ptr);            // @ 0x8234C0E0 — iterates linked-list hash buckets, frees all nodes
    void swfFile_DestroyResources(void* ptr);   // @ 0x824035B0 — releases child resource array entries
    void swfInstance_Cleanup(void* ptr);        // @ 0x823FB670 — unlinks instance from display list
    void swfSymtab_Enumerate(void* symtab);     // @ 0x823FED10 — enumerate symtab members
    extern "C" const char* swfInternString(const char* name, void* buffer, int maxLen);  // string interning
    void* swfSymtab_Lookup(void* symtab, const char* key);   // symtab key lookup
    void rage_DebugLog(const char* msg, ...);    // debug log stub (no-op)
    void swfSymtab_Insert(void* symtab, const char* key, void* value);  // symtab insert
    void swfSymtab_Delete(void* symtab, const char* key);   // symtab key delete
    void swfPopResult(void* dst);               // pop result from call stack
    extern "C" int _stricmp(const char*, const char*);     // case-insensitive string compare
    float swfComputeFramePosition(void* ctx, void* entry, float* outMin, float* outMax);
    int32_t NtSetEvent(void* eventHandle, int32_t* previousState);
}

// Global SWF object pools (SDA - Small Data Area)
extern void* g_swfScriptObjectPool;  // @ SDA offset 19540
extern void* g_swfInstancePool;      // @ SDA offset 19536
extern void* g_swfScriptArrayPool;   // @ SDA offset 19552

namespace rage {

namespace {
using GuestAddress = uint32_t;

template <typename T>
T* FromGuestAddress(GuestAddress address) {
    return reinterpret_cast<T*>(static_cast<uintptr_t>(address));
}

template <typename T>
GuestAddress ToGuestAddress(T* pointer) {
    return static_cast<GuestAddress>(reinterpret_cast<uintptr_t>(pointer));
}

constexpr int SWF_INTERN_BUFFER_SIZE = 1024;
constexpr uint32_t SWF_ACTION_NODE_VISITED_BIT = 1;
constexpr ptrdiff_t SWF_DEFINITION_OFFSET = 0x04;
constexpr ptrdiff_t SWF_FILE_TOTAL_FRAMES_OFFSET = 0x08;
constexpr ptrdiff_t SWF_FILE_FRAME_TABLE_OFFSET = 0x0C;
constexpr ptrdiff_t SWF_FILE_RESOURCE_ARRAY_OFFSET = 0x14;
constexpr ptrdiff_t SWF_FILE_RESOURCE_COUNT_OFFSET = 0x2E;
constexpr ptrdiff_t SWF_INSTANCE_CURRENT_FRAME_OFFSET = 0xA4;
constexpr ptrdiff_t SWF_INSTANCE_IS_PLAYING_OFFSET = 0xAA;
constexpr ptrdiff_t SWF_INSTANCE_WRAP_RESET_FLAG_OFFSET = 0xAF;
constexpr ptrdiff_t SWF_INSTANCE_CHILD_LIST_OFFSET = 0xB4;
constexpr ptrdiff_t SWF_INSTANCE_NEXT_SIBLING_OFFSET = 0xB8;

struct swfValuePair {
    uint32_t data;
    uint32_t type;
};

inline void* SwfGetDefinition(const void* object) {
    return *reinterpret_cast<void* const*>(reinterpret_cast<const char*>(object) + SWF_DEFINITION_OFFSET);
}

inline uint16_t SwfGetTotalFrames(const void* fileDef) {
    return *reinterpret_cast<const uint16_t*>(reinterpret_cast<const char*>(fileDef) + SWF_FILE_TOTAL_FRAMES_OFFSET);
}

inline void* SwfGetFrameTable(const void* fileDef) {
    return *reinterpret_cast<void* const*>(reinterpret_cast<const char*>(fileDef) + SWF_FILE_FRAME_TABLE_OFFSET);
}

inline void** SwfGetResourceArray(const void* fileDef) {
    return *reinterpret_cast<void***>(const_cast<char*>(reinterpret_cast<const char*>(fileDef)) + SWF_FILE_RESOURCE_ARRAY_OFFSET);
}

inline uint16_t SwfGetResourceCount(const void* fileDef) {
    return *reinterpret_cast<const uint16_t*>(reinterpret_cast<const char*>(fileDef) + SWF_FILE_RESOURCE_COUNT_OFFSET);
}

inline uint16_t& SwfCurrentFrameRef(swfINSTANCE* instance) {
    return *reinterpret_cast<uint16_t*>(reinterpret_cast<char*>(instance) + SWF_INSTANCE_CURRENT_FRAME_OFFSET);
}

inline uint8_t& SwfIsPlayingRef(swfINSTANCE* instance) {
    return *reinterpret_cast<uint8_t*>(reinterpret_cast<char*>(instance) + SWF_INSTANCE_IS_PLAYING_OFFSET);
}

inline uint8_t& SwfWrapResetFlagRef(swfINSTANCE* instance) {
    return *reinterpret_cast<uint8_t*>(reinterpret_cast<char*>(instance) + SWF_INSTANCE_WRAP_RESET_FLAG_OFFSET);
}

inline swfINSTANCE* SwfChildList(const swfINSTANCE* instance) {
    return *reinterpret_cast<swfINSTANCE* const*>(reinterpret_cast<const char*>(instance) + SWF_INSTANCE_CHILD_LIST_OFFSET);
}

inline swfINSTANCE* SwfNextSibling(const swfINSTANCE* instance) {
    return *reinterpret_cast<swfINSTANCE* const*>(reinterpret_cast<const char*>(instance) + SWF_INSTANCE_NEXT_SIBLING_OFFSET);
}
}  // namespace

}  // namespace rage
