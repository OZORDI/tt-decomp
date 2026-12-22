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

#include "rage/memory/alternate_allocator.hpp"

#include <cstdint>

extern "C" {
extern "C" void rage_free(void* ptr);                 // @ 0x820C00C0 — operator delete
extern "C" char* rage_strDuplicate(const char* str);  // @ 0x820C29E0
extern "C" void* rage_Alloc(uint32_t byteCount);      // @ 0x820DEC88 (was xe_EC88) — operator new
void* rage_2980(void* array);              // @ 0x820C2980 — array delete, 12-byte elements
}

namespace {

/** One registered field. Entries own their name. */
struct SerializedField {
    char*       m_pName;   // +0x00
    void*       m_pField;  // +0x04
    const void* m_pType;   // +0x08
    uint32_t    m_unk0C;   // +0x0C  always written as 0 here
};

struct SerializedFieldArray {
    SerializedField* m_pEntries;  // +0x00
    uint16_t         m_count;     // +0x04
    uint16_t         m_capacity;  // +0x06
};

SerializedFieldArray g_serializedFields;  // @ 0x82618550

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
    entry->m_pType = type;
    entry->m_unk0C = 0;
}

}  // namespace

extern "C" void RegisterSerializationField(void* obj, const char* name, void* field,
                                           void* type, int flags) {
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

namespace rage {

/**
 * rage::InitializeSingleton @ 0x821A8588 | size: 0x190
 *
 * Really appends an element to an array {elements, u16 count, u16 capacity}
 * of 12-byte {owned string, word, word}, growing it by 16 when it is full.
 * Returns the new element, which some callers' declarations leave out. The
 * word at +0x04 of a new element is left uninitialised.
 */
void* InitializeSingleton(void* array) {
    struct Element {
        uint32_t m_name;   // +0x00 — owned
        uint32_t m_unk04;  // +0x04
        uint32_t m_unk08;  // +0x08
    };
    struct ElementArray {
        uint32_t m_elements;  // +0x00
        uint16_t m_count;     // +0x04
        uint16_t m_capacity;  // +0x06
    };
    const auto pointer = [](uint32_t address) {
        return reinterpret_cast<void*>(static_cast<uintptr_t>(address));
    };
    const auto address = [](const void* target) {
        return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(target));
    };

    auto* self = static_cast<ElementArray*>(array);
    if (self->m_count == self->m_capacity) {
        self->m_capacity = static_cast<uint16_t>(self->m_capacity + 16);
        const uint32_t capacity = self->m_capacity;

        Element* grown = nullptr;
        auto* header = static_cast<ArrayHeader*>(rage_Alloc(
            static_cast<uint32_t>(sizeof(ArrayHeader) + capacity * sizeof(Element))));
        if (header != nullptr) {
            header->m_count = capacity;
            grown = reinterpret_cast<Element*>(header + 1);
            for (uint32_t i = 0; i < capacity; ++i) {
                grown[i].m_name = 0;
                grown[i].m_unk08 = 0;
            }
        }
        for (uint16_t i = 0; i < self->m_count; ++i) {
            const Element* old = static_cast<Element*>(pointer(self->m_elements)) + i;
            char* name = rage_strDuplicate(static_cast<const char*>(pointer(old->m_name)));
            rage_free(pointer(grown[i].m_name));
            grown[i].m_name = address(name);
            grown[i].m_unk04 = old->m_unk04;
            grown[i].m_unk08 = old->m_unk08;
        }
        if (self->m_elements != 0) {
            rage_2980(pointer(self->m_elements));
        }
        self->m_elements = address(grown);
    }
    return static_cast<Element*>(pointer(self->m_elements)) + self->m_count++;
}

}  // namespace rage
