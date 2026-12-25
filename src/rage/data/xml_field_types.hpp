/**
 * xml_field_types.hpp — how a field of an XML element is read and written
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * There is one constant object per kind of field. Classes pass its address to
 * RegisterSerializedField. The enumerations of the game are in
 * src/game/data/xml_enum_types.hpp.
 */
#pragma once

#include <cstdint>

/** rage::xmlNodeStruct::Type  [vtable @ 0x82027D6C] */
class xmlFieldType {
public:
    constexpr xmlFieldType() = default;
    virtual ~xmlFieldType() = default;                          // [0] @ 0x820DDA20, shared by all types
    virtual bool Load(void* field, const char* text) const = 0; // [1] false when the text is not valid
    virtual void Save(char* text, const void* field) const = 0; // [2]
};

/** Declares a field type whose original class is rage::xmlNodeStruct<name>. */
#define XML_FIELD_TYPE(className)                                \
    class className final : public xmlFieldType {                \
    public:                                                      \
        constexpr className() = default;                         \
        bool Load(void* field, const char* text) const override; \
        void Save(char* text, const void* field) const override; \
    }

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

extern const xmlNodeStructBool     g_boolFieldType;     // @ 0x825CAF80
extern const xmlNodeStructChar     g_charFieldType;     // @ 0x825CAF84
extern const xmlNodeStructString   g_stringFieldType;   // @ 0x825CAF88
extern const xmlNodeStructShort    g_shortFieldType;    // @ 0x825CAF8C
extern const xmlNodeStructInt      g_enumFieldType;     // @ 0x825CAF90  any int
extern const xmlNodeStructInt      g_xmlType_Int;       // the same object
extern const xmlNodeStructFloat    g_floatFieldType;    // @ 0x825CAF94
extern const xmlNodeStructVector2  g_vec2FieldType;     // @ 0x825CAF98
extern const xmlNodeStructVector2  g_vector2FieldType;  // the same object
extern const xmlNodeStructVector3  g_vectorFieldType;   // @ 0x825CAF9C
extern const xmlNodeStructVector4  g_vector4FieldType;  // @ 0x825CAFA0
extern const xmlNodeStructMatrix34 g_matrixFieldType;   // @ 0x825CAFA4

// Lists of numbers. The field is an array: {elements, u16 count, u16 capacity}.
/** rage::xmlNodeStruct::xmlNodeStructArray<T>  [vtables @ 0x82028D4C for int, 0x8203F1FC for char] */
template <typename T>
class xmlNodeStructArray final : public xmlFieldType {
public:
    constexpr xmlNodeStructArray() = default;
    bool Load(void* field, const char* text) const override;
    void Save(char* text, const void* field) const override;
};
template <> bool xmlNodeStructArray<int>::Load(void* field, const char* text) const;
template <> void xmlNodeStructArray<int>::Save(char* text, const void* field) const;
template <> bool xmlNodeStructArray<char>::Load(void* field, const char* text) const;
template <> void xmlNodeStructArray<char>::Save(char* text, const void* field) const;

extern const xmlNodeStructArray<int>  g_intArrayFieldType;  // @ 0x8271B0D0
extern const xmlNodeStructArray<char> g_charArrayFieldType; // @ 0x8271ACC8

// The text of a list of numbers: words separated by spaces, the first one the
// number of elements.
void xmlReadWord(char* word, const char** text);    // @ 0x821A8718
void xmlReadInt(const char** text, int* value);     // @ 0x821A8820
void xmlWriteWord(char** text, const char* word);   // @ 0x821A87B0
