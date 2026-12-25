/**
 * resource_memory.cpp — memory of loaded resource files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/resource_memory.hpp"

#include <cstdlib>
#include <cstring>
#include <new>

#include "rage/endian.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/fiStreamBuf.h"
#include "rage/rage_allocator.h"
#include "platform/host_heap.h"
#include "platform/resource_files.hpp"
#include "xam/xapi.h"

extern "C" void rage_DebugLog(const char* format, ...);             // @ 0x8240E6D0

const char g_resourceExtension[] = "xeck";      // @ 0x8202FB50

namespace {

const int32_t kMaxTrackedMemory = 0x2000;
const uint32_t kPhysicalMemory = 0xE0010000;    // attributes for XMemAlloc

/** The first and last byte of a block. */
struct TrackedMemory {
    uintptr_t m_first;
    uintptr_t m_last;
};

/** A sorted list of blocks. */
struct TrackedMemoryList {
    TrackedMemory m_blocks[kMaxTrackedMemory];  // +0x00000
    int32_t m_count;                            // +0x10000

    int32_t Find(const TrackedMemory& range) const;     // @ 0x820F94F0
};
TrackedMemoryList s_tracked;    // @ 0x82607C40

const uint32_t kResourceMagic = 0x63737272;

/** Reads a header and changes it to this machine's byte order. */
void ReadHeader(fiStream* stream, pgResourceHeader* header) {
    *header = {};
    fiStream_Read(stream, header, sizeof(*header));
    header->m_magic = SwapBigEndian(header->m_magic);
    header->m_version = SwapBigEndian(header->m_version);
    header->m_base = SwapBigEndian(header->m_base);
    header->m_size = SwapBigEndian(header->m_size);
}

/** TrackedMemoryList::Find @ 0x820F94F0 | size: 0xA8 — the block that contains a range, or -1. */
int32_t TrackedMemoryList::Find(const TrackedMemory& range) const {
    int32_t low = 0;
    int32_t high = m_count - 1;
    while (low <= high) {
        const int32_t middle = (low + high) >> 1;
        const TrackedMemory& block = m_blocks[middle];
        if (range.m_first >= block.m_first && range.m_last <= block.m_last) {
            return middle;
        }
        if (range.m_last < block.m_first) {
            high = middle - 1;
        } else {
            low = middle + 1;
        }
    }
    return -1;
}

} // namespace

/** rage_TrackMemory @ 0x820F8E10 | size: 0xD8 — null is not tracked. */
void* rage_TrackMemory(void* memory, uint32_t size) {
    if (memory == nullptr) {
        return nullptr;
    }
    if (s_tracked.m_count == kMaxTrackedMemory) {
        rage_DebugLog("Too many resources active, increase MAX_TRACK");
        // The original goes on and writes over what is behind the list.
        return memory;
    }

    const uintptr_t first = reinterpret_cast<uintptr_t>(memory);
    int32_t index = 0;
    while (index < s_tracked.m_count && s_tracked.m_blocks[index].m_first <= first) {
        ++index;
    }
    for (int32_t i = s_tracked.m_count; i > index; --i) {
        s_tracked.m_blocks[i] = s_tracked.m_blocks[i - 1];
    }
    s_tracked.m_blocks[index] = { first, first + size - 1 };
    ++s_tracked.m_count;
    return memory;
}

/** rage_UntrackMemory @ 0x820F8EE8 | size: 0xC8 */
void rage_UntrackMemory(void* pointer) {
    const uintptr_t address = reinterpret_cast<uintptr_t>(pointer);
    const int32_t index = s_tracked.Find({ address, address });
    if (index == -1) {
        rage_DebugLog("Invalid pointer passed to UntrackMemory");
#if !defined(__powerpc__)
        // The original goes on with -1: it moves the list down by one block,
        // which damages the eight bytes in front of it.
        return;
#endif
    }
    for (int32_t i = index; i < s_tracked.m_count; ++i) {
        s_tracked.m_blocks[i] = s_tracked.m_blocks[i + 1];    // also copies the unused block behind the last one
    }
    --s_tracked.m_count;
}

#if defined(__powerpc__)
/** What the system tells about its memory. 32 bytes. */
struct MEMORYSTATUS {
    uint32_t dwLength;           // +0x00
    uint32_t dwMemoryLoad;       // +0x04
    uint32_t dwTotalPhys;        // +0x08
    uint32_t dwAvailPhys;        // +0x0C
    uint32_t dwTotalPageFile;    // +0x10
    uint32_t dwAvailPageFile;    // +0x14
    uint32_t dwTotalVirtual;     // +0x18
    uint32_t dwAvailVirtual;     // +0x1C
};
extern "C" void GlobalMemoryStatus(MEMORYSTATUS* pStatus);    // @ 0x82566A48
#endif

/** Gives the state of the memory to the debug log. The host build has neither the numbers nor the heap. */
static inline void PrintMemoryStatus() {
#if defined(__powerpc__)
    MEMORYSTATUS status;
    GlobalMemoryStatus(&status);
    rage_DebugLog("\t\t dwLength %d", status.dwLength);
    rage_DebugLog("\t\t dwMemoryLoad %d", status.dwMemoryLoad);
    rage_DebugLog("\t\t dwTotalPhys %d", status.dwTotalPhys);
    rage_DebugLog("\t\t dwAvailPhys %d", status.dwAvailPhys);
    rage_DebugLog("\t\t dwTotalPageFile %d", status.dwTotalPageFile);
    rage_DebugLog("\t\t dwAvailPageFile %d", status.dwAvailPageFile);
    rage_DebugLog("\t\t dwTotalVirtual %d", status.dwTotalVirtual);
    rage_DebugLog("\t\t dwAvailVirtual %d", status.dwAvailVirtual);
    const int megabytes = static_cast<int>(
        rage_GetThreadAllocator()->vtable->GetMemoryAvailable(rage_GetThreadAllocator())) >> 20;
    const uint32_t bytes = rage_GetThreadAllocator()->vtable->GetMemoryAvailable(rage_GetThreadAllocator());
    rage_DebugLog("current allocator memory: %d bytes, %d MB", bytes, megabytes);
#endif
}

