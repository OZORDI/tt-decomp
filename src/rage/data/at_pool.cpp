/**
 * at_pool.cpp — fixed number of equal-sized elements with a free list
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/at_pool.hpp"

#include <new>

namespace rage {

/** atPoolBase::atPoolBase @ 0x82122C60 | size: 0x90 */
atPoolBase::atPoolBase(uint32_t elementSize, uint16_t capacity)
    : m_pMemory(nullptr),
      m_capacity(capacity),
      m_freeCount(0),
      m_elementSize(elementSize),
      m_pFirstFree(nullptr),
      m_bOwnsMemory(0) {
    m_pMemory = static_cast<uint8_t*>(::operator new(capacity * elementSize));
    m_bOwnsMemory = 1;
    Reset();
}

/** atPoolBase::Reset @ 0x82122CF0 | size: 0x68 */
void atPoolBase::Reset() {
    FreeElement* element = reinterpret_cast<FreeElement*>(m_pMemory);
    m_freeCount = m_capacity;
    m_pFirstFree = element;
    for (uint16_t remaining = m_capacity - 1; remaining != 0; --remaining) {
        element->m_pNext = reinterpret_cast<FreeElement*>(reinterpret_cast<uint8_t*>(element) + m_elementSize);
        element = element->m_pNext;
    }
    element->m_pNext = nullptr;
}

/** atPoolBase::~atPoolBase @ 0x82122C00 | size: 0x60 */
atPoolBase::~atPoolBase() {
    if (m_bOwnsMemory) {
        ::operator delete(m_pMemory);
    }
    m_pMemory = nullptr;
    m_capacity = 0;
    m_freeCount = 0;
    m_pFirstFree = nullptr;
    m_bOwnsMemory = 0;
}

/** atLargePool::~atLargePool @ 0x82125D60 (was rage_5D60) | size: 0x60 */
atLargePool::~atLargePool() {
    if (m_bOwnsMemory) {
        ::operator delete(m_pMemory);
    }
    m_pMemory = nullptr;
    m_capacity = 0;
    m_freeCount = 0;
    m_pFirstFree = nullptr;
    m_bOwnsMemory = 0;
}

}  // namespace rage
