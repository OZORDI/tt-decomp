/**
 * resource_memory.hpp — memory of loaded resource files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Resource files are loaded as one block with everything in it. The blocks are
 * in a sorted list, so that code that frees a pointer can find out that it is
 * part of a block and must not go back to the heap.
 */
#pragma once

#include "platform/platform.h"
#include <cstdint>

/** At the start of a resource file (0x20 bytes, big-endian). */
struct pgResourceHeader {
    uint32_t m_magic;       // +0x00  "csrr"
    uint32_t m_version;     // +0x04
    uint32_t m_base;        // +0x08  address of the file when it was made
    uint32_t m_size;        // +0x0C  with the header
    uint32_t m_reservedAfterSize[4];    // +0x10  purpose unknown
};

/** Returns the pointer. @ 0x820F8E10 */
void* rage_TrackMemory(void* memory, uint32_t size);
/** Takes the block that has the pointer in it off the list. @ 0x820F8EE8 */
void rage_UntrackMemory(void* pointer);

/** Allocates physical memory and puts it on the list. @ 0x820F8FB0 */
void* rage_AllocateResourceMemory(uint32_t size);
/**
 * True if a pointer is in a block, so that nobody else may free it. If it is
 * the data behind the block's 0x20-byte header, the block is freed.
 * @ 0x820F90D0
 */
bool rage_FreeResourceMemory(void* pointer);
#if !TT_PLATFORM_XBOX360
/** Only the host: whether a pointer is in a block. Nothing is freed. */
bool hostResource_Contains(const void* pointer);
#endif

/**
 * Loads a resource file of the given version, or returns null. `base` is the
 * address that the pointers in the data were made for, `size` the size with
 * the header, which is in front of the returned data. @ 0x820F9380
 */
void* rage_LoadBuild(const char* name, int32_t version, uint32_t* base, uint32_t* size);
/** The same into a buffer, at whose start the header goes. @ 0x820F9208 */
void* rage_ReloadBuild(void* buffer, int32_t bufferSize, const char* name, int32_t version,
                          uint32_t* base, uint32_t* size);

/** Extension of the resource files for this console. */
extern const char g_resourceExtension[];    // @ 0x8202FB50
