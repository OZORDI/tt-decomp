/**
 * gd_stats_data.hpp — settings of the statistics, read from XML
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/data/xml_enum_types.hpp"
#include "xml_node_types.hpp"

/** Limits for what counts as what. stats.xml holds one.  [vtable @ 0x8204C5A4], 0x24 bytes */
struct statsThresholdData : public rage::xmlNodeStruct {
    float m_ballSpin = 0.25f;                   // +0x10  "BallSpin", a hit with less has no spin
    int32_t m_comebackWin = 7;                  // +0x14  "ComebackWin", points behind in a game that is won
    float m_forcedFromTableCenterDist = 0.25f;  // +0x18  "ForcedFromTableCenterDist"
    float m_missedBallDist = 0.0f;              // +0x1C  "MissedBallDist"
    float m_focusMeterFull = 0.5f;              // +0x20  "FocusMeterFull"

    void PostLoadProperties() override;             // [2]  @ 0x82218828
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x82218718
    void AddValues() override;                 // [21] @ 0x82218760
    const char* GetTypeName() const override;       // [22] @ 0x821E1070
};

/** A line of the screen with the statistics.  [vtable @ 0x8204C3A4], 0x34 bytes */
struct listItemData : public rage::xmlNodeStruct {
    class xmlNodeStructColType;

    enum { kColumns = 3 };
    /** listItemData::xmlNodeStructColType */
    enum ColType : int32_t {
        COLUMN_NORMAL = 0,
        COLUMN_HEADING = 1,
        COLUMN_SUBHEADING = 2,
        COLUMN_INACTIVE = 3,
        COLUMN_TYPE_COUNT = 4,
    };
    struct Column {
        char* m_pText = nullptr;            // +0x00  "Text0" and so on, name of a localised text
        int32_t m_type = COLUMN_NORMAL;     // +0x04  "Type0" and so on
    };

    /* A line shows a value if both numbers are set; its texts are used otherwise. */
    int32_t m_groupIndex = -1;           // +0x10  "GroupIndex", one of gdStatsMgr::Group
    int32_t m_itemIndex = -1;           // +0x14  "ItemIndex", the value in the group
    int32_t m_subItemIndex = -1;         // +0x18  "SubItemIndex", not used
    Column m_columns[kColumns];     // +0x1C

    ~listItemData() override;                       // [0]  @ 0x822182F0 (body 0x821E1DC8)
    void PostLoadProperties() override;             // [2]  @ 0x82218440
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x822182A8
    void AddValues() override;                 // [21] @ 0x82218340
    const char* GetTypeName() const override;       // [22] @ 0x821E0F00
};
XML_ENUM_FIELD_TYPE(listItemData::xmlNodeStructColType, g_colTypeFieldType, 4);  // @ 0x825CB668, vtable @ 0x8204C408

/** The whole screen. list.xml holds one.  [vtable @ 0x8204C434], 0x24 bytes */
struct listData : public rage::xmlNodeStruct {
    xmlArray<listItemData*> m_items;        // +0x10
    /* Seconds between two steps while a button is held down. */
    float m_minScrollDelay = 0.0f;          // +0x18  "MinScrollDelay"
    float m_maxScrollDelay = 0.0f;          // +0x1C  "MaxScrollDelay"
    float m_scrollAcceleration = 0.0f;      // +0x20  "ScrollAcceleration"

    ~listData() override {}                         // [0]  @ 0x822184F0
    void PostLoadChildren() override;               // [3]  @ 0x822185E0
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x822184A8
    void AddValues() override;                 // [21] @ 0x82218558
    const char* GetTypeName() const override;       // [22] @ 0x821E0FC0
};
