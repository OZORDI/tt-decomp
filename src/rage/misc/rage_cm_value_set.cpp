/**
 * rage_cm_value_set.cpp — cmValueSet and cmNamedValueSet.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage_cm_value_set.hpp"

#include <algorithm>

namespace rage {

// ── cmValueSet ───────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmValueSet::~cmValueSet @ 0x82275640 | size: 0x12C */
cmValueSet::~cmValueSet() {
    for (cmValue* pValue : m_values) {
        delete pValue;
    }
}

/** cmValueSet::SetCount @ 0x822754A8 | size: 0x198 */
void cmValueSet::SetCount(int32_t count) {
    if (count == m_values.GetCount() + 1) {
        m_values.Append() = nullptr;
        return;
    }
    atArray<cmValue*> values;
    values.Create(count);
    int32_t i = 0;
    for (; i < m_values.GetCount(); ++i) {
        values[i] = m_values[i];
    }
    for (; i < count; ++i) {
        values[i] = nullptr;
    }
    m_values.Take(values);
}

/** cmValueSet::AddInt @ 0x82275770 | size: 0x8C */
cmValue* cmValueSet::AddInt(int32_t index, const char* /*pName*/) {
    return m_values[index] = new cmValue(CM_DIM_INT);
}

/** cmValueSet::AddFloat @ 0x82275800 | size: 0x8C */
cmValue* cmValueSet::AddFloat(int32_t index, const char* /*pName*/) {
    return m_values[index] = new cmValue(CM_DIM_FLOAT);
}

/** cmValueSet::AddBool @ 0x82275890 | size: 0x8C */
cmValue* cmValueSet::AddBool(int32_t index, const char* /*pName*/) {
    return m_values[index] = new cmValue(CM_DIM_BOOL);
}

/** cmValueSet::AddVector @ 0x82275920 | size: 0x8C */
cmValue* cmValueSet::AddVector(int32_t index, const char* /*pName*/) {
    return m_values[index] = new cmValue(CM_DIM_VECTOR);
}

/** cmValueSet::AddPointer @ 0x822759B0 | size: 0x8C */
cmValue* cmValueSet::AddPointer(int32_t index, const char* /*pName*/) {
    return m_values[index] = new cmValue(CM_DIM_POINTER);
}

// ── cmConstants ──────────────────────────────────────────────────────────────────────────────────────────────────────

/** Makes a value that Reset leaves alone. */
static cmValue* CreateConstant(cmDimType dim) {
    cmValue* const pConstant = new cmValue(dim);
    pConstant->m_keepValue = 1;
    return pConstant;
}

/** cmConstants::AddBool @ 0x82275D38 | size: 0x84 */
cmValue* cmConstants::AddBool(bool value) {
    cmValue* const pConstant = CreateConstant(CM_DIM_BOOL);
    pConstant->m_bool = value;
    m_values.Append() = pConstant;
    return pConstant;
}

/** cmConstants::AddInt @ 0x82275DC0 | size: 0x80 */
cmValue* cmConstants::AddInt(int32_t value) {
    cmValue* const pConstant = CreateConstant(CM_DIM_INT);
    pConstant->m_int = value;
    m_values.Append() = pConstant;
    return pConstant;
}

/** cmConstants::AddFloat @ 0x82275E98 | size: 0xA4 */
cmValue* cmConstants::AddFloat(float value) {
    cmValue* const pConstant = CreateConstant(CM_DIM_FLOAT);
    pConstant->m_float = value;
    m_values.Append() = pConstant;
    return pConstant;
}

/** cmConstants::AddVector @ 0x82275F40 | size: 0x88 */
cmValue* cmConstants::AddVector(const cmVec4& value) {
    cmValue* const pConstant = CreateConstant(CM_DIM_VECTOR);
    pConstant->m_vector = value;
    m_values.Append() = pConstant;
    return pConstant;
}

/** cmConstants::GetFloat @ 0x82275E40 | size: 0x54 */
cmValue* cmConstants::GetFloat(float value) {
    for (cmValue* pConstant : m_values) {
        if (pConstant->m_dim == CM_DIM_FLOAT && pConstant->m_float == value) {
            return pConstant;
        }
    }
    return AddFloat(value);
}

// ── cmNameIndex ──────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmNameIndex::Add @ 0x82275FC8 | size: 0x68 */
void cmNameIndex::Add(const char* const& pName, const int32_t& index) {
    const uint32_t hash = cmHashName(pName, 0);
    m_isSorted = false;
    m_entries.Append() = {hash, index};
}

void cmNameIndex::Sort() {
    if (!m_isSorted) {
        std::sort(m_entries.begin(), m_entries.end(),
                  [](const Entry& a, const Entry& b) { return a.m_hash < b.m_hash; });
        m_isSorted = true;
    }
}

int32_t cmNameIndex::Find(const char* pName) const {
    const uint32_t hash = cmHashName(pName, 0);
    const auto entry = std::lower_bound(m_entries.begin(), m_entries.end(), hash,
                                        [](const Entry& e, uint32_t h) { return e.m_hash < h; });
    return (entry != m_entries.end() && entry->m_hash == hash) ? entry->m_index : -1;
}

// ── cmNamedValueSet ──────────────────────────────────────────────────────────────────────────────────────────────────

/** cmNamedValueSet::FindIndex @ 0x82275A50 | size: 0x90 */
int32_t cmNamedValueSet::FindIndex(const char* pName) const {
    return m_names.Find(pName);
}

/** cmNamedValueSet::AddInt @ 0x82275AE0 | size: 0x50 */
cmValue* cmNamedValueSet::AddInt(int32_t index, const char* pName) {
    if (pName) {
        m_names.Add(pName, index);
    }
    return cmValueSet::AddInt(index, pName);
}

/** cmNamedValueSet::AddFloat @ 0x82275B30 | size: 0x50 */
cmValue* cmNamedValueSet::AddFloat(int32_t index, const char* pName) {
    if (pName) {
        m_names.Add(pName, index);
    }
    return cmValueSet::AddFloat(index, pName);
}

/** cmNamedValueSet::AddBool @ 0x82275B80 | size: 0x50 */
cmValue* cmNamedValueSet::AddBool(int32_t index, const char* pName) {
    if (pName) {
        m_names.Add(pName, index);
    }
    return cmValueSet::AddBool(index, pName);
}

/** cmNamedValueSet::AddVector @ 0x82275BD0 | size: 0x50 */
cmValue* cmNamedValueSet::AddVector(int32_t index, const char* pName) {
    if (pName) {
        m_names.Add(pName, index);
    }
    return cmValueSet::AddVector(index, pName);
}

/** cmNamedValueSet::AddPointer @ 0x82275C20 | size: 0x48 — unlike the others, requires a name. */
cmValue* cmNamedValueSet::AddPointer(int32_t index, const char* pName) {
    m_names.Add(pName, index);
    return cmValueSet::AddPointer(index, pName);
}

/** cmNamedValueSet::FinishAdding @ 0x82275C68 | size: 0x60 */
void cmNamedValueSet::FinishAdding() {
    m_names.Sort();
}

/** cmHashName @ 0x82165388 | size: 0xBC */
uint32_t cmHashName(const char* pName, uint32_t /*unused*/) {
    const bool isQuoted = *pName == '"';
    if (isQuoted) {
        ++pName;
    }

    uint32_t hash = 0;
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
