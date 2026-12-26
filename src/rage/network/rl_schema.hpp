/**
 * rl_schema.hpp — lists of values with ids
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The attributes of a session and the columns of a leaderboard. The ids are those of the contexts,
 * properties and columns of Xbox Live.
 */
#pragma once

#include <cstdint>
#include <cstring>

#include "xam/session.h"

namespace rage {

#pragma pack(push, 1)
/** rage::rlSchema, 0x100 bytes. The values follow each other without padding. */
class rlSchema {
public:
    static constexpr int kInvalidIndex = -1;
    static constexpr int kMaxFields = 64;

    /** The types are those of XUSER_DATA. */
    enum Type : uint8_t {
        kContext  = 0,
        kInt32    = 1,
        kInt64    = 2,
        kFloat    = 5,
        kDateTime = 7,
    };

    struct Field {
        uint32_t m_id;          // +0x00
        uint8_t m_type;         // +0x04
        uint8_t m_value[1];     // +0x05  GetTypeSize(m_type) bytes
    };

    /** Adds a field without a value. Returns its index, or kInvalidIndex. @ 0x82371EC0 */
    int AddField(uint32_t id, uint8_t type);
    int GetFieldCount() const { return m_count; }
    /** The same, and 0 without a schema. @ 0x82371F60 */
    static int CountFields(const rlSchema* schema) { return schema != nullptr ? schema->m_count : 0; }
    /** Forgets the fields as well. Inlined in the original. */
    void Clear() {
        m_count = 0;
        m_setFields = 0;
    }
    /** Forgets all values, but keeps the fields. Inlined in the original. */
    void SetAllNil() { m_setFields = 0; }
    /** True if a field exists and has no value. @ 0x82371F78 */
    bool IsNil(int index) const;
    bool HasNilFields() const;                           // @ 0x82371FD8
    int FindField(uint32_t id) const;                    // @ 0x82372030
    /** Fails if `size` is not that of the field's type. @ 0x823720E0 */
    bool SetValue(int index, const void* value, int size);
    /** Size of the used part of the schema. @ 0x82372160 */
    int GetSize() const;
    /** Tells the system all values as those of a user. Fails if one is missing. @ 0x82372200 */
    bool Commit(uint32_t user) const;
    /** Copies a value that is not a context. @ 0x82372378 */
    bool GetProperty(int index, XUSER_PROPERTY* property) const;
    const Field* GetField(int index) const;              // @ 0x82372560

    /** Finds the value of a context or 32-bit property. Inlined in the original. */
    bool GetValue(uint32_t id, uint32_t* value) const {
        const int index = FindField(id);
        const Field* field = IsNil(index) ? nullptr : GetField(index);
        if (field == nullptr) {
            return false;
        }
        std::memcpy(value, field->m_value, sizeof(*value));
        return true;
    }

    /** kInvalidIndex for a type that a schema cannot hold. @ 0x823724B0 */
    static int GetTypeSize(uint8_t type);

private:
    static constexpr int kHeaderSize = 5;                // of a field

    /** The next field, or null at the end of the schema's memory. @ 0x82372600 */
    const Field* GetNextField(const Field* field) const;

    int32_t m_count = 0;        // +0x00
    uint64_t m_setFields = 0;   // +0x04  bit n: field n has a value
    uint8_t m_packedFields[0xF4];   // +0x0C  the fields, one behind the other
};
#pragma pack(pop)
static_assert(sizeof(rlSchema) == 0x100, "wrong rlSchema layout");

} // namespace rage
