/**
 * xml_node_types.hpp — helpers for the classes that are read from XML
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "xml_tree.hpp"

extern "C" char* rage_strDuplicate(const char* text);       // @ 0x820C29E0
extern "C" void rage_free(void* block);                     // @ 0x820C00C0

/** An array that is allocated once for a known number of entries. */
template <typename T>
struct xmlArray {
    T*       m_pData = nullptr;     // +0x00
    uint16_t m_count = 0;           // +0x04
    uint16_t m_capacity = 0;        // +0x06

    xmlArray() = default;
    xmlArray(const xmlArray&) = delete;
    xmlArray& operator=(const xmlArray&) = delete;
    ~xmlArray() {
        if (m_capacity != 0) {
            delete[] m_pData;
        }
    }

    /** For pointers this is @ 0x820C8E30, which is often expanded inline. The count stays as it is. */
    void Allocate(uint32_t capacity) {
        m_pData = capacity != 0 ? new T[capacity] : nullptr;
        m_capacity = static_cast<uint16_t>(capacity);
    }
    /** The entries are allocated only once. @ 0x8240A250 for 32-bit entries */
    void SetCount(uint32_t count) {
        if (m_capacity == 0) {
            Allocate(count);
        }
        m_count = static_cast<uint16_t>(count);
    }
    void Clear() {
        delete[] m_pData;
        m_pData = nullptr;
        m_count = 0;
        m_capacity = 0;
    }
    void Append(const T& value) { m_pData[m_count++] = value; }
    T& operator[](int index) { return m_pData[index]; }
    const T& operator[](int index) const { return m_pData[index]; }
};
