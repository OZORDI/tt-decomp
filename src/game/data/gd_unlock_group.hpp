/**
 * gd_unlock_group.hpp — group of unlockable items
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/data/xml_enum_types.hpp"
#include "gd_unlock_data.hpp"
#include "rage/at_map.hpp"
#include "xml_data_node.hpp"

/** One "UnlockGroup" element with its items.  [vtable @ 0x8204AE2C] */
struct gdUnlockGroupData : public rage::xmlNodeStruct {
    class xmlNodeStructGroupType;

    int32_t m_type = -1;            // +0x10  "Type", 0..6
    int32_t m_perUpdateLimit = -1;  // +0x14  "PerUpdateLimit"
    char* m_pPrefix = nullptr;      // +0x18  "Prefix"
    uint8_t m_bNotifyUser = 0;      // +0x1C  "NotifyUser"
    gdUnlockItemData** m_ppItems = nullptr;     // +0x20
    uint16_t m_itemCount = 0;       // +0x24
    uint16_t m_itemCapacity = 0;    // +0x26
    rage::atMap<const char*, gdUnlockItemData*> m_itemsByName;   // +0x28
    int32_t m_updateCounts[4] = {}; // +0x30  unlocked for each controller since the last match began

    ~gdUnlockGroupData() override;                  // [0]  @ 0x82213748
    void PostLoadProperties() override;             // [2]  @ 0x8221C930
    void PostLoadChildren() override;               // [3]  @ 0x8221C7C0
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221C6D0
    void AddValues() override;                 // [21] @ 0x8221C718
    const char* GetTypeName() const override;       // [22] @ 0x82213680

    gdUnlockItemData* FindItem(const char* name) const;     // @ 0x82104510
};
XML_ENUM_FIELD_TYPE(gdUnlockGroupData::xmlNodeStructGroupType, g_unlockGroupFieldType, 7);  // @ 0x825CB688, vtable @ 0x8204CCFC
