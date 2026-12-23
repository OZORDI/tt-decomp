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

/** The same with 32-bit sizes. Its name is made up. */
class atLargePool {
public:
    /** Frees the memory if the pool owns it. @ 0x82125D60 */
    ~atLargePool();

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

    void* m_pMemory;                // +0x00
    int32_t m_capacity;             // +0x04
    int32_t m_freeCount;            // +0x08
    int32_t m_elementSize;          // +0x0C
    FreeElement* m_pFirstFree;      // +0x10
    uint8_t m_bOwnsMemory : 1;      // +0x14
    uint8_t m_unk14 : 7;
};

/** Pool of N elements whose memory is a part of it. The original uses atLargePool for these, too. */
template <class T, int N> class atInlinePool {
public:
    atInlinePool() {
        for (int i = 0; i < N; ++i) {
            FreeElement* const element = GetElement(i);
            element->m_pNext = i + 1 < N ? GetElement(i + 1) : nullptr;
        }
        m_pFirstFree = GetElement(0);
    }
    atInlinePool(const atInlinePool&) = delete;
    atInlinePool& operator=(const atInlinePool&) = delete;

    /** Memory for an element, null when none is left. */
    void* Allocate() {
        if (m_freeCount == 0) {
            return nullptr;
        }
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

    FreeElement* GetElement(int index) { return reinterpret_cast<FreeElement*>(m_storage + index * sizeof(T)); }

    alignas(T) std::byte m_storage[N * sizeof(T)];   // +0x00, the offsets below follow it
    void* m_pMemory = m_storage;             // +0x00
    int32_t m_capacity = N;                  // +0x04
    int32_t m_freeCount = N;                 // +0x08
    int32_t m_elementSize = sizeof(T);       // +0x0C
    FreeElement* m_pFirstFree;               // +0x10
    uint8_t m_ownsMemory : 1 = 0;            // +0x14
};

/**
 * Pool of elements whose memory is allocated. The members are those of atInlinePool; the original does not
 * look whether there is a free element.
 */
template <class T> class atHeapPool {
public:
    explicit atHeapPool(int capacity)   // @ 0x82237B40 for 32 talkers of rlVoice
        : m_pMemory(::operator new(capacity * sizeof(T))), m_capacity(capacity), m_freeCount(capacity),
          m_pFirstFree(static_cast<FreeElement*>(m_pMemory)), m_ownsMemory(1) {
        FreeElement* element = m_pFirstFree;
        for (int i = capacity - 1; i != 0; --i) {
            FreeElement* const next =
                reinterpret_cast<FreeElement*>(reinterpret_cast<uint8_t*>(element) + m_elementSize);
            element->m_pNext = next;
            element = next;
        }
        element->m_pNext = nullptr;
    }
    ~atHeapPool() {                     // @ 0x82125D60
        if (m_ownsMemory) {
            ::operator delete(m_pMemory);
        }
        m_pMemory = nullptr;
        m_capacity = 0;
        m_freeCount = 0;
        m_pFirstFree = nullptr;
        m_ownsMemory = 0;
    }
    atHeapPool(const atHeapPool&) = delete;
    atHeapPool& operator=(const atHeapPool&) = delete;

    bool IsEmpty() const { return m_pFirstFree == nullptr; }

    /** Memory for an element. */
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

    void* m_pMemory;                         // +0x00
    int32_t m_capacity;                      // +0x04
    int32_t m_freeCount;                     // +0x08
    int32_t m_elementSize = sizeof(T);       // +0x0C
    FreeElement* m_pFirstFree;               // +0x10
    uint8_t m_ownsMemory : 1;                // +0x14
};

}  // namespace rage
