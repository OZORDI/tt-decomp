/**
 * at_pool.hpp — fixed number of equal-sized elements with a free list
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A free element holds the pointer to the next free one in its first word.
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <new>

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
    bool IsEmpty() const { return m_pFirstFree == nullptr; }   // the same, tested in another way
    uint32_t GetElementSize() const { return m_elementSize; }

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
};

/** The same with 32-bit sizes. Its name is made up. */
class atLargePool {
public:
    /** An empty pool, Init gives it its memory. */
    explicit atLargePool(uint32_t elementSize) : m_elementSize(elementSize) {}

    /** Allocates the memory and puts every element on the free list. @ 0x82237B40 for the talkers of rlVoice */
    atLargePool(uint32_t elementSize, uint32_t capacity) : m_elementSize(elementSize) {
        m_pMemory = ::operator new(capacity * elementSize);
        m_bOwnsMemory = 1;
        m_capacity = capacity;
        FreeAll();
    }

    atLargePool(const atLargePool&) = delete;
    atLargePool& operator=(const atLargePool&) = delete;
    ~atLargePool() { Shutdown(); }

    /** Uses memory that belongs to somebody else. */
    void Init(void* memory, uint32_t size) {
        Shutdown();
        m_pMemory = memory;
        m_capacity = size / m_elementSize;
        FreeAll();
    }

    /** Frees the memory if the pool owns it. @ 0x82125D60 */
    void Shutdown();

    bool IsEmpty() const { return m_pFirstFree == nullptr; }

    /** Takes an element. The pool must not be empty. */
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

    /** Puts every element on the free list. */
    void FreeAll() {
        FreeElement* element = static_cast<FreeElement*>(m_pMemory);
        m_pFirstFree = element;
        m_freeCount = m_capacity;
        for (uint32_t i = m_capacity - 1; i != 0; --i) {
            FreeElement* const next =
                reinterpret_cast<FreeElement*>(reinterpret_cast<uint8_t*>(element) + m_elementSize);
            element->m_pNext = next;
            element = next;
        }
        element->m_pNext = nullptr;
    }

    void* m_pMemory = nullptr;              // +0x00
    uint32_t m_capacity = 0;                // +0x04
    uint32_t m_freeCount = 0;               // +0x08
    uint32_t m_elementSize;                 // +0x0C
    FreeElement* m_pFirstFree = nullptr;    // +0x10
    uint8_t m_bOwnsMemory : 1 = 0;          // +0x14
};

/** Pool of N elements whose memory is a part of it. */
template <class T, int N> class atInlinePool {
public:
    atInlinePool() : m_pool(sizeof(T)) { m_pool.Init(m_storage, sizeof(m_storage)); }

    /** Memory for an element, null when none is left. */
    void* Allocate() { return m_pool.IsEmpty() ? nullptr : m_pool.Allocate(); }
    void Free(void* memory) { m_pool.Free(memory); }

private:
    alignas(T) std::byte m_storage[N * sizeof(T)];   // +0x00
    atLargePool m_pool;                              // behind the elements
};

/** Pool of elements whose memory is allocated. */
template <class T> class atHeapPool : public atLargePool {
public:
    explicit atHeapPool(uint32_t capacity) : atLargePool(sizeof(T), capacity) {}
};

}  // namespace rage
