/**
 * rage_cm_name_table.hpp — things that the camera machines find by name
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdlib>

#include "rage/at_array.hpp"

namespace rage {

/**
 * cmHashName — hash of a name, ignoring case and the difference between slash and backslash. A leading quote is
 * skipped and then the name ends at the next one. The second argument is not read; callers pass 0.
 */
uint32_t cmHashName(const char* pName, uint32_t unused);  // @ 0x82165388

/** For bsearch: a hash against an entry of a name table, which begins with its hash. @ 0x82427E28 | size: 0x28 */
inline int cmCompareHashes(const void* pKey, const void* pEntry) {
    const uint32_t key = *static_cast<const uint32_t*>(pKey);
    const uint32_t hash = *static_cast<const uint32_t*>(pEntry);
    if (hash > key) {
        return -1;
    }
    return hash < key ? 1 : 0;
}

/**
 * cmNameTable — values by name, 12 bytes. Names are kept only as case-insensitive hashes. The table has to be sorted
 * after the last Add and before the first Find. The original has a copy of the functions for each type of value, and
 * expands most of them inline.
 */
template <typename T>
class cmNameTable {
public:
    /** An empty table is sorted, but only Insert keeps it so. */
    explicit cmNameTable(bool isSorted = false) : m_isSorted(isSorted) {}

    /** @ 0x82275FC8 for int32_t, 0x82274768 for const cmReporterCtorBase* (that one takes both arguments by value) */
    void Add(const char* const& pName, const T& value) {
        const uint32_t hash = cmHashName(pName, 0);
        m_isSorted = false;
        m_entries.Append(16) = {hash, value};
    }

    /** Puts a value at its place in a sorted table, or replaces the one with this name. */
    void Insert(const char* const& pName, const T& value) {
        const uint32_t hash = cmHashName(pName, 0);
        int32_t position = 0;
        for (int32_t i = 0; i < m_entries.GetCount(); ++i) {
            if (m_entries[i].m_hash == hash) {
                m_entries[i].m_value = value;
                return;
            }
            if (m_entries[i].m_hash < hash) {
                position = i + 1;
            }
        }
        m_entries.Append(16);
        for (int32_t i = m_entries.GetCount() - 1; i > position; --i) {
            m_entries[i] = m_entries[i - 1];
        }
        m_entries[position] = {hash, value};
    }

    void Sort() {
        if (!m_isSorted) {
            std::sort(m_entries.begin(), m_entries.end(),
                      [](const Entry& a, const Entry& b) { return a.m_hash < b.m_hash; });
            m_isSorted = true;
        }
    }

    /** The value with this name, or null. */
    const T* Find(const char* pName) const {
        const uint32_t hash = cmHashName(pName, 0);
        const int32_t count = m_entries.GetCount();
        if (count <= 0) {
            return nullptr;
        }
        const void* const pFound = std::bsearch(&hash, m_entries.begin(), count, sizeof(Entry), cmCompareHashes);
        return pFound != nullptr ? &static_cast<const Entry*>(pFound)->m_value : nullptr;
    }

    int32_t GetCount() const { return m_entries.GetCount(); }
    /** In the order of the table, which has nothing to do with the names. */
    const T& GetValue(int32_t index) const { return m_entries[index].m_value; }

private:
    struct Entry {
        uint32_t m_hash;   // +0x00
        T        m_value;  // +0x04
    };

    bool           m_isSorted;          // +0x00
    atArray<Entry> m_entries;           // +0x04  its Append is 0x82261660
};

}  // namespace rage
