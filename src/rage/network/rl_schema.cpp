/**
 * rl_schema.cpp — lists of values with ids
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The functions of the original treat a null schema as an empty one.
 */

#include "rage/debug_log.h"
#include "rage/network/rl_schema.hpp"

namespace rage {

/** rlSchema::AddField @ 0x82371EC0 | size: 0xA0 */
int rlSchema::AddField(uint32_t id, uint8_t type) {
    const int index = m_count;
    if (index >= kMaxFields || GetTypeSize(type) <= 0) {
        return kInvalidIndex;
    }
    const Field* position = index > 0 ? GetNextField(GetField(index - 1))
                                      : reinterpret_cast<const Field*>(m_packedFields);
    if (position == nullptr) {
        return kInvalidIndex;
    }
    Field* field = const_cast<Field*>(position);
    field->m_id = id;
    field->m_type = type;
    m_count = index + 1;
    return index;
}

/** rlSchema::IsNil @ 0x82371F78 | size: 0x60 */
bool rlSchema::IsNil(int index) const {
    if (index < 0 || index >= m_count) {
        return false;
    }
    return index >= kMaxFields || (m_setFields >> index & 1) == 0;
}

/** rlSchema::HasNilFields @ 0x82371FD8 | size: 0x58 */
bool rlSchema::HasNilFields() const {
    const uint64_t allFields = (m_count < kMaxFields ? uint64_t{1} << m_count : 0) - 1;
    return (m_setFields & allFields) != allFields;
}

/** rlSchema::FindField @ 0x82372030 | size: 0xAC */
int rlSchema::FindField(uint32_t id) const {
    // The original goes on reading at address 0 when the memory of the fields ends.
    const Field* field = reinterpret_cast<const Field*>(m_packedFields);
    for (int i = 0; i < m_count && field != nullptr; ++i) {
        if (field->m_id == id) {
            return i;
        }
        field = GetNextField(field);
    }
    return kInvalidIndex;
}

/** rlSchema::SetValue @ 0x823720E0 | size: 0x7C */
bool rlSchema::SetValue(int index, const void* value, int size) {
    Field* field = const_cast<Field*>(GetField(index));
    if (field == nullptr || GetTypeSize(field->m_type) != size) {
        return false;
    }
    std::memcpy(field->m_value, value, static_cast<size_t>(size));
    // A shift by 64 or more, or by a negative index, sets nothing.
    if (static_cast<uint32_t>(index) < static_cast<uint32_t>(kMaxFields)) {
        m_setFields |= uint64_t{1} << index;
    }
    return true;
}

/** rlSchema::GetSize @ 0x82372160 | size: 0x9C */
int rlSchema::GetSize() const {
    int size = static_cast<int>(sizeof(m_count) + sizeof(m_setFields));
    const Field* field = reinterpret_cast<const Field*>(m_packedFields);
    for (int i = 0; i < m_count && field != nullptr; ++i) {
        size += kHeaderSize + GetTypeSize(field->m_type);
        field = GetNextField(field);
    }
    return size;
}

/** rlSchema::Commit @ 0x82372200 | size: 0x178 */
bool rlSchema::Commit(uint32_t user) const {
    constexpr uint32_t kMaxUsers = 4;
    if (user >= kMaxUsers) {
        rage_DebugLog("Invalid gamer index:%d", user);
        return false;
    }
    const Field* field = reinterpret_cast<const Field*>(m_packedFields);
    for (int i = 0; i < m_count && field != nullptr; ++i) {
        if (IsNil(i)) {
            rage_DebugLog("Field:%d is nil", i);
            return false;
        }
        if (field->m_type == kContext) {
            uint32_t value;
            std::memcpy(&value, field->m_value, sizeof(value));
            XUserSetContext(user, field->m_id, value);
        } else {
            XUserSetProperty(user, field->m_id, static_cast<uint32_t>(GetTypeSize(field->m_type)),
                             field->m_value);
        }
        field = GetNextField(field);
    }
    return true;
}

/** rlSchema::GetProperty @ 0x82372378 | size: 0x138 */
bool rlSchema::GetProperty(int index, XUSER_PROPERTY* property) const {
    const Field* field = GetField(index);
    if (IsNil(index) || field == nullptr || field->m_type == kContext) {
        return false;
    }
    property->dwPropertyId = field->m_id;
    property->value.type = field->m_type;
    switch (field->m_type) {
    case kInt32:
    case kFloat:
        std::memcpy(&property->value.data, field->m_value, sizeof(uint32_t));
        return true;
    case kInt64:
    case kDateTime:
        std::memcpy(&property->value.data, field->m_value, sizeof(uint64_t));
        return true;
    default:
        return false;
    }
}

/** rlSchema::GetTypeSize @ 0x823724B0 | size: 0xB0 */
int rlSchema::GetTypeSize(uint8_t type) {
    switch (type) {
    case kContext:
    case kInt32:
    case kFloat:
        return 4;
    case kInt64:
    case kDateTime:
        return 8;
    default:
        rage_DebugLog("Invalid field type:%u", type);
        return kInvalidIndex;
    }
}

/** rlSchema::GetField @ 0x82372560 | size: 0xA0 */
const rlSchema::Field* rlSchema::GetField(int index) const {
    if (index < 0 || index >= m_count) {
        return nullptr;
    }
    const Field* field = reinterpret_cast<const Field*>(m_packedFields);
    for (; index > 0 && field != nullptr; --index) {
        field = GetNextField(field);
    }
    return field;
}

/** rlSchema::GetNextField @ 0x82372600 | size: 0x58 */
const rlSchema::Field* rlSchema::GetNextField(const Field* field) const {
    const uint8_t* begin = reinterpret_cast<const uint8_t*>(this);
    const uint8_t* end = begin + sizeof(*this);
    const uint8_t* position = reinterpret_cast<const uint8_t*>(field);
    if (position < begin || position >= end) {
        return nullptr;
    }
    position += kHeaderSize + GetTypeSize(field->m_type);
    return position >= begin && position < end ? reinterpret_cast<const Field*>(position) : nullptr;
}

} // namespace rage
