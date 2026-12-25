/**
 * serialized_fields.hpp — the fields an xmlNodeStruct has registered
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "xml_field_types.hpp"

/** One registered field. Entries own their name. */
struct SerializedField {
    char*               m_pName;              // +0x00
    void*               m_pField;             // +0x04
    const rage::xmlNodeStruct::Type* m_pType;    // +0x08
    uint32_t            m_reservedAfterType;  // +0x0C  always written as 0, purpose unknown
};

struct SerializedFieldArray {
    SerializedField* m_pEntries;    // +0x00
    uint16_t         m_count;       // +0x04
    uint16_t         m_capacity;    // +0x06
};

/** The fields of the node that is being read; there is one list for all nodes. */
extern SerializedFieldArray g_serializedFields;     // @ 0x82618550

void ClearSerializedFields();                       // @ 0x821A8988

/** Adds a field to the list. `object` and `flags` are not used. @ 0x821A8F58 */
void RegisterSerializedField(void* object, const char* name, void* field, const void* type, int flags);
