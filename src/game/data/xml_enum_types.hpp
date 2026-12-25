/**
 * xml_enum_types.hpp — XML fields whose value is one of a list of names
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Most of the lists belong to a class of the game and are declared behind it.
 */
#pragma once

#include "../../rage/data/xml_field_types.hpp"

/** An enumeration. The original has no table for it, so what it declares itself is not known. */
class xmlNodeStructEnum : public rage::xmlNodeStruct::Type {};

/**
 * Base class of the enumerations of the game. The field is an int32_t that holds
 * the position of the name in the list; the list starts at GetFirstValue(),
 * which is 0 in every class of the game.
 */
class xmlNodeStructEnumIncremental : public xmlNodeStructEnum {
public:
    bool Load(void* field, const char* text) const override;        // [1] @ 0x82227B88
    void Save(char* text, const void* field) const override;        // [2] @ 0x82227BA8
    virtual bool Parse(const char* text, int32_t* value) const;     // [3] @ 0x82227BF8
    virtual const char* GetValueName(int32_t value) const;          // [4] @ 0x82227CD0
    virtual const char* const* GetNames() const = 0;                // [5]
    virtual int GetNameCount() const = 0;                           // [6]
    virtual int GetFirstValue() const { return 0; }                 // [7] @ 0x8210CAF8, shared code
};

#define XML_ENUM_FIELD_TYPE(className, object, count)       \
    class className final : public xmlNodeStructEnumIncremental { \
    public:                                                 \
        static constexpr int kCount = count;                \
        const char* const* GetNames() const override;       \
        int GetNameCount() const override { return kCount; } \
    };                                                      \
    extern const className object

XML_ENUM_FIELD_TYPE(xmlNodeStructReverbMode, g_reverbModeFieldType, 30);    // @ 0x825CB6DC, vtable @ 0x8204E2E8
XML_ENUM_FIELD_TYPE(xmlNodeStructAlignmentType, g_alignmentFieldType, 3);   // @ 0x825D1C40, vtable @ 0x820765CC
