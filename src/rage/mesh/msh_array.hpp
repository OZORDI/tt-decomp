/**
 * msh_array.hpp — the array of the mesh classes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The original has one copy of each function for every element type that needs it. The addresses of the copies:
 *
 *   element                 CopyFrom    operator=   Init        Reallocate  Append      TakeOver
 *   int32_t                             0x8212DC18  0x82133EB8  0x821322B0  0x8212D078
 *   uint16_t                            0x8212FE60              0x8212F5C0
 *   mshPrimitive            0x8212D490              0x8212F3F0  0x8212D360              0x82131E18
 *   mshUnk10                0x8212D5A8
 *   mshChannel              0x8212D778              0x82131EA0  0x821321A8
 *   grcMeshVertex           0x8212D870              0x82131F78  0x82132038  0x82132150
 *   mshMaterial                                     0x8212D1D8  0x8212D948
 *   mshVector3                                      0x8212D2E8  0x8212DA88
 *   grcVector4                                                  0x8212F9D8
 *   grcVector2                                                  0x8212FAC8
 *   mshOldSkinnedPosition                                       0x8212F7C8
 *   mshOldTangents                                              0x8212F8E0
 *   mshOldVertex                                                0x8212FBB0
 *   mshOldPrimitive         0x8212FF30              0x8212F3F0  0x8212F698
 *   mshOldMaterial                                  0x8212F4D8  0x8212FCB0
 *
 * mshArray<mshMaterial>(int) is 0x8212D0D0. The others are expanded where they are used.
 */
#pragma once

#include <cstdint>

/** Array with 32-bit counts. Owns the elements unless the capacity is 0. */
template <class T>
struct mshArray {
    enum { kGrowth = 256 };

    T*      m_pElements = nullptr;    // +0x00
    int32_t m_count = 0;              // +0x04
    int32_t m_capacity = 0;           // +0x08

    mshArray() = default;
    explicit mshArray(int capacity) : m_pElements(new T[capacity]), m_capacity(capacity) {}

    mshArray(const mshArray& other) { CopyFrom(other); }

    ~mshArray() {
        if (m_capacity != 0) {
            delete[] m_pElements;
        }
    }

    mshArray& operator=(const mshArray& other) {
        if (this != &other) {
            this->~mshArray();
            CopyFrom(other);
        }
        return *this;
    }

    T& operator[](int index) const { return m_pElements[index]; }

    /** Empties the array and makes room for new elements. */
    void Init(int capacity) {
        if (m_capacity != 0) {
            delete[] m_pElements;
            m_pElements = nullptr;
            m_count = 0;
        }
        m_capacity = capacity;
        if (capacity != 0) {
            m_pElements = new T[capacity];
        }
    }

    /** Changes the capacity. Elements that do not fit are lost. Returns the elements. */
    T* Reallocate(int capacity) {
        T* const pElements = capacity > 0 ? new T[capacity] : nullptr;
        const int count = capacity < m_count ? capacity : m_count;
        for (int i = 0; i < count; ++i) {
            pElements[i] = m_pElements[i];
        }
        T* const pOld = m_pElements;
        m_capacity = capacity;
        m_count = count;
        delete[] pOld;
        m_pElements = pElements;
        return pElements;
    }

    /** A new element at the end. */
    T& Append() { return AppendGrowing(kGrowth); }

    /** The same with another number of elements that are added to the capacity. Always expanded inline. */
    T& AppendGrowing(int growth) {
        if (m_count == m_capacity) {
            Reallocate(m_capacity + growth);
        }
        return m_pElements[m_count++];
    }

    /** Replaces the elements by those of the other array, which is empty afterwards. */
    void TakeOver(mshArray& other) {
        if (this == &other) {
            return;
        }
        this->~mshArray();
        m_pElements = other.m_pElements;
        m_count = other.m_count;
        m_capacity = other.m_capacity;
        other.m_pElements = nullptr;
        other.m_capacity = 0;
        other.m_count = 0;
    }

    /** Removes an element and keeps the order of the others. */
    void Delete(int index) {
        for (int i = index; i < m_count - 1; ++i) {
            m_pElements[i] = m_pElements[i + 1];
        }
        --m_count;
    }

private:
    /** Takes copies of the elements, without spare capacity. What the array had before is not freed. */
    void CopyFrom(const mshArray& other) {
        m_count = m_capacity = other.m_count;
        m_pElements = m_capacity != 0 ? new T[m_capacity] : nullptr;
        for (int i = 0; i < m_count; ++i) {
            m_pElements[i] = other.m_pElements[i];
        }
    }
};
