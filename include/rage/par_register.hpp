/**
 * par_register.hpp — adds the description of a class to the parser
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The original has the code written out for every class. A class has a virtual GetStructure() and a list of
 * members that ends with null.
 */
#pragma once

#include "rage/par_manager.hpp"
#include "rage/par_structure.hpp"

namespace rage {

/** A number or a vector. */
constexpr parMemberSimpleData parSimpleMember(const char* name, uintptr_t offset, parMemberType type) {
    return {{name, offset, PAR_MEMBER_IS_STATIC, type, 0}, 0.0f};
}

/** Meaning not known. Set for all structures and arrays that are described in the program. */
constexpr uint16_t PAR_MEMBER_UNKNOWN_40 = 0x40;

/** Characters in the instance itself. */
constexpr parMemberStringData parStringMember(const char* name, uintptr_t offset, uint32_t size) {
    return {{name, offset, PAR_MEMBER_IS_STATIC, PAR_MEMBER_STRING, parMemberString::CHARACTERS}, size};
}

/** A structure in the instance itself, or with the flag for it a pointer to one. */
constexpr parMemberStructData parStructMember(const char* name, uintptr_t offset, const char* structureName,
                                              int flags = 0) {
    return {{name, offset, static_cast<uint16_t>(PAR_MEMBER_IS_STATIC | PAR_MEMBER_UNKNOWN_40 | flags),
             PAR_MEMBER_STRUCT, 0},
            structureName, nullptr, nullptr, nullptr, nullptr};
}

/** Gives an atArray its elements. */
template <class T> void parResizeArray(void* array, uint32_t count) {
    static_cast<atArray<T>*>(array)->Resize(static_cast<uint16_t>(count));
}

/** An atArray. */
template <class T>
parMemberArrayData parArrayMember(const char* name, uintptr_t offset, parMemberData* element, int flags = 0) {
    return {{name, offset, static_cast<uint16_t>(PAR_MEMBER_IS_STATIC | PAR_MEMBER_UNKNOWN_40 | flags),
             PAR_MEMBER_ARRAY, PAR_ARRAY_AT_ARRAY},
            sizeof(T), 0, element, &parResizeArray<T>};
}

/** An array of `count` elements in the instance itself. */
template <class T>
parMemberArrayData parFixedArrayMember(const char* name, uintptr_t offset, uint32_t count, parMemberData* element) {
    return {{name, offset, PAR_MEMBER_IS_STATIC | PAR_MEMBER_UNKNOWN_40, PAR_MEMBER_ARRAY, PAR_ARRAY_FIXED_OFFSET},
            sizeof(T), count, element, {}};
}

template <class T> void* parCreateInstance() {
    return new T;
}

template <class T> parStructure* parGetStructure(const void* instance) {
    return static_cast<const T*>(instance)->GetStructure();
}

/** Makes the description of a class. `structure` is where it is kept; the parser clears it at the end. */
template <class T>
void parRegisterStructure(parStructure*& structure, const char* name, parMemberData* const* members) {
    structure = new parStructure;
    structure->m_name = name;
    structure->m_create = &parCreateInstance<T>;
    structure->m_getStructure = &parGetStructure<T>;
    structure->m_base = nullptr;
    structure->m_version = parVersion();
    structure->SetMembers(members);
    g_parManager->m_structures.Insert(structure->m_name, &structure);
}

} // namespace rage
