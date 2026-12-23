/**
 * at_array.hpp — growing array with 16-bit sizes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

namespace rage {

/**
 * atArray — the array of the RAGE library, 8 bytes. The addresses are those of the copy for
 * pointers; the original has a copy of each function for each size of element.
 */
template <typename T>
class atArray {
public:
    atArray() = default;
    atArray(const atArray&) = delete;
    atArray& operator=(const atArray&) = delete;
    ~atArray() {
        if (m_capacity != 0) {
            delete[] m_pElements;
        }
    }

    /** Sets the number of elements. An array that has room for any is not made larger. @ 0x8240A250 */
    void Create(int count) {
        if (m_capacity == 0) {
            m_capacity = static_cast<std::uint16_t>(count);
            m_pElements = count != 0 ? new T[count] : nullptr;
        }
        m_count = static_cast<std::uint16_t>(count);
    }

    /** Adds an element, which is not set, and makes room for `growth` more if there is none. @ 0x822665C0 */
    T& Append(int growth = 16) {
        if (m_count == m_capacity) {
            m_capacity = static_cast<std::uint16_t>(m_capacity + growth);
            T* const pElements = new T[m_capacity];
            for (int i = 0; i < m_count; ++i) {
                pElements[i] = m_pElements[i];
            }
            delete[] m_pElements;
            m_pElements = pElements;
        }
        return m_pElements[m_count++];
    }

    /** Frees the elements. */
    void Clear() {
        if (m_capacity != 0) {
            delete[] m_pElements;
        }
        m_pElements = nullptr;
        m_count = 0;
        m_capacity = 0;
    }

    /** Takes over the elements of another array, which is empty afterwards. */
    void Take(atArray& other) {
        Clear();
        m_pElements = other.m_pElements;
        m_count = other.m_count;
        m_capacity = other.m_capacity;
        other.m_pElements = nullptr;
        other.m_count = 0;
        other.m_capacity = 0;
    }

    int GetCount() const { return m_count; }
    T& operator[](int index) { return m_pElements[index]; }
    const T& operator[](int index) const { return m_pElements[index]; }
    T* begin() { return m_pElements; }
    T* end() { return m_pElements + m_count; }
    const T* begin() const { return m_pElements; }
    const T* end() const { return m_pElements + m_count; }

private:
    T*            m_pElements = nullptr;    // +0x00
    std::uint16_t m_count = 0;              // +0x04
    std::uint16_t m_capacity = 0;           // +0x06
};

} // namespace rage
