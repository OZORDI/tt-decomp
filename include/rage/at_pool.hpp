/**
 * at_pool.hpp — fixed number of equal-sized elements with a free list
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A free element holds the pointer to the next free one in its first word.
 */
#pragma once

#include <cstdint>

namespace rage {

class atPoolBase {
public:
    /** Allocates the memory and puts every element on the free list. @ 0x82122C60 */
    atPoolBase(uint32_t elementSize, uint16_t capacity);

    /** Puts every element on the free list again. @ 0x82122CF0 */
    void Reset();

    /** Frees the memory if the pool owns it. @ 0x82122C00 */
    ~atPoolBase();

    bool HasFree() const { return m_freeCount != 0; }

    /** Takes an element, or null when none is left. The free count drops in both cases. */
    void* Allocate() {
        FreeElement* const element = m_pFirstFree;
        --m_freeCount;
        m_pFirstFree = element->m_pNext;
        return element;
    }

    void Free(void* memory) {
        FreeElement* const element = static_cast<FreeElement*>(memory);
        element->m_pNext = m_pFirstFree;
        m_pFirstFree = element;
        ++m_freeCount;
    }

private:
    struct FreeElement {
        FreeElement* m_pNext;
    };

    uint8_t* m_pMemory;             // +0x00
    uint16_t m_capacity;            // +0x04
    uint16_t m_freeCount;           // +0x06
    uint32_t m_elementSize;         // +0x08
    FreeElement* m_pFirstFree;      // +0x0C
    uint8_t m_bOwnsMemory : 1;      // +0x10
    uint8_t m_unk10 : 7;
};

}  // namespace rage