/** rage_AllocateResourceMemory @ 0x820F8FB0 | size: 0x118 */
void* rage_AllocateResourceMemory(uint32_t size) {
    void* const memory = XMemAlloc(size, kPhysicalMemory);
    if (memory == nullptr) {
        PrintMemoryStatus();
        rage_DebugLog("XMemAlloc (%dM) failed - Out of physical memory", size >> 20);
    }
    return rage_TrackMemory(memory, size);
}

/**
 * rage_FreeResourceMemory @ 0x820F90D0 | size: 0xA4
 *
 * The original first makes sure that the address is one of physical memory
 * (0x80000000 and up). This machine has no such addresses.
 */
bool rage_FreeResourceMemory(void* pointer) {
    const uintptr_t address = reinterpret_cast<uintptr_t>(pointer);
    const int32_t index = s_tracked.Find({ address, address });
    if (index == -1) {
        return false;
    }
    if (address - s_tracked.m_blocks[index].m_first == sizeof(pgResourceHeader)) {
        void* const block = static_cast<uint8_t*>(pointer) - sizeof(pgResourceHeader);
        rage_UntrackMemory(block);
        XMemFree(block, kPhysicalMemory);
    }
    return true;
}

/**
 * rage_free @ 0x820C00C0 | size: 0x60 — operator delete
 *
 * The blocks inside a resource are not freed on their own.
 */
extern "C" void rage_free(void* memory) {
    if (memory == nullptr || rage_FreeResourceMemory(memory)) {
        return;
    }
    if (sysMemAllocator* const allocator = rage_GetThreadAllocator()) {
        allocator->vtable->Free(allocator, memory);
    } else {
        hostHeap_Free(memory);    // the host build has no allocator for each thread
    }
}

void operator delete(void* memory) noexcept {
    rage_free(memory);
}

void operator delete(void* memory, std::size_t /*size*/) noexcept {
    rage_free(memory);
}

/**
 * rage_LoadBuild @ 0x820F9380 | size: 0x16C; the name LoadBuild is from its debug text
 *
 * At the end the original writes the data from the cache to memory, for the
 * graphics chip.
 */
void* rage_LoadBuild(const char* name, int32_t version, uint32_t* base, uint32_t* size) {
    fiStream* const stream = fiStream_OpenAll(&g_assetManager, name, g_resourceExtension, 0, true);
    if (stream == nullptr) {
        hostResource_ReportMissing(name);
        return nullptr;
    }
    pgResourceHeader header;
    ReadHeader(stream, &header);
    void* hostImage = nullptr;
    if (hostResource_Load(stream, header, base, size, &hostImage)) {
        return hostImage;       // never on the console
    }
    if (header.m_magic != kResourceMagic) {
        rage_DebugLog("LoadBuild(%s): Old format", name);
        fiStream_Close(stream);
        return nullptr;
    }
    *size = header.m_size;
    *base = header.m_base + sizeof(header);
    if (static_cast<int32_t>(header.m_version) != version) {
        rage_DebugLog("LoadBuild(%s): Version mismatch, expected %d, got %d", name, version,
                      header.m_version);
        fiStream_Close(stream);
        return nullptr;
    }

    auto* const block = static_cast<uint8_t*>(rage_AllocateResourceMemory(header.m_size));
    memcpy(block, &header, sizeof(header));
    fiStream_Read(stream, block + sizeof(header), static_cast<int32_t>(header.m_size - sizeof(header)));
    fiStream_Close(stream);
    return block + sizeof(header);
}

/** rage_ReloadBuild @ 0x820F9208 | size: 0x174 — see rage_LoadBuild; the name ReloadBuild is from its debug text. */
void* rage_ReloadBuild(void* buffer, int32_t bufferSize, const char* name, int32_t version,
                          uint32_t* base, uint32_t* size) {
    fiStream* const stream = fiStream_OpenAll(&g_assetManager, name, g_resourceExtension, 0, true);
    if (stream == nullptr) {
        hostResource_ReportMissing(name);
        return nullptr;
    }
    auto* const header = static_cast<pgResourceHeader*>(buffer);
    ReadHeader(stream, header);
    if (header->m_magic != kResourceMagic) {
        rage_DebugLog("ReloadBuild(%s): Old format", name);
        fiStream_Close(stream);
        return nullptr;
    }
    if (hostResource_Reload(stream, *header)) {
        return nullptr;         // never on the console
    }
    *size = header->m_size;
    *base = header->m_base + sizeof(*header);
    if (static_cast<int32_t>(header->m_size) > bufferSize) {
        rage_DebugLog("ReloadBuild(%s): Buffer not large enough (%d > %d)", name, header->m_size,
                      bufferSize);
        fiStream_Close(stream);
        return nullptr;
    }
    if (static_cast<int32_t>(header->m_version) != version) {
        rage_DebugLog("ReloadBuild(%s): Version mismatch, expected %d, got %d", name, version,
                      header->m_version);
        fiStream_Close(stream);
        return nullptr;
    }

    fiStream_Read(stream, header + 1, static_cast<int32_t>(header->m_size - sizeof(*header)));
    fiStream_Close(stream);
    return header + 1;
}
