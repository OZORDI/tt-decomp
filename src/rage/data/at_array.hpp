/**
 * at_array.hpp - rage::atArray, an array with 16-bit counts
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/data/resource_map.hpp"

#include <cstddef>
#include <cstdint>

namespace rage {

/** An array that owns its elements when its capacity is not 0. The compiler made one copy of each function per type. */
template <class T>
struct atArray {
    T*       m_elements = nullptr;  // +0x00
    uint16_t m_count = 0;           // +0x04
    uint16_t m_capacity = 0;        // +0x06

    atArray() = default;
    atArray(const atArray& other) : m_count(other.m_count), m_capacity(other.m_count) {
        m_elements = m_count != 0 ? new T[m_count] : nullptr;
        for (uint16_t i = 0; i < m_count; ++i) {
            m_elements[i] = other.m_elements[i];
        }
    }
    /** For an object that was loaded as a resource. The counts keep the values that were loaded. */
    explicit atArray(const ResourceMap& map) : m_elements(m_elements), m_count(m_count), m_capacity(m_capacity) {
        Relocate(m_elements, map);
    }
    atArray& operator=(const atArray&) = delete;
    ~atArray() {
        if (m_capacity != 0) {
            delete[] m_elements;
        }
    }

    /** Sets the count. Memory is allocated only if there is none yet. The copy for pointers is @ 0x8240A250. */
    void Create(int count) {
        if (m_capacity == 0) {
            m_capacity = static_cast<uint16_t>(count);
            m_elements = count != 0 ? new T[static_cast<size_t>(count)] : nullptr;
        }
        m_count = static_cast<uint16_t>(count);
    }

    /** Allocates new memory, without a look at the old; the count stays. */
    void Reserve(int capacity) {
        m_elements = capacity != 0 ? new T[static_cast<size_t>(capacity)]() : nullptr;
        m_capacity = static_cast<uint16_t>(capacity);
    }

    /**
     * Adds an element, which the caller fills. A full array first grows by growBy. The copy for pointers is
     * @ 0x822665C0; that for the owning pointers of animations, 0x8224A5A8, also clears the unused elements.
     */
    T& Append(int growBy = 16) {
        if (m_count == m_capacity) {
            m_capacity = static_cast<uint16_t>(m_capacity + growBy);
            T* elements = new T[m_capacity];
            for (uint16_t i = 0; i < m_count; ++i) {
                elements[i] = m_elements[i];
            }
            delete[] m_elements;
            m_elements = elements;
        }
        return m_elements[m_count++];
    }

    /** Frees the elements, whether or not the array owns them. */
    void Clear() {
        delete[] m_elements;
        m_elements = nullptr;
        m_count = 0;
        m_capacity = 0;
    }

    /** Frees the elements if the array owns them. */
    void Free() {
        if (m_capacity != 0) {
            delete[] m_elements;
        }
        m_elements = nullptr;
        m_count = 0;
        m_capacity = 0;
    }

    /** Takes over the elements of another array, which is empty afterwards. */
    void Take(atArray& other) {
        Free();
        m_elements = other.m_elements;
        m_count = other.m_count;
        m_capacity = other.m_capacity;
        other.m_elements = nullptr;
        other.m_count = 0;
        other.m_capacity = 0;
    }

    int GetCount() const { return m_count; }
    T* begin() { return m_elements; }
    T* end() { return m_elements + m_count; }
    const T* begin() const { return m_elements; }
    const T* end() const { return m_elements + m_count; }
    T& operator[](int index) { return m_elements[index]; }
    const T& operator[](int index) const { return m_elements[index]; }
};

}  // namespace rage
