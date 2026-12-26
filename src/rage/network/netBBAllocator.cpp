/**
 * netBBAllocator.cpp — heap for the buffers of network messages
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/netBBAllocator.hpp"
#include "rage/rage_allocator.h"

extern "C" void sysMemSimpleAllocator_Constructor(void* heap, std::uint32_t heapSize,
                                                  std::uint32_t reservedOption);   // @ 0x82186CA8

namespace rage {

/** netBBAllocator::~netBBAllocator @ 0x82239070 | size: 0x8C */
netBBAllocator::~netBBAllocator() {
    if (m_pHeap != nullptr) {
        constexpr std::uint32_t kFreeObject = 1;
        m_pHeap->vtable->Destroy(m_pHeap, kFreeObject);
        m_pHeap = nullptr;
    }
}

/** netBBAllocator::CanAllocate @ 0x82238FF0 | size: 0x4C */
bool netBBAllocator::CanAllocate(std::uint32_t sizeBytes) const {
    return m_pHeap->vtable->GetMemoryAvailable(m_pHeap) >= sizeBytes;
}

/** netBBAllocator::Allocate @ 0x82239040 | size: 0x18 */
void* netBBAllocator::Allocate(std::uint32_t sizeBytes) {
    return m_pHeap->vtable->Allocate(m_pHeap, sizeBytes, 0);
}

/** netBBAllocator::Free @ 0x82239058 | size: 0x14 */
void netBBAllocator::Free(void* memory) {
    m_pHeap->vtable->Free(m_pHeap, memory);
}

void netBBAllocator::CreateHeap(std::uint32_t heapSize) {
    constexpr std::uint32_t kHeapObjectSize = 0xC4;
    void* heap = rage_Alloc(kHeapObjectSize);
    if (heap != nullptr) {
        sysMemSimpleAllocator_Constructor(heap, heapSize, 0);
    }
    m_pHeap = rage_GetOwnHeap(heap);
}

} // namespace rage
