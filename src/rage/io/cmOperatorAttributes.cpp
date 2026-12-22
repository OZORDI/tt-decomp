/**
 * cmOperatorAttributes.cpp — Named attributes of the parser's value tree
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A tree node (see cmOperatorTree.cpp) has a growable array of pointers to
 * attributes at +0x08, the equivalent of name="value" pairs on an XML tag.
 */

#include "rage_par_internal.hpp"

using namespace rage_par_internal;

namespace {

enum AttributeType : std::uint8_t {
    ATTRIBUTE_STRING = 0,
    ATTRIBUTE_INT = 1,
    ATTRIBUTE_FLOAT = 2,
    ATTRIBUTE_BOOL = 3,
};

constexpr std::uint8_t ATTRIBUTE_OWNS_NAME = 0x1;
constexpr std::uint8_t ATTRIBUTE_OWNS_STRING = 0x2;

struct Attribute {
    const char* m_pName;  // +0x00
    union {
        const char*  m_pString;
        std::int32_t m_int;
        float        m_float;
        std::uint8_t m_bool;
    };                        // +0x04
    std::uint8_t m_type;      // +0x08  AttributeType
    std::uint8_t m_flags;     // +0x09
    std::uint8_t m_pad0A[2];  // +0x0A
};

// Set on a node while its attributes are sorted by name, which lets
// cmOperator_FindChild use a binary search. Adding an attribute clears it.
constexpr std::uint8_t NODE_ATTRIBUTES_SORTED = 0x2;

struct PointerArray {
    void**        m_pData;     // +0x00
    std::uint16_t m_count;     // +0x04
    std::uint16_t m_capacity;  // +0x06
};

void FreeOwnedString(Attribute* attribute) {
    if (attribute->m_type == ATTRIBUTE_STRING && (attribute->m_flags & ATTRIBUTE_OWNS_STRING) != 0) {
        rage_free(const_cast<char*>(attribute->m_pString));
    }
}

/** Appends an empty attribute to the node and returns the slot holding it. */
Attribute** AppendAttribute(void* node) {
    auto** slot = static_cast<Attribute**>(atFreeList_Alloc(static_cast<std::uint8_t*>(node) + 8, 16));
    auto* attribute = static_cast<Attribute*>(rage_Alloc(12));
    if (attribute != nullptr) {
        attribute->m_pName = nullptr;
        attribute->m_type = ATTRIBUTE_STRING;
        attribute->m_flags = 0;
        attribute->m_pString = nullptr;
    }
    *slot = attribute;
    return slot;
}

void ClearSortedFlag(void* node) {
    static_cast<std::uint8_t*>(node)[4] &= static_cast<std::uint8_t>(~NODE_ATTRIBUTES_SORTED);
}

/** rage_A410 @ 0x8223A410 | size: 0x78 */
void SetAttributeInt(Attribute* attribute, std::int32_t value) {
    FreeOwnedString(attribute);
    attribute->m_int = value;
    attribute->m_type = ATTRIBUTE_INT;
}

/** rage_A488 @ 0x8223A488 | size: 0x78 */
void SetAttributeFloat(Attribute* attribute, float value) {
    FreeOwnedString(attribute);
    attribute->m_float = value;
    attribute->m_type = ATTRIBUTE_FLOAT;
}

/** rage_A500 @ 0x8223A500 | size: 0x78 */
void SetAttributeBool(Attribute* attribute, std::uint8_t value) {
    FreeOwnedString(attribute);
    attribute->m_bool = value;
    attribute->m_type = ATTRIBUTE_BOOL;
}

}  // namespace

/**
 * atFreeList_Alloc @ 0x822665C0 | size: 0xD8
 *
 * Returns the next free slot of an array of pointers {data, u16 count,
 * u16 capacity}, first growing it by 16 slots when full. The second argument
 * (16 at every call seen) is not read. The name predates this reading: there
 * is no free list.
 */
extern "C" void* atFreeList_Alloc(void* pArray, int growBy) {
    (void)growBy;
    auto* array = static_cast<PointerArray*>(pArray);
    if (array->m_count == array->m_capacity) {
        array->m_capacity = static_cast<std::uint16_t>(array->m_capacity + 16);
        auto** data = static_cast<void**>(
            rage_Alloc(static_cast<std::uint32_t>(array->m_capacity * sizeof(void*))));
        for (std::uint16_t i = 0; i < array->m_count; ++i) {
            data[i] = array->m_pData[i];
        }
        rage_free(array->m_pData);
        array->m_pData = data;
    }
    return &array->m_pData[array->m_count++];
}

