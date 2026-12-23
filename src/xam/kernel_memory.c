/**
 * kernel_memory.c - physical memory and the XAM heap on the host
 * Rockstar Presents Table Tennis
 */

#include "xam/kernel.h"

#include <pthread.h>
#include <stdlib.h>
#include <string.h>

/* Blocks from MmAllocatePhysicalMemoryEx. There are few of them. */
typedef struct PhysicalBlock {
    struct PhysicalBlock* m_pNext;
    void* m_pAddress;
    uint32_t m_size;
} PhysicalBlock;

static PhysicalBlock* s_blocks = NULL;
static pthread_mutex_t s_blocksMutex = PTHREAD_MUTEX_INITIALIZER;

void* MmAllocatePhysicalMemoryEx(uint32_t dwFlags, uint32_t dwSize, uint32_t dwProtect,
                                 uint32_t dwMinAddress, uint32_t dwMaxAddress,
                                 uint32_t dwAlignment)
{
    (void)dwFlags;
    (void)dwProtect;
    (void)dwMinAddress;
    (void)dwMaxAddress;

    const size_t alignment = dwAlignment != 0 ? dwAlignment : 4096;
    if (dwSize == 0 || (alignment & (alignment - 1)) != 0) {
        return NULL;
    }

    PhysicalBlock* const block = (PhysicalBlock*)malloc(sizeof(PhysicalBlock));
    void* address = NULL;
    if (block == NULL ||
        posix_memalign(&address, alignment < sizeof(void*) ? sizeof(void*) : alignment,
                       dwSize) != 0) {
        free(block);
        return NULL;
    }
    memset(address, 0, dwSize);

    block->m_pAddress = address;
    block->m_size = dwSize;
    pthread_mutex_lock(&s_blocksMutex);
    block->m_pNext = s_blocks;
    s_blocks = block;
    pthread_mutex_unlock(&s_blocksMutex);
    return address;
}

void MmFreePhysicalMemory(uint32_t dwFlags, void* pAddress)
{
    (void)dwFlags;

    pthread_mutex_lock(&s_blocksMutex);
    PhysicalBlock** link = &s_blocks;
    while (*link != NULL && (*link)->m_pAddress != pAddress) {
        link = &(*link)->m_pNext;
    }
    PhysicalBlock* const block = *link;
    if (block != NULL) {
        *link = block->m_pNext;
    }
    pthread_mutex_unlock(&s_blocksMutex);

    /* An address from elsewhere is left alone. */
    if (block != NULL) {
        free(pAddress);
        free(block);
    }
}

NTSTATUS NtFreeVirtualMemory(void** ppAddress, uint32_t* pdwSize, uint32_t dwFreeType, int32_t bDebugMemory)
{
    const NTSTATUS kMemoryNotAllocated = (NTSTATUS)0xC00000A0;

    (void)ppAddress;
    (void)pdwSize;
    (void)dwFreeType;
    (void)bDebugMemory;
    return kMemoryNotAllocated;
}

uint32_t MmQueryAllocationSize(void* pAddress)
{
    uint32_t size = 0;

    pthread_mutex_lock(&s_blocksMutex);
    for (const PhysicalBlock* block = s_blocks; block != NULL; block = block->m_pNext) {
        if (block->m_pAddress == pAddress) {
            size = block->m_size;
            break;
        }
    }
    pthread_mutex_unlock(&s_blocksMutex);
    return size;
}

uint64_t MmGetPhysicalAddress(void* BaseAddress)
{
    return (uint64_t)(uintptr_t)BaseAddress;
}

void* XamAlloc(uint32_t dwFlags, uint32_t dwSize)
{
    (void)dwFlags;
    return dwSize != 0 ? calloc(1, dwSize) : NULL;
}

void XamFree(void* pAddress)
{
    free(pAddress);
}
