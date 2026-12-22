/**
 * sys_mem_simple_allocator.hpp — rage::sysMemSimpleAllocator, the general heap
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * One block of memory divided into nodes. Free nodes are kept in 16 lists by
 * size. The object is XeTlsBlock in crt/crt_internal.h, where its constructor
 * and destructor are declared; two of the fields there have other meanings:
 *
 *   m_unk54             bytes in use, node headers included
 *   m_unk58[16]         bytes in use by each bucket (a tag given to allocations)
 *   m_largestFreeBlock  bytes available, over all free nodes
 *   m_unkA4[4]          allocation number at the start of each open layer
 *   m_snapshotIndex     number of open layers
 *   m_unkBA[0]          the open log counts in g_activeLoggingAllocatorCount
 *
 * The functions below are the virtual functions of the vtable at 0x82038C4C.
 * The class rage::sysMemSimpleAllocator in misc/rage_misc.hpp has other names
 * for some of them, and its fields are 4 bytes too far from slot to slot.
 */
#pragma once

#include <cstdint>

#include "crt/crt_internal.h"

namespace rage {

void*    sysMemSimpleAllocator_Allocate(XeTlsBlock* heap, uint32_t size, uint32_t alignment);  // [1]
void     sysMemSimpleAllocator_Free(XeTlsBlock* heap, void* memory);                           // [2]
uint32_t sysMemSimpleAllocator_GetSize(const XeTlsBlock* heap, const void* memory);            // [3]
uint32_t sysMemSimpleAllocator_GetMemoryUsed(const XeTlsBlock* heap, uint32_t bucket);         // [4]
uint32_t sysMemSimpleAllocator_GetMemoryAvailable(const XeTlsBlock* heap);                     // [5]
uint32_t sysMemSimpleAllocator_GetLargestAvailableBlock(const XeTlsBlock* heap);               // [6]
void     sysMemSimpleAllocator_SetBreakAllocId(XeTlsBlock* heap, uint32_t allocId);            // [7]
void     sysMemSimpleAllocator_Lock(XeTlsBlock* heap);                                         // [8]
void     sysMemSimpleAllocator_Unlock(XeTlsBlock* heap);                                       // [9]
void     sysMemSimpleAllocator_SetLocked(XeTlsBlock* heap, bool locked);                       // [10]
bool     sysMemSimpleAllocator_IsLocked(const XeTlsBlock* heap);                               // [11]
void     sysMemSimpleAllocator_BeginLayer(XeTlsBlock* heap);                                   // [13]
void     sysMemSimpleAllocator_EndLayer(XeTlsBlock* heap, const char* name, const char* path); // [14]
void     sysMemSimpleAllocator_BeginLogging(XeTlsBlock* heap, const char* path, bool counted); // [15]
void     sysMemSimpleAllocator_EndLogging(XeTlsBlock* heap);                                   // [16]
void     sysMemSimpleAllocator_SanityCheck(XeTlsBlock* heap);                                  // [19]
bool     sysMemSimpleAllocator_IsValidPointer(const XeTlsBlock* heap, const void* memory);     // [20]

}  // namespace rage
