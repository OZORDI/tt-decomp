/**
 * at_array.hpp — growing array with 16-bit sizes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>
#include <new>

#include "platform/platform.h"

#if !TT_PLATFORM_XBOX360
#include <type_traits>

bool hostResource_Contains(const void* pointer);    // rage/resource_memory.hpp
#endif

/** Calls the default constructor over an element that was loaded, for types like those in rage/resource_pointer.hpp. */
template <class T> void PlaceElement(T& element) {
    new (&element) T;
}

/**
 * The original is 8 bytes: data +0x00, count +0x04, capacity +0x06. The constructor for resources that also places the
 * elements is at 0x8225CB68 for grbBlendShape and at 0x8225DA88 for the models of a level of detail.
 */
template <class T> class atArray {
public:
    atArray() : m_data(nullptr), m_count(0), m_capacity(0) {}
    explicit atArray(uint32_t capacity)
        : m_data(capacity != 0 ? new T[capacity] : nullptr), m_count(0), m_capacity(static_cast<uint16_t>(capacity)) {}
    atArray(uint32_t count, uint32_t capacity) : atArray(capacity) { m_count = static_cast<uint16_t>(count); }
    /** For an array in a loaded resource: only moves the pointer. A number is always a capacity. */
    template <class ResourceMap,
              class = decltype(static_cast<const ResourceMap*>(nullptr)->Fixup(*static_cast<T**>(nullptr)))>
    explicit atArray(const ResourceMap& map) {
        map.Fixup(m_data);
    }
    /** Also places the elements. The original passes true and does not use it. */
    template <class ResourceMap> atArray(const ResourceMap& map, bool /*placesElements*/) : atArray(map) {
        for (int i = 0; i < m_count; ++i) {
            PlaceElement(m_data[i]);
        }
    }
    /** The copy has no spare capacity. */
    atArray(const atArray& other) : atArray(other.m_count) {
        for (; m_count < other.m_count; ++m_count) {
            m_data[m_count] = other.m_data[m_count];
        }
    }
    ~atArray() {
        if (m_capacity != 0) {
            DeleteData(m_capacity);
        }
    }

    /** The copy has no spare capacity. */
    atArray& operator=(const atArray& other) {
        if (this != &other) {
            if (m_capacity != 0) {
                DeleteData(m_capacity);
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
            DeleteData(m_count);
            m_data = data;
        }
        return m_data[m_count++];
    }

    /** Adds an element, which the caller fills. There must be room for it. */
    T& Append() { return m_data[m_count++]; }

    /**
     * Gets memory for an array without any. As in Resize and the constructor, the memory is for all 32 bits of the
     * number and the array keeps the lower 16. The signedness is not visible in the original.
     */
    void Create(uint32_t capacity) {
        m_data = capacity != 0 ? new T[capacity] : nullptr;
        m_capacity = static_cast<uint16_t>(capacity);
    }

    /** Sets the number of elements. An array without memory gets it, another one must have room. */
    void Resize(uint32_t count) {
        if (m_capacity == 0) {
            Create(count);
        }
        m_count = static_cast<uint16_t>(count);
    }

    void Swap(atArray& other) {
        T* const data = m_data;
        const uint16_t count = m_count;
        const uint16_t capacity = m_capacity;
        m_data = other.m_data;
        m_count = other.m_count;
        m_capacity = other.m_capacity;
        other.m_data = data;
        other.m_count = count;
        other.m_capacity = capacity;
    }

    /** Frees the memory. */
    void Reset() {
        DeleteData(m_capacity);
        m_data = nullptr;
        m_count = m_capacity = 0;
    }

    /** Forgets the elements and keeps the memory. */
    void Clear() { m_count = 0; }

    int GetCount() const { return m_count; }
    int GetCapacity() const { return m_capacity; }
    T& operator[](int index) { return m_data[index]; }
    const T& operator[](int index) const { return m_data[index]; }
    T* begin() { return m_data; }
    T* end() { return m_data + m_count; }
    const T* begin() const { return m_data; }
    const T* end() const { return m_data + m_count; }

private:
    /** @param count The number of elements that the memory was made for. Only the host uses it. */
    void DeleteData([[maybe_unused]] int count) {
#if !TT_PLATFORM_XBOX360
        // delete[] reads the number in front of the elements. The files of the host do not have it at that place.
        if constexpr (!std::is_trivially_destructible_v<T>) {
            if (hostResource_Contains(m_data)) {
                while (count > 0) {
                    m_data[--count].~T();
                }
                return;
            }
        }
#endif
        delete[] m_data;
    }

    T* m_data;
    uint16_t m_count;
    uint16_t m_capacity;
};

/** atArray<T*>::Append for an array of pointers whose type the caller does not know. Gives the new element. @ 0x822665C0 */
extern "C" void* atPtrArray_Append(void* array, int growBy);
