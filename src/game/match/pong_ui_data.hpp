/**
 * pong_ui_data.hpp — XML-backed data nodes of the credits, front end and dialogs
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * creditsData, creditsSettings, frontendData and dialogData all derive from
 * rage::xmlNodeStruct: the XML reader creates one object per element, asks it
 * to register its fields, fills them in and then calls the "loaded" hooks.
 */
#pragma once

#include "../data/xml_data_node.hpp"

// ─────────────────────────────────────────────────────────────────────────────
// creditsData  [vtable @ 0x820766EC] — one "Credit" block, holding text cells
// ─────────────────────────────────────────────────────────────────────────────
struct creditsData : public xmlDataNode {
    // +0x10..+0x17 not identified
    uint8_t m_bNoGap;               // +0x18  "NoGap"
    int32_t m_flags;                // +0x1C  "Flags"
    xmlDataNode** m_ppCells = nullptr;         // +0x20  the children that are cellData nodes
    uint16_t m_cellCount = 0;          // +0x24
    uint16_t m_cellCapacity = 0;       // +0x26

    ~creditsData() override;                        // [0]  @ 0x8240C0B8
    void OnChildrenLoaded() override;               // [3]  @ 0x8240C188
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240C070
    void RegisterFields() override;                 // [21] @ 0x8240C120
    const char* GetKey() const override;            // [22] @ 0x8231F358
};

// ─────────────────────────────────────────────────────────────────────────────
// creditsSettings  [vtable @ 0x82076754] — how the credits scroll
// ─────────────────────────────────────────────────────────────────────────────
struct creditsSettings : public xmlDataNode {
    float m_offsetClamp;            // +0x10  "OffsetClamp"
    float m_initialOffset;          // +0x14  "InitialOffset"
    float m_initialSpeed;           // +0x18  "InitialSpeed"
    float m_acceleration;           // +0x1C  "Acceleration"
    float m_maxSpeed;               // +0x20  "MaxSpeed"
    float m_gapSize;                // +0x24  "GapSize"
    float m_fontPointSize;          // +0x28  "FontPointSize"
    int32_t m_maxStringTableLength; // +0x2C  "MaxStringTableLength"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240C2C0
    void RegisterFields() override;                 // [21] @ 0x8240C308
    const char* GetKey() const override;            // [22] @ 0x8231F408
};

// ─────────────────────────────────────────────────────────────────────────────
// frontendData — front end tuning
// ─────────────────────────────────────────────────────────────────────────────
struct frontendData : public xmlDataNode {
    int32_t m_drawCharacterStall;   // +0x10  "DrawCharacterStall"
    float m_lockedLevelBlur;        // +0x14  "LockedLevelBlur"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240BBF0
    void RegisterFields() override;                 // [21] @ 0x8240BC38
    const char* GetKey() const override;            // [22] @ 0x8231F408 (shared)
};

// ─────────────────────────────────────────────────────────────────────────────
// dialogData  [vtable @ 0x82075EBC] — one "Dialog" entry
// ─────────────────────────────────────────────────────────────────────────────
struct dialogData : public xmlDataNode {
    int32_t m_id;                   // +0x10  "ID", valid 1..209
    int32_t m_lineCount;            // +0x14  "Lines", valid from 1

    void OnFieldsLoaded() override;                 // [2]  @ 0x8240AF20
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240AE68
    void RegisterFields() override;                 // [21] @ 0x8240AEB0
    const char* GetKey() const override;            // [22] @ 0x822EC760
};
