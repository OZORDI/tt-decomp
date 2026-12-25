/**
 * pong_ui_data.hpp — XML-backed data nodes of the credits, front end and dialogs
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * creditsData, creditsSettings, frontendData and dialogData all derive from
 * rage::xmlNodeStruct: the XML reader creates one object per element, asks it
 * to register its fields, fills them in and then calls the "loaded" hooks.
 *
 * The functions which create the nodes are copies of the template
 * XmlTree::AddNodeType: fontData @ 0x8231F208, cellData @ 0x8231F2B8,
 * creditsData @ 0x8231F368 and creditsSettings @ 0x8231F418.
 */
#pragma once

#include "../data/xml_data_node.hpp"
#include "../data/xml_node_types.hpp"
#include "game/data/xml_enum_types.hpp"

// ─────────────────────────────────────────────────────────────────────────────
// fontData  [vtable @ 0x820765F4], 0x28 bytes — a "Font" of fonts.xml
// ─────────────────────────────────────────────────────────────────────────────
struct fontData : public rage::xmlNodeStruct {
    class xmlNodeStructFaceType;

    char* m_pFontName = nullptr;    // +0x10  "Name", owned
    int32_t m_face = 0;             // +0x14  "Face", position in the names of fontData::xmlNodeStructFaceType
    int32_t m_indent = 0;           // +0x18  "Indent", pixels
    int32_t m_scale = 100;          // +0x1C  "Scale", percent
    int32_t m_color = 0xFFFFFF;     // +0x20  "Color"
    int32_t m_defaultAlign = 0; // +0x24  "DefaultAlign", for the cells without one

    ~fontData() override;                           // [0]  @ 0x821D05D8, shared code
    void PostLoadProperties() override;             // [2]  @ 0x8240BDF0
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240BCC0
    void AddValues() override;                 // [21] @ 0x8240BD08
    const char* GetTypeName() const override;       // [22] @ 0x8231F1F8
};
XML_ENUM_FIELD_TYPE(fontData::xmlNodeStructFaceType, g_faceFieldType, 3);  // @ 0x825D1C3C, vtable @ 0x82076658

// ─────────────────────────────────────────────────────────────────────────────
// cellData  [vtable @ 0x82076684], 0x28 bytes — a "Cell", one text of the credits
// ─────────────────────────────────────────────────────────────────────────────
struct cellData : public rage::xmlNodeStruct {
    float m_width = 0.0f;           // +0x10  pixels, measured by hudCredits::LayOut
    char* m_pText = nullptr;        // +0x14  "Text", owned
    char* m_pFontName = nullptr;    // +0x18  "Font", owned
    int32_t m_align = -1;       // +0x1C  "Align", 0 left, 1 center, 2 right
    bool m_bStringTableizeMe = false;     // +0x20  "StringTableizeMe"
    fontData* m_pFont = nullptr;    // +0x24  found by hudCredits::LayOut

    ~cellData() override;                           // [0]  @ 0x8240F9A0
    void PostLoadProperties() override;             // [2]  @ 0x8240BFB0
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240BEB8
    void AddValues() override;                 // [21] @ 0x8240BF00
    const char* GetTypeName() const override;       // [22] @ 0x8231F2A8
};

// ─────────────────────────────────────────────────────────────────────────────
// creditsData  [vtable @ 0x820766EC], 0x28 bytes — a "Credit", texts that stand beside each other
// ─────────────────────────────────────────────────────────────────────────────
struct creditsData : public rage::xmlNodeStruct {
    float m_y = 0.0f;               // +0x10  pixels from the top of the roll, see hudCredits::LayOut
    float m_height = 0.0f;          // +0x14  of the highest cell
    bool m_bNoGap = false;          // +0x18  "NoGap"
    int32_t m_flags = 0;            // +0x1C  "Flags", not used
    xmlArray<cellData*> m_cells;    // +0x20

    ~creditsData() override;                        // [0]  @ 0x8240C0B8
    void PostLoadChildren() override;               // [3]  @ 0x8240C188
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240C070
    void AddValues() override;                 // [21] @ 0x8240C120
    const char* GetTypeName() const override;       // [22] @ 0x8231F358
};

// ─────────────────────────────────────────────────────────────────────────────
// creditsSettings  [vtable @ 0x82076754] — how the credits scroll
// ─────────────────────────────────────────────────────────────────────────────
struct creditsSettings : public rage::xmlNodeStruct {
    float m_offsetClamp = 0.0f;     // +0x10  "OffsetClamp"
    float m_initialOffset = 0.0f;   // +0x14  "InitialOffset"
    float m_initialSpeed = 0.0f;    // +0x18  "InitialSpeed"
    float m_acceleration = 0.0f;    // +0x1C  "Acceleration"
    float m_maxSpeed = 0.0f;        // +0x20  "MaxSpeed"
    float m_gapSize = 0.0f;         // +0x24  "GapSize"
    float m_fontPointSize = 0.0f;   // +0x28  "FontPointSize"
    int32_t m_maxStringTableLength = 0; // +0x2C  "MaxStringTableLength"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240C2C0
    void AddValues() override;                 // [21] @ 0x8240C308
    const char* GetTypeName() const override;       // [22] @ 0x8231F408
};

// ─────────────────────────────────────────────────────────────────────────────
// frontendData — front end tuning
// ─────────────────────────────────────────────────────────────────────────────
struct frontendData : public rage::xmlNodeStruct {
    int32_t m_drawCharacterStall = 0;   // +0x10  "DrawCharacterStall"
    float m_lockedLevelBlur = 0.0f; // +0x14  "LockedLevelBlur"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240BBF0
    void AddValues() override;                 // [21] @ 0x8240BC38
    const char* GetTypeName() const override;       // [22] @ 0x8231F408 (shared)
};

// ─────────────────────────────────────────────────────────────────────────────
// dialogData  [vtable @ 0x82075EBC] — one "Dialog" entry
// ─────────────────────────────────────────────────────────────────────────────
struct dialogData : public rage::xmlNodeStruct {
    int32_t m_id = -1;              // +0x10  "ID", valid 1..209
    int32_t m_lineCount = 0;        // +0x14  "Lines", valid from 1

    void PostLoadProperties() override;             // [2]  @ 0x8240AF20
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240AE68
    void AddValues() override;                 // [21] @ 0x8240AEB0
    const char* GetTypeName() const override;       // [22] @ 0x822EC760
};
