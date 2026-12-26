/**
 * frag_heap.cpp — memory of the entries of rage::fragCache.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "frag_heap.hpp"

#include "frag_manager.hpp"
#include "ph_heap.hpp"
#include "platform/platform.h"
#include "rage/at_pool.hpp"
#include "rage/debug_log.h"

#include <new>

uint32_t g_savedHeaps[8] = {};  // @ 0x825EBCC0
int32_t g_savedHeapCount = 0;  // @ 0x825EBCE0

extern "C" void FillNewMemory(uint8_t* memory, uint32_t size);  // @ 0x821862A0

extern "C" uint32_t g_fragHeapEntry = 0;                           // @ 0x825EB2E8
#if TT_PLATFORM_XBOX360
extern "C" rage::fragHeapAllocator g_fragHeapAllocator = {reinterpret_cast<const sysMemAllocatorVtable*>(0x82033324)};  // @ 0x825CA2B4
#else
// Callers use slot numbers of the original, which a class of the host compiler does not have.
static void* Allocate(sysMemAllocator*, uint32_t size, uint32_t alignment) {
    return phGuestPtr(g_fragHeapAllocator.Allocate(size, alignment));
}
static void Free(sysMemAllocator*, void* memory) { g_fragHeapAllocator.Free(phGuestAddress(memory)); }
static bool IsBuildingResource(sysMemAllocator*) { return false; }
static const sysMemAllocatorVtable s_functions = {
    .Allocate = Allocate,
    .Free = Free,
    .IsBuildingResource = IsBuildingResource,
};
extern "C" rage::fragHeapAllocator g_fragHeapAllocator = {&s_functions};
#endif

namespace rage {

namespace {

/** An entry starts with its pages. */
fragList<fragPage>* Pages() {
    return phGuestPtr<fragList<fragPage>>(g_fragHeapEntry);
}

}  // namespace

/** fragPageHeap::AddPool @ 0x8212AD70 | size: 0xE8 */
void fragPageHeap::AddPool(uint32_t /*pageSize*/, uint32_t /*pageCount*/) {
    uint32_t* pools = phGuestPtr<uint32_t>(m_pPools);
    int index = 0;
    while (index < m_count && phGuestPtr<const atPoolBase>(pools[index])->GetElementSize() < kPageSize) {
        index++;
    }
    void* pool = phGuestPtr(phHeap_Allocate(sizeof(atPoolBase)));
    if (pool != nullptr) {
        new (pool) atPoolBase(kPageSize, kPageCount);
    }
    pools = phGuestPtr<uint32_t>(m_pPools);
    for (int i = m_count; i > index; i--) {
        pools[i] = pools[i - 1];
    }
    m_count++;
    pools[index] = phGuestAddress(pool);
}

/** fragPageHeap::AllocatePage @ 0x8212AE58 | size: 0xF0 */
fragPage* fragPageHeap::AllocatePage(uint32_t minSize) {
    for (int i = 0; i < m_count; i++) {
        atPoolBase* pool = phGuestPtr<atPoolBase>(phGuestPtr<const uint32_t>(m_pPools)[i]);
        if (pool->GetElementSize() < minSize || pool->IsEmpty()) {
            continue;
        }
        fragPage* page = static_cast<fragPage*>(pool->Allocate());

        FillNewMemory(reinterpret_cast<uint8_t*>(page), pool->GetElementSize());
        new (&page->m_links) fragListLinks;
        page->m_pFree = phGuestAddress(page + 1);
        page->m_pPool = phGuestAddress(pool);
        page->m_pEnd = phGuestAddress(page) + pool->GetElementSize();
        return page;
    }
    return nullptr;
}

/** fragHeapAllocator::Allocate @ 0x8212B0E0 | size: 0x160 */
uint32_t fragHeapAllocator::Allocate(uint32_t size, uint32_t alignment) {
    for (fragPage* page = phGuestPtr<fragPage>(Pages()->m_pLast); page != nullptr;
         page = phGuestPtr<fragPage>(page->m_links.m_pPrevious)) {
        const uint32_t block = page->Align(size, alignment);
        if (block < page->m_pEnd && page->m_pEnd - block >= size) {
            page->m_pFree = block + size;
            return block;
        }
    }
    // The size of the page's own header is not taken into account.
    fragPage* page = Manager()->m_pPageHeap->AllocatePage(size + alignment);
    Pages()->InsertAfterLast(page);
    const uint32_t block = page->Align(size, alignment);
    page->m_pFree = block + size;
    return block;
}

/** fragHeapAllocator::Free @ 0x8212B078 | size: 0x0C */
void fragHeapAllocator::Free(uint32_t /*block*/) {
    rage_DebugLog("Cannot free from fragment heap!");
}

/** fragHeapAllocator::Owns @ 0x8212B240 | size: 0x60 */
bool fragHeapAllocator::Owns(uint32_t address) const {
    for (const fragPage* page = phGuestPtr<const fragPage>(Pages()->m_pLast); page != nullptr;
         page = phGuestPtr<const fragPage>(page->m_links.m_pPrevious)) {
        if (address >= phGuestAddress(page + 1) && address < page->m_pEnd) {
            return true;
        }
    }
    return false;
}

}  // namespace rage