/**
 * cmOperator_SetPrimaryName @ 0x8223A2E8 | size: 0x88
 *
 * Names an attribute, either with a private copy of `pName` or by reference.
 */
extern "C" void cmOperator_SetPrimaryName(void* pAttribute, const char* pName, int copyName) {
    auto* attribute = static_cast<Attribute*>(pAttribute);
    if ((attribute->m_flags & ATTRIBUTE_OWNS_NAME) != 0) {
        rage_free(const_cast<char*>(attribute->m_pName));
    }
    if ((copyName & 0xFF) != 0) {
        attribute->m_pName = static_cast<const char*>(rage_strDuplicate(const_cast<char*>(pName)));
        attribute->m_flags |= ATTRIBUTE_OWNS_NAME;
    } else {
        attribute->m_pName = pName;
        attribute->m_flags &= static_cast<std::uint8_t>(~ATTRIBUTE_OWNS_NAME);
    }
}

/**
 * cmOperator_SetSecondaryName @ 0x8223A370 | size: 0xA0
 *
 * Gives an attribute a string value, copied or by reference.
 */
extern "C" void cmOperator_SetSecondaryName(void* pAttribute, const char* pText, std::uint32_t copyText) {
    auto* attribute = static_cast<Attribute*>(pAttribute);
    FreeOwnedString(attribute);
    if ((copyText & 0xFFu) != 0) {
        attribute->m_pString = static_cast<const char*>(rage_strDuplicate(const_cast<char*>(pText)));
        attribute->m_flags |= ATTRIBUTE_OWNS_STRING;
    } else {
        attribute->m_pString = pText;
        attribute->m_flags &= static_cast<std::uint8_t>(~ATTRIBUTE_OWNS_STRING);
    }
    attribute->m_type = ATTRIBUTE_STRING;
}

/** cmOperator_ClearName @ 0x8223A258 | size: 0x8C — frees what an attribute owns. */
extern "C" void cmOperator_ClearName(void* pAttribute) {
    auto* attribute = static_cast<Attribute*>(pAttribute);
    if ((attribute->m_flags & ATTRIBUTE_OWNS_NAME) != 0) {
        rage_free(const_cast<char*>(attribute->m_pName));
    }
    FreeOwnedString(attribute);
}

/** cmOperator_SetLabel @ 0x82239498 | size: 0xB0 — adds a string attribute to a node. */
void cmOperator_SetLabel(void* pOperator, const char* pName, const char* pText,
                         std::uint32_t copyName, std::uint32_t copyText) {
    Attribute** slot = AppendAttribute(pOperator);
    cmOperator_SetPrimaryName(*slot, pName, static_cast<int>(copyName));
    cmOperator_SetSecondaryName(*slot, pText, copyText);
    ClearSortedFlag(pOperator);
}

/** jumptable_9548 @ 0x82239548 | size: 0xA8 — adds a boolean attribute to a node. */
extern "C" void cmOperator_SetBool(void* pOperator, const char* pName, std::uint8_t value,
                                   std::uint32_t copyName) {
    Attribute** slot = AppendAttribute(pOperator);
    cmOperator_SetPrimaryName(*slot, pName, static_cast<int>(copyName));
    SetAttributeBool(*slot, value);
    ClearSortedFlag(pOperator);
}

/** cmOperator_SetInt @ 0x822395F0 | size: 0xA8 — adds an integer attribute to a node. */
extern "C" void cmOperator_SetInt(void* pOperator, const char* pName, int value,
                                  std::uint32_t copyName) {
    Attribute** slot = AppendAttribute(pOperator);
    cmOperator_SetPrimaryName(*slot, pName, static_cast<int>(copyName));
    SetAttributeInt(*slot, value);
    ClearSortedFlag(pOperator);
}

/** cmOperator_SetFloat @ 0x82239698 | size: 0xB0 — adds a float attribute to a node. */
extern "C" void cmOperator_SetFloat(void* pOperator, const char* pName, float value,
                                    std::uint32_t copyName) {
    Attribute** slot = AppendAttribute(pOperator);
    cmOperator_SetPrimaryName(*slot, pName, static_cast<int>(copyName));
    SetAttributeFloat(*slot, value);
    ClearSortedFlag(pOperator);
}
