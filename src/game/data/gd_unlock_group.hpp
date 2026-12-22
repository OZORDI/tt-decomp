/**
 * gd_unlock_group.hpp — group of unlockable items
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "gd_unlock_data.hpp"
#include "xml_data_node.hpp"

/** One "UnlockGroup" element with its items.  [vtable @ 0x8204AE2C] */
struct gdUnlockGroupData : public xmlDataNode {
    int32_t m_type = -1;            // +0x10  "Type", 0..6
    int32_t m_perUpdateLimit = -1;  // +0x14  "PerUpdateLimit"
    char* m_pPrefix = nullptr;      // +0x18  "Prefix"
    uint8_t m_bNotifyUser = 0;      // +0x1C  "NotifyUser"
    gdUnlockItemData** m_ppItems = nullptr;     // +0x20
    uint16_t m_itemCount = 0;       // +0x24
    uint16_t m_itemCapacity = 0;    // +0x26
    struct {
        void** m_ppBuckets = nullptr;
        uint16_t m_bucketCount = 0;
        uint16_t m_entryCount = 0;
    } m_itemsByName;                // +0x28  atHashMap from item name to item
    int32_t m_updateCounts[4] = {}; // +0x30  unlocked for each controller since the last match began

    ~gdUnlockGroupData() override;                  // [0]  @ 0x82213748
    void PostLoadProperties() override;             // [2]  @ 0x8221C930 (was OnFieldsLoaded)
    void PostLoadChildren() override;               // [3]  @ 0x8221C7C0 (was OnChildrenLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221C6D0
    void RegisterFields() override;                 // [21] @ 0x8221C718
    const char* GetTypeName() const override;       // [22] @ 0x82213680 (was GetKey)

    gdUnlockItemData* FindItem(const char* name) const;     // @ 0x82104510
};

void rage_UntrackMemory(void* pointer);                                         // @ 0x820F8EE8 (was datResourceMgr_RemoveEntry)
