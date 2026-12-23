/**
 * serialized_fields.cpp — Registration of the fields an object serializes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Property-registration methods throughout the game call one routine
 * (0x821A8F58) once per field. It appends {name, field, type descriptor} to a
 * single global list, which the parser then walks.
 *
 * The tree declares that routine under several names and signatures. They all
 * forward to RegisterField() below.
 */

#include "serialized_fields.hpp"

#include "rage/memory/alternate_allocator.hpp"

#include <cstdint>

extern "C" {
extern "C" void rage_free(void* ptr);                 // @ 0x820C00C0 — operator delete
extern "C" char* rage_strDuplicate(const char* str);  // @ 0x820C29E0
extern "C" void* rage_Alloc(uint32_t byteCount);      // @ 0x820DEC88 (was xe_EC88) — operator new
}

SerializedFieldArray g_serializedFields;  // @ 0x82618550

namespace {


/** Array allocations keep their element count in a header before entry 0. */
struct ArrayHeader {
    uint32_t m_count;
};

/** atSingleton_9370_g @ 0x821A9370 — array delete for SerializedField. */
void DeleteFieldArray(SerializedField* entries) {
    ArrayHeader* header = reinterpret_cast<ArrayHeader*>(entries) - 1;
    for (int32_t i = static_cast<int32_t>(header->m_count) - 1; i >= 0; --i) {
        rage_free(entries[i].m_pName);
    }
    rage_free(header);
}

SerializedField* NewFieldArray(uint32_t count) {
    // A byte count that does not fit becomes 0xFFFFFFFF in the original; the
    // 16-bit capacity never gets there.
    auto* header = static_cast<ArrayHeader*>(rage_Alloc(
        static_cast<uint32_t>(sizeof(ArrayHeader) + count * sizeof(SerializedField))));
    if (header == nullptr) {
        return nullptr;
    }
    header->m_count = count;
    auto* entries = reinterpret_cast<SerializedField*>(header + 1);
    for (uint32_t i = 0; i < count; ++i) {
        entries[i].m_pName = nullptr;
    }
    return entries;
}

/**
 * atSingletonPool_AllocEntry @ 0x821A91E0 | size: 0x190
 *
 * Returns the next free entry of the global list, first growing the list by
 * 16 entries when it is full. The caller passes the list and 16 as arguments;
 * the routine uses neither.
 */
SerializedField* AppendField() {
    SerializedFieldArray& list = g_serializedFields;
    if (list.m_count == list.m_capacity) {
        list.m_capacity = static_cast<uint16_t>(list.m_capacity + 16);
        SerializedField* grown = NewFieldArray(list.m_capacity);
        for (uint16_t i = 0; i < list.m_count; ++i) {
            char* name = rage_strDuplicate(list.m_pEntries[i].m_pName);
            rage_free(grown[i].m_pName);
            grown[i].m_pName = name;
            grown[i].m_pField = list.m_pEntries[i].m_pField;
            grown[i].m_pType = list.m_pEntries[i].m_pType;
            grown[i].m_unk0C = list.m_pEntries[i].m_unk0C;
        }
        if (list.m_pEntries != nullptr) {
            DeleteFieldArray(list.m_pEntries);
        }
        list.m_pEntries = grown;
    }
    return &list.m_pEntries[list.m_count++];
}

/**
 * RegisterSerializationField @ 0x821A8F58 | size: 0xC8
 *
 * The original receives the object as its first argument and flags as its
 * fifth, and reads neither.
 */
void RegisterField(const char* name, void* field, const void* type) {
    AlternateAllocatorScope alternateAllocator;
    SerializedField* entry = AppendField();
    char* ownedName = rage_strDuplicate(name);
    rage_free(entry->m_pName);
    entry->m_pName = ownedName;
    entry->m_pField = field;
    entry->m_pType = static_cast<const xmlFieldType*>(type);
    entry->m_unk0C = 0;
}

}  // namespace

extern "C" void RegisterSerializationField(void* obj, const char* name, void* field,
                                           const void* type, int flags) {
    (void)obj;
    (void)flags;
    RegisterField(name, field, type);
}

extern "C" void RegisterSerializedField(void* obj, const char* name, void* field,
                                        void* type, int flags) {
    (void)obj;
    (void)flags;
    RegisterField(name, field, type);
}

void RegisterSerializedField(void* obj, const char* name, void* field, const void* type,
                             int flags) {
    (void)obj;
    (void)flags;
    RegisterField(name, field, type);
}

void sub_821A8F58(void* obj, const char* name, void* field, void* type, int flags) {
    (void)obj;
    (void)flags;
    RegisterField(name, field, type);
}

/**
 * ClearSerializedFields @ 0x821A8988 | size: 0xBC
 *
 * Forgets the registered fields. The original is a virtual of
 * rage::xmlNodeStruct (slots 2 and 5) that does not use the node.
 */
void ClearSerializedFields() {
    AlternateAllocatorScope alternateAllocator;
    if (g_serializedFields.m_pEntries != nullptr) {
        DeleteFieldArray(g_serializedFields.m_pEntries);
    }
    g_serializedFields.m_pEntries = nullptr;
    g_serializedFields.m_count = 0;
    g_serializedFields.m_capacity = 0;
}

/** The same function for classes that do not derive from xmlDataNode yet. */
extern "C" void xmlNodeStruct_Initialize(void* node) {
    (void)node;
    ClearSerializedFields();
}
