/**
 * host_heap.c - the heap of the host build
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The system's malloc() hands out addresses anywhere in 64 bits; this heap
 * stays in the range that host_address.h describes.
 *
 * Small blocks come from lists of free blocks of the same size, four sizes for each power of two. Large
 * ones are runs of pages, the first free run that is long enough; neighbouring free runs are joined.
 */

#include "platform/host_heap.h"
#include "platform/host_address.h"

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

enum {
    kPageSize = 0x4000,
    kSmallLimit = 0x8000,       /* whole block, with header */
    kSlabSize = 0x40000,
    kClassCount = 48,
    kMagic = 0x54544850
};

/* Directly in front of the memory. */
typedef struct BlockHeader {
    uint32_t m_magic;
    uint32_t m_start;           /* distance to the start of the block */
    uint32_t m_class;           /* from kClassCount on: a run of pages, kClassCount + their number */
    uint32_t m_size;            /* as asked for */
} BlockHeader;

typedef struct FreeBlock {
    struct FreeBlock* m_pNext;
} FreeBlock;

/* A free run of pages, sorted by address. */
typedef struct FreeRun {
    struct FreeRun* m_pNext;
    size_t m_size;
} FreeRun;

#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define HOST_HEAP_IS_CHECKED 1
#endif
#endif

/*
 * In a build with -fsanitize=address only the bytes that were asked for may be used. The heap itself reads its headers
 * and lists all the same, and a freed block waits a while before it is given out again.
 */
#ifdef HOST_HEAP_IS_CHECKED
#include <sanitizer/asan_interface.h>
#pragma clang attribute push(__attribute__((no_sanitize("address"))), apply_to = function)
enum { kWaitingCount = 0x4000 };
static void* s_waiting[kWaitingCount];
static uint32_t s_nextWaiting = 0;
#define FORBID(memory, size) ASAN_POISON_MEMORY_REGION(memory, size)
#define ALLOW(memory, size) ASAN_UNPOISON_MEMORY_REGION(memory, size)
#else
#define FORBID(memory, size) ((void)0)
#define ALLOW(memory, size) ((void)0)
#endif

static pthread_mutex_t s_mutex = PTHREAD_MUTEX_INITIALIZER;
static uint8_t* s_arena = NULL;
static uint8_t* s_arenaEnd = NULL;
static FreeRun* s_runs = NULL;
static FreeBlock* s_free[kClassCount];
static uint8_t* s_slab = NULL;
static uint8_t* s_slabEnd = NULL;

void hostAddress_Fail(const void* pointer)
{
    fprintf(stderr, "[host] The pointer %p does not fit into a 32-bit field (host_address.h).\n", pointer);
    abort();
}

enum {
    kArenaSize = 0x30000000    /* the console has 0x20000000; pointers have twice the size here */
};

#if TT_PLATFORM_APPLE

/*
 * An empty segment of the program. The system puts it into memory together with the program, before any library runs, so
 * it always has its full size and is in the range of host_address.h. A search for free room at the start is not enough:
 * the system's own malloc() takes a few pages at a random address, sometimes in the middle of the only free range.
 */
__attribute__((section("__HEAP,__heap,zerofill"), aligned(kPageSize))) static uint8_t s_reserved[kArenaSize];

/** The pages cost nothing until they are used. */
static void CreateArena(void)
{
    /* A mapping of its own in the same place, because Metal wants memory from mmap for buffers without a copy. */
    void* const memory = mmap(s_reserved, sizeof(s_reserved), PROT_READ | PROT_WRITE,
                              MAP_PRIVATE | MAP_ANON | MAP_NORESERVE | MAP_FIXED, -1, 0);
    if (memory == MAP_FAILED) {
        perror("[host] The memory for the heap");
        abort();
    }
    (void)HostAddress(s_reserved);    /* these end the program if the segment is not in the range */
    (void)HostAddress(s_reserved + sizeof(s_reserved) - 1);
    s_arena = s_reserved;
    s_arenaEnd = s_arena + sizeof(s_reserved);
    s_runs = (FreeRun*)s_arena;
    s_runs->m_pNext = NULL;
    s_runs->m_size = sizeof(s_reserved);
}

#else

