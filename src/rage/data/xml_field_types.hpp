/**
 * xml_field_types.hpp — how a field of an XML element is read and written
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * There is one constant object per kind of field. Classes pass its address to
 * RegisterSerializedField. The enumerations of the game are in
 * src/game/data/xml_enum_types.hpp.
 */
#pragma once

#include "game/data/xml_data_node.hpp"

#include <cstdint>

/** Declares a kind of field. */
#define XML_FIELD_TYPE(className)                                \
    class className final : public rage::xmlNodeStruct::Type {     \
    public:                                                      \
        constexpr className() = default;                         \
        bool Load(void* field, const char* text) const override; \
        void Save(char* text, const void* field) const override; \
    }

namespace rage {

XML_FIELD_TYPE(xmlNodeStructBool);      // [vtable @ 0x8203AA10]
XML_FIELD_TYPE(xmlNodeStructChar);      // [vtable @ 0x8203AA24]
XML_FIELD_TYPE(xmlNodeStructString);    // [vtable @ 0x8203AA38]  char*, owned by the field
XML_FIELD_TYPE(xmlNodeStructShort);     // [vtable @ 0x8203AA4C]
XML_FIELD_TYPE(xmlNodeStructInt);       // [vtable @ 0x8203AA60]
XML_FIELD_TYPE(xmlNodeStructFloat);     // [vtable @ 0x8203AA74]
XML_FIELD_TYPE(xmlNodeStructVector2);   // [vtable @ 0x8203AA88]
XML_FIELD_TYPE(xmlNodeStructVector3);   // [vtable @ 0x8203AA9C]
XML_FIELD_TYPE(xmlNodeStructVector4);   // [vtable @ 0x8203AAB0]
XML_FIELD_TYPE(xmlNodeStructMatrix34);  // [vtable @ 0x8203AAC4]

} // namespace rage

extern const rage::xmlNodeStructBool     g_boolFieldType;     // @ 0x825CAF80
extern const rage::xmlNodeStructChar     g_charFieldType;     // @ 0x825CAF84
extern const rage::xmlNodeStructString   g_stringFieldType;   // @ 0x825CAF88
extern const rage::xmlNodeStructShort    g_shortFieldType;    // @ 0x825CAF8C
extern const rage::xmlNodeStructInt      g_enumFieldType;     // @ 0x825CAF90  any int
extern const rage::xmlNodeStructInt      g_xmlType_Int;       // the same object
extern const rage::xmlNodeStructFloat    g_floatFieldType;    // @ 0x825CAF94
extern const rage::xmlNodeStructVector2  g_vec2FieldType;     // @ 0x825CAF98
extern const rage::xmlNodeStructVector2  g_vector2FieldType;  // the same object
extern const rage::xmlNodeStructVector3  g_vectorFieldType;   // @ 0x825CAF9C
extern const rage::xmlNodeStructVector4  g_vector4FieldType;  // @ 0x825CAFA0
extern const rage::xmlNodeStructMatrix34 g_matrixFieldType;   // @ 0x825CAFA4

// Lists of numbers. The field is an array: {elements, u16 count, u16 capacity}.
/** [vtables @ 0x82028D4C for int, 0x8203F1FC for char] */
template <typename T>
class rage::xmlNodeStruct::xmlNodeStructArray final : public rage::xmlNodeStruct::Type {
public:
    constexpr xmlNodeStructArray() = default;
    bool Load(void* field, const char* text) const override;
    void Save(char* text, const void* field) const override;
};
template <> bool rage::xmlNodeStruct::xmlNodeStructArray<int>::Load(void* field, const char* text) const;
template <> void rage::xmlNodeStruct::xmlNodeStructArray<int>::Save(char* text, const void* field) const;
template <> bool rage::xmlNodeStruct::xmlNodeStructArray<char>::Load(void* field, const char* text) const;
template <> void rage::xmlNodeStruct::xmlNodeStructArray<char>::Save(char* text, const void* field) const;

extern const rage::xmlNodeStruct::xmlNodeStructArray<int>  g_intArrayFieldType;  // @ 0x8271B0D0
extern const rage::xmlNodeStruct::xmlNodeStructArray<char> g_charArrayFieldType; // @ 0x8271ACC8

// The text of a list of numbers: words separated by spaces, the first one the
// number of elements.
void xmlReadWord(char* word, const char** text);    // @ 0x821A8718
void xmlReadInt(const char** text, int* value);     // @ 0x821A8820
void xmlWriteWord(char** text, const char* word);   // @ 0x821A87B0
