/**
 * rage_cm_value_set.cpp — cmValueSet and cmNamedValueSet.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage_cm_value_set.hpp"

#include <algorithm>

namespace rage {

// ── cmValueSet ───────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmValueSet::AddInt @ 0x82275770 | size: 0x8C */
void cmValueSet::AddInt(int32_t index, const char* /*pName*/) {
    m_aValues[index] = std::make_unique<cmValue>(CM_DIM_INT);
}

/** cmValueSet::AddFloat @ 0x82275800 | size: 0x8C */
void cmValueSet::AddFloat(int32_t index, const char* /*pName*/) {
    m_aValues[index] = std::make_unique<cmValue>(CM_DIM_FLOAT);
}

/** cmValueSet::AddBool @ 0x82275890 | size: 0x8C */
void cmValueSet::AddBool(int32_t index, const char* /*pName*/) {
    m_aValues[index] = std::make_unique<cmValue>(CM_DIM_BOOL);
}

/** cmValueSet::AddVector @ 0x82275920 | size: 0x8C */
void cmValueSet::AddVector(int32_t index, const char* /*pName*/) {
    m_aValues[index] = std::make_unique<cmValue>(CM_DIM_VECTOR);
}

/** cmValueSet::AddPointer @ 0x822759B0 | size: 0x8C */
void cmValueSet::AddPointer(int32_t index, const char* /*pName*/) {
    m_aValues[index] = std::make_unique<cmValue>(CM_DIM_POINTER);
}

// ── cmNamedValueSet ──────────────────────────────────────────────────────────────────────────────────────────────────

/** cmNamedValueSet::FindIndex @ 0x82275A50 | size: 0x8C — index of the named value, or -1. */
int32_t cmNamedValueSet::FindIndex(const char* pName) const {
    const uint32_t hash = cmHashName(pName, 0);
    const auto entry = std::lower_bound(m_aNames.begin(), m_aNames.end(), hash,
                                        [](const NameEntry& e, uint32_t h) { return e.m_hash < h; });
    return (entry != m_aNames.end() && entry->m_hash == hash) ? entry->m_index : -1;
}

/** cmNamedValueSet::AddInt @ 0x82275AE0 | size: 0x50 */
void cmNamedValueSet::AddInt(int32_t index, const char* pName) {
    if (pName) {
        AddName(pName, index);
    }
    cmValueSet::AddInt(index, pName);
}

/** cmNamedValueSet::AddFloat @ 0x82275B30 | size: 0x50 */
void cmNamedValueSet::AddFloat(int32_t index, const char* pName) {
    if (pName) {
        AddName(pName, index);
    }
    cmValueSet::AddFloat(index, pName);
}

/** cmNamedValueSet::AddBool @ 0x82275B80 | size: 0x50 */
void cmNamedValueSet::AddBool(int32_t index, const char* pName) {
    if (pName) {
        AddName(pName, index);
    }
    cmValueSet::AddBool(index, pName);
}

/** cmNamedValueSet::AddVector @ 0x82275BD0 | size: 0x50 */
void cmNamedValueSet::AddVector(int32_t index, const char* pName) {
    if (pName) {
        AddName(pName, index);
    }
    cmValueSet::AddVector(index, pName);
}

/** cmNamedValueSet::AddPointer @ 0x82275C20 | size: 0x48 — unlike the others, requires a name. */
void cmNamedValueSet::AddPointer(int32_t index, const char* pName) {
    AddName(pName, index);
    cmValueSet::AddPointer(index, pName);
}

/** cmNamedValueSet::AddName @ 0x82275FC8 | size: 0x68 */
void cmNamedValueSet::AddName(const char* pName, int32_t index) {
    m_isSorted = false;
    m_aNames.push_back({cmHashName(pName, 0), index});
}

/** cmNamedValueSet::FinishAdding @ 0x82275C68 | size: 0x5C — sorts the names for FindIndex. */
void cmNamedValueSet::FinishAdding() {
    if (!m_isSorted) {
        std::sort(m_aNames.begin(), m_aNames.end(),
                  [](const NameEntry& a, const NameEntry& b) { return a.m_hash < b.m_hash; });
        m_isSorted = true;
    }
}

/** cmHashName @ 0x82165388 | size: 0xBC */
uint32_t cmHashName(const char* pName, uint32_t seed) {
    const bool isQuoted = *pName == '"';
    if (isQuoted) {
        ++pName;
    }

    uint32_t hash = seed;
    for (; *pName != '\0' && !(isQuoted && *pName == '"'); ++pName) {
        int32_t character = static_cast<signed char>(*pName);
        if (character >= 'A' && character <= 'Z') {
            character += 'a' - 'A';
        } else if (character == '\\') {
            character = '/';
        }
        hash += static_cast<uint32_t>(character);
        hash += hash << 10;
        hash ^= hash >> 6;
    }

    hash += hash << 3;
    hash ^= hash >> 11;
    hash += hash << 15;
    return hash;
}

}  // namespace rage
