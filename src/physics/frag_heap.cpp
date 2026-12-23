/**
 * frag_heap.cpp — memory of the entries of rage::fragCache.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "frag_heap.hpp"

#include "ph_heap.hpp"
#include "rage/at_pool.hpp"

#include <new>

extern void* g_creatureManager;  // @ 0x826063B8  the manager of breakable objects

extern "C" void FillNewMemory(uint8_t* memory, uint32_t size);  // @ 0x821862A0
void snListNode_Init(void* pointer);  // @ 0x82121B00  relocates a pointer of a resource, else sets it to null
extern "C" void nop_8240E6D0(const char* format, ...);  // @ 0x8240E6D0  prints in debug builds

extern "C" uint32_t g_fragHeapEntry = 0;                           // @ 0x825EB2E8
extern "C" rage::fragHeapAllocator g_fragHeapAllocator = {0x82033324};  // @ 0x825CA2B4

namespace rage {

namespace {

const uint32_t kManagerPageHeap = 0x2F4;  // fragPageHeap*, in the manager of breakable objects

/** An entry starts with its pages. */
fragList<fragPage>* Pages() {
    return phGuestPtr<fragList<fragPage>>(g_fragHeapEntry);
}

}  // namespace

/** fragPageHeap::AddPool @ 0x8212AD70 (was cmOperatorCtor_AD70_w) | size: 0xE8 */
void fragPageHeap::AddPool(uint32_t /*pageSize*/, uint32_t /*pageCount*/) {
    uint32_t* pools = phGuestPtr<uint32_t>(m_pPools);
    int index = 0;
    while (index < m_count && phGuestPtr<const fragPagePool>(pools[index])->m_pageSize < kPageSize) {
        index++;
    }
    void* pool = phGuestPtr(phHeap_Allocate(sizeof(fragPagePool)));
    if (pool != nullptr) {
        new (pool) atPoolBase(kPageSize, kPageCount);
    }
    pools = phGuestPtr<uint32_t>(m_pPools);
    for (int i = m_count; i > index; i--) {
        pools[i] = pools[i - 1];
    }
    m_count++;
    pools[index] = AddressOf(pool);
}

/** fragPageHeap::AllocatePage @ 0x8212AE58 (was SinglesNetworkClient_AE58_w) | size: 0xF0 */
fragPage* fragPageHeap::AllocatePage(uint32_t minSize) {
    for (int i = 0; i < m_count; i++) {
        fragPagePool* pool = phGuestPtr<fragPagePool>(phGuestPtr<const uint32_t>(m_pPools)[i]);
        if (pool->m_pageSize < minSize || pool->m_pFirstFree == 0) {
            continue;
        }
        fragPage* page = phGuestPtr<fragPage>(pool->m_pFirstFree);
        pool->m_freeCount--;
        pool->m_pFirstFree = page->m_pFree;

        FillNewMemory(reinterpret_cast<uint8_t*>(page), pool->m_pageSize);
        snListNode_Init(&page->m_links.m_pNext);
        snListNode_Init(&page->m_links.m_pPrevious);
        page->m_links.m_pPrevious = 0;
        page->m_links.m_pNext = 0;
        page->m_pFree = AddressOf(page + 1);
        page->m_pPool = AddressOf(pool);
        page->m_pEnd = AddressOf(page) + pool->m_pageSize;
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
    fragPageHeap* heap = static_cast<fragPageHeap*>(PointerAt(g_creatureManager, kManagerPageHeap));
    fragPage* page = heap->AllocatePage(size + alignment);
    Pages()->InsertAfterLast(page);
    const uint32_t block = page->Align(size, alignment);
    page->m_pFree = block + size;
    return block;
}

/** fragHeapAllocator::Free @ 0x8212B078 | size: 0x0C */
void fragHeapAllocator::Free(uint32_t /*block*/) {
    nop_8240E6D0("Cannot free from fragment heap!");
}

/** fragHeapAllocator::Owns @ 0x8212B240 | size: 0x60 */
bool fragHeapAllocator::Owns(uint32_t address) const {
    for (const fragPage* page = phGuestPtr<const fragPage>(Pages()->m_pLast); page != nullptr;
         page = phGuestPtr<const fragPage>(page->m_links.m_pPrevious)) {
        if (address >= AddressOf(page + 1) && address < page->m_pEnd) {
            return true;
        }
    }
    return false;
}

}  // namespace rage
