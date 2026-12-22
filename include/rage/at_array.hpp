/**
 * at_array.hpp — growing array with 16-bit sizes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/** The original is 8 bytes: data +0x00, count +0x04, capacity +0x06. */
template <class T> class atArray {
public:
    atArray() = default;
    explicit atArray(uint16_t capacity)
        : m_data(capacity != 0 ? new T[capacity] : nullptr), m_capacity(capacity) {}
    atArray(const atArray&) = delete;
    ~atArray() {
        if (m_capacity != 0) {
            delete[] m_data;
        }
    }

    /** The copy has no spare capacity. */
    atArray& operator=(const atArray& other) {
        if (this != &other) {
            if (m_capacity != 0) {
                delete[] m_data;
            }
            m_count = m_capacity = other.m_count;
            m_data = m_count != 0 ? new T[m_count] : nullptr;
            for (int i = 0; i < m_count; ++i) {
                m_data[i] = other.m_data[i];
            }
        }
        return *this;
    }

    /** Adds an element, which the caller fills. A full array grows by `growBy`. */
    T& Append(uint16_t growBy) {
        if (m_count == m_capacity) {
            m_capacity = static_cast<uint16_t>(m_capacity + growBy);
            T* const data = new T[m_capacity];
            for (int i = 0; i < m_count; ++i) {
                data[i] = m_data[i];
            }
            delete[] m_data;
            m_data = data;
        }
        return m_data[m_count++];
    }

    /** Adds an element to an array that is not full, which is not checked. */
    void Add(const T& value) { m_data[m_count++] = value; }

    /** Sets the number of elements of an empty array. Memory is only allocated if there is none yet. */
    void Resize(uint16_t count) {
        if (m_capacity == 0) {
            m_capacity = count;
            m_data = count != 0 ? new T[count] : nullptr;
        }
        m_count = count;
    }

    /** Allocates memory for an empty array that has none. */
    void Reserve(uint16_t capacity) {
        m_data = capacity != 0 ? new T[capacity] : nullptr;
        m_capacity = capacity;
    }

    /** Forgets the elements and frees the memory. */
    void Reset() {
        delete[] m_data;
        m_data = nullptr;
        m_count = 0;
        m_capacity = 0;
    }

    /** Forgets the elements and keeps the memory. */
    void Clear() { m_count = 0; }

    int GetCount() const { return m_count; }
    int GetCapacity() const { return m_capacity; }
    T& operator[](int index) { return m_data[index]; }
    const T& operator[](int index) const { return m_data[index]; }

private:
    T* m_data = nullptr;
    uint16_t m_count = 0;
    uint16_t m_capacity = 0;
};