/** Takes the address range for the heap. The pages cost nothing until they are used. */
static void CreateArena(void)
{
    const uint64_t first = 0x10000000u, last = 0xF0000000u;
    const uint64_t step = 0x2000000;
    for (uint64_t hint = first; hint + kArenaSize <= last; hint += step) {
        void* const memory = mmap((void*)(uintptr_t)hint, kArenaSize, PROT_READ | PROT_WRITE,
                                  MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
        if (memory == MAP_FAILED) {
            continue;
        }
        const uint64_t address = (uint64_t)(uintptr_t)memory;
        if (address >= first && address + kArenaSize <= last) {
            s_arena = (uint8_t*)memory;
            s_arenaEnd = s_arena + kArenaSize;
            s_runs = (FreeRun*)memory;
            s_runs->m_pNext = NULL;
            s_runs->m_size = kArenaSize;
            return;
        }
        munmap(memory, kArenaSize);
    }
    fprintf(stderr, "[host] There is no room for the heap of %d MB in the 32-bit address range.\n", kArenaSize >> 20);
    abort();
}

#endif

static void* TakeRun(size_t size)
{
    size = (size + kPageSize - 1) & ~(size_t)(kPageSize - 1);
    for (FreeRun** link = &s_runs; *link != NULL; link = &(*link)->m_pNext) {
        FreeRun* const run = *link;
        if (run->m_size < size) {
            continue;
        }
        if (run->m_size == size) {
            *link = run->m_pNext;
        } else {
            FreeRun* const rest = (FreeRun*)((uint8_t*)run + size);
            rest->m_pNext = run->m_pNext;
            rest->m_size = run->m_size - size;
            *link = rest;
        }
        return run;
    }
    return NULL;
}

static void GiveRun(void* memory, size_t size)
{
    FreeRun* previous = NULL;
    FreeRun* next = s_runs;
    while (next != NULL && (uint8_t*)next < (uint8_t*)memory) {
        previous = next;
        next = next->m_pNext;
    }

    FreeRun* run = (FreeRun*)memory;
    run->m_size = size;
    run->m_pNext = next;
    if (next != NULL && (uint8_t*)run + size == (uint8_t*)next) {
        run->m_size += next->m_size;
        run->m_pNext = next->m_pNext;
    }
    if (previous == NULL) {
        s_runs = run;
    } else if ((uint8_t*)previous + previous->m_size == (uint8_t*)run) {
        previous->m_size += run->m_size;
        previous->m_pNext = run->m_pNext;
    } else {
        previous->m_pNext = run;
    }
}

/** 32, 48, 48, 64, 64, 80, 96, 112, 128, 160 ... */
static uint32_t ClassSize(uint32_t index)
{
    return (((4 + (index & 3)) << (index / 4 + 3)) + 15u) & ~15u;
}

static uint32_t FindClass(size_t size)
{
    uint32_t index = 0;
    while (ClassSize(index) < size) {
        ++index;
    }
    return index;
}

static void* TakeSmall(uint32_t index)
{
    FreeBlock* const block = s_free[index];
    if (block != NULL) {
        s_free[index] = block->m_pNext;
        return block;
    }
    const uint32_t size = ClassSize(index);
    if ((size_t)(s_slabEnd - s_slab) < size) {
        s_slab = (uint8_t*)TakeRun(kSlabSize);
        if (s_slab == NULL) {
            s_slabEnd = NULL;
            return NULL;
        }
        s_slabEnd = s_slab + kSlabSize;
    }
    void* const memory = s_slab;
    s_slab += size;
    return memory;
}

void* hostHeap_Allocate(size_t size, size_t alignment)
{
    if (alignment < 16) {
        alignment = 16;
    }
    if (size > 0x7FFFFFFF) {
        return NULL;
    }
    const size_t blockSize = size + sizeof(BlockHeader) + (alignment - 16);
    const uint32_t index = blockSize <= kSmallLimit ? FindClass(blockSize)
                                                    : kClassCount + (uint32_t)((blockSize + kPageSize - 1) / kPageSize);

    pthread_mutex_lock(&s_mutex);
    if (s_arena == NULL) {
        CreateArena();
    }
    uint8_t* const block = (uint8_t*)(index < kClassCount ? TakeSmall(index) : TakeRun(blockSize));
    pthread_mutex_unlock(&s_mutex);
    if (block == NULL) {
        return NULL;
    }

    uint8_t* const memory =
        (uint8_t*)(((uintptr_t)block + sizeof(BlockHeader) + alignment - 1) & ~(uintptr_t)(alignment - 1));
    BlockHeader* const header = (BlockHeader*)memory - 1;
    header->m_magic = kMagic;
    header->m_start = (uint32_t)(memory - block);
    header->m_class = index;
    header->m_size = (uint32_t)size;
    FORBID(block, index < kClassCount ? ClassSize(index) : (size_t)(index - kClassCount) * kPageSize);
    ALLOW(memory, size);
    return memory;
}

void* hostHeap_AllocateZeroed(size_t size, size_t alignment)
{
    void* const memory = hostHeap_Allocate(size, alignment);
    if (memory != NULL) {
        memset(memory, 0, size);
    }
    return memory;
}

void hostHeap_GetRange(void** start, size_t* size)
{
    pthread_mutex_lock(&s_mutex);
    if (s_arena == NULL) {
        CreateArena();
    }
    pthread_mutex_unlock(&s_mutex);
    *start = s_arena;
    *size = (size_t)(s_arenaEnd - s_arena);
}

static int IsInArena(const void* memory)
{
    return (const uint8_t*)memory >= s_arena && (const uint8_t*)memory < s_arenaEnd;
}

static void GiveBlock(void* memory)
{
    const BlockHeader* const header = (const BlockHeader*)memory - 1;
    uint8_t* const block = (uint8_t*)memory - header->m_start;
    const uint32_t index = header->m_class;

    pthread_mutex_lock(&s_mutex);
    if (index < kClassCount) {
        FreeBlock* const freeBlock = (FreeBlock*)block;
        freeBlock->m_pNext = s_free[index];
        s_free[index] = freeBlock;
    } else {
        GiveRun(block, (size_t)(index - kClassCount) * kPageSize);
    }
    pthread_mutex_unlock(&s_mutex);
}

void hostHeap_Free(void* memory)
{
    if (memory == NULL) {
        return;
    }
    if (!IsInArena(memory)) {
        free(memory);
        return;
    }
    BlockHeader* const header = (BlockHeader*)memory - 1;
    if (header->m_magic != kMagic) {
        fprintf(stderr, "[host] %p is freed, but it is not the start of a block in use.\n", memory);
        abort();
    }
    header->m_magic = 0;
#ifdef HOST_HEAP_IS_CHECKED
    FORBID(memory, header->m_size);
    if (header->m_class < kClassCount) {
        pthread_mutex_lock(&s_mutex);
        void* const oldest = s_waiting[s_nextWaiting];
        s_waiting[s_nextWaiting] = memory;
        s_nextWaiting = (s_nextWaiting + 1) % kWaitingCount;
        pthread_mutex_unlock(&s_mutex);
        if (oldest != NULL) {
            GiveBlock(oldest);
        }
        return;
    }
#endif
    GiveBlock(memory);
}

void* hostHeap_Reallocate(void* memory, size_t size)
{
    if (memory == NULL) {
        return hostHeap_Allocate(size, 0);
    }
    if (!IsInArena(memory)) {
        return realloc(memory, size);
    }
    const size_t oldSize = ((const BlockHeader*)memory - 1)->m_size;
    void* const copy = hostHeap_Allocate(size, 0);
    if (copy != NULL) {
        memcpy(copy, memory, oldSize < size ? oldSize : size);
        hostHeap_Free(memory);
    }
    return copy;
}

uint32_t hostHeap_GetSize(const void* memory)
{
    return memory != NULL ? ((const BlockHeader*)memory - 1)->m_size : 0;
}

uint32_t hostHeap_GetTotal(void)
{
    pthread_mutex_lock(&s_mutex);
    const size_t size = (size_t)(s_arenaEnd - s_arena);
    pthread_mutex_unlock(&s_mutex);
    return (uint32_t)size;
}

uint32_t hostHeap_GetAvailable(void)
{
    size_t size = 0;
    pthread_mutex_lock(&s_mutex);
    for (const FreeRun* run = s_runs; run != NULL; run = run->m_pNext) {
        size += run->m_size;
    }
    pthread_mutex_unlock(&s_mutex);
    return (uint32_t)size;
}

#ifdef HOST_HEAP_IS_CHECKED
#pragma clang attribute pop
#endif
