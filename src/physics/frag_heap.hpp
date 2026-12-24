/**
 * frag_heap.hpp — memory of the entries of rage::fragCache: pages that an entry
 * fills from the start and gives back all at once.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The image names fragHeapAllocator; the other names here are inferred.
 */
#pragma once

#include "ph_field_access.hpp"
#include "ph_bound_layout.hpp"
#include "rage/data/resource_map.hpp"

namespace rage {

/** A list that is linked in both directions. Entry has GetLinks(). */
template <class Entry> struct fragList {
    uint32_t m_pLast;   // +0x00
    uint32_t m_pFirst;  // +0x04
    uint32_t m_count;   // +0x08

    void InsertAfterLast(Entry* entry);
    void InsertBeforeFirst(Entry* entry);
    /** Returns the entry that came before. */
    Entry* Remove(Entry* entry);
};

struct fragListLinks {
    /** Also for an entry in a resource, where they are placed first. */
    fragListLinks() {
        FixupResourcePointer(&m_pNext);
        FixupResourcePointer(&m_pPrevious);
        m_pPrevious = 0;
        m_pNext = 0;
    }

    uint32_t m_pNext;      // +0x00
    uint32_t m_pPrevious;  // +0x04
};

template <class Entry> void fragList<Entry>::InsertAfterLast(Entry* entry) {
    fragListLinks* links = entry->GetLinks();
    if (m_pLast != 0) {
        const uint32_t last = m_pLast;
        fragListLinks* lastLinks = phGuestPtr<Entry>(last)->GetLinks();
        links->m_pNext = lastLinks->m_pNext;
        if (links->m_pNext != 0) {
            phGuestPtr<Entry>(links->m_pNext)->GetLinks()->m_pPrevious = AddressOf(entry);
        } else {
            m_pLast = AddressOf(entry);
        }
        lastLinks->m_pNext = AddressOf(entry);
        links->m_pPrevious = last;
    } else {
        m_pLast = AddressOf(entry);
        m_pFirst = AddressOf(entry);
        links->m_pPrevious = 0;
        links->m_pNext = 0;
    }
    m_count++;
}

template <class Entry> void fragList<Entry>::InsertBeforeFirst(Entry* entry) {
    fragListLinks* links = entry->GetLinks();
    if (m_pLast != 0) {
        const uint32_t first = m_pFirst;
        fragListLinks* firstLinks = phGuestPtr<Entry>(first)->GetLinks();
        links->m_pPrevious = firstLinks->m_pPrevious;
        if (links->m_pPrevious != 0) {
            phGuestPtr<Entry>(links->m_pPrevious)->GetLinks()->m_pNext = AddressOf(entry);
        } else {
            m_pFirst = AddressOf(entry);
        }
        firstLinks->m_pPrevious = AddressOf(entry);
        links->m_pNext = first;
    } else {
        m_pLast = AddressOf(entry);
        m_pFirst = AddressOf(entry);
        links->m_pPrevious = 0;
        links->m_pNext = 0;
    }
    m_count++;
}

/** For the entries of the cache @ 0x82126858 | size: 0x84; inline for nodes */
template <class Entry> Entry* fragList<Entry>::Remove(Entry* entry) {
    fragListLinks* links = entry->GetLinks();
    const uint32_t previous = links->m_pPrevious;
    const uint32_t next = links->m_pNext;
    if (next != 0) {
        phGuestPtr<Entry>(next)->GetLinks()->m_pPrevious = previous;
    } else {
        m_pLast = previous;
    }
    if (previous != 0) {
        phGuestPtr<Entry>(previous)->GetLinks()->m_pNext = next;
    } else {
        m_pFirst = next;
    }
    links->m_pPrevious = 0;
    links->m_pNext = 0;
    m_count--;
    return phGuestPtr<Entry>(previous);
}


/** rage::atPoolBase with 32-bit pointers; see rage/at_pool.hpp. */
struct fragPagePool {
    uint32_t m_pMemory;     // +0x00
    uint16_t m_capacity;    // +0x04
    uint16_t m_freeCount;   // +0x06
    uint32_t m_pageSize;    // +0x08
    uint32_t m_pFirstFree;  // +0x0C  fragPage
    uint8_t  m_ownsMemory;  // +0x10
};
static_assert(sizeof(fragPagePool) == 0x14, "fragPagePool");

/** Start of a page; its memory follows. */
struct fragPage {
    uint32_t      m_pFree;  // +0x00  unused memory; the next page while this one is in the pool
    uint32_t      m_pEnd;   // +0x04
    uint32_t      m_pPool;  // +0x08  fragPagePool
    fragListLinks m_links;  // +0x0C

    fragListLinks* GetLinks() { return &m_links; }

    /** Where a block of this size would start; the page may be too small for it. */
    uint32_t Align(uint32_t size, uint32_t alignment) const {
        const uint32_t mask = size <= 4 ? 3 : size <= 8 ? 7 : alignment - 1;
        return (m_pFree + mask) & ~mask;
    }
};
static_assert(sizeof(fragPage) == 0x14, "fragPage");

/** Pools with pages of several sizes, the smallest first. */
struct fragPageHeap {
    static constexpr uint32_t kPageSize = 0x1C000;
    static constexpr uint32_t kPageCount = 64;

    uint32_t m_pPools;    // +0x00  fragPagePool**
    uint16_t m_count;     // +0x04
    uint16_t m_capacity;  // +0x06

    /** @ 0x8212AD70. The original gets the page size and count, but uses constants. */
    void AddPool(uint32_t pageSize, uint32_t pageCount);

    /** An empty page of the first pool that has one with this size, or null. @ 0x8212AE58 */
    fragPage* AllocatePage(uint32_t minSize);
};

/**
 * rage::fragHeapAllocator [vtable @ 0x82033324], the thread's heap while an
 * entry gets its parts. Takes the memory from pages of that entry.
 */
struct fragHeapAllocator {
    uint32_t m_pVtable;  // +0x00

    uint32_t Allocate(uint32_t size, uint32_t alignment);  // [1]  @ 0x8212B0E0
    void     Free(uint32_t block);                         // [2]  @ 0x8212B078
    bool     Owns(uint32_t address) const;                 // [20] @ 0x8212B240
};

}  // namespace rage

extern "C" rage::fragHeapAllocator g_fragHeapAllocator;  // @ 0x825CA2B4
extern "C" uint32_t g_fragHeapEntry;                     // @ 0x825EB2E8  fragCacheEntry that memory is for
