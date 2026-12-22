/**
 * gd_unlock_group.hpp — group of unlockable items
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "xml_data_node.hpp"

/** The part of gdUnlockItemData used by its group. */
struct gdUnlockItemNode : public xmlDataNode {
    const char* m_pName;            // +0x10  key in the group's map
};

/** One "UnlockGroup" element with its items.  [vtable @ 0x8204AE2C] */
struct gdUnlockGroupData : public xmlDataNode {
    int32_t m_type;                 // +0x10  "Type", 0..6
    int32_t m_perUpdateLimit;       // +0x14  "PerUpdateLimit"
    char* m_pPrefix;                // +0x18  "Prefix"
    uint8_t m_bNotifyUser;          // +0x1C  "NotifyUser"
    gdUnlockItemNode** m_ppItems;   // +0x20
    uint16_t m_itemCount;           // +0x24
    uint16_t m_itemCapacity;        // +0x26
    struct {
        void** m_ppBuckets;
        uint16_t m_bucketCount;
        uint16_t m_entryCount;
    } m_itemsByName;                // +0x28  atHashMap from item name to item

    ~gdUnlockGroupData() override;                  // [0]  @ 0x82213748
    void PostLoadProperties() override;             // [2]  @ 0x8221C930 (was OnFieldsLoaded)
    void PostLoadChildren() override;               // [3]  @ 0x8221C7C0 (was OnChildrenLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221C6D0
    void RegisterFields() override;                 // [21] @ 0x8221C718
    const char* GetTypeName() const override;       // [22] @ 0x82213680 (was GetKey)
};

void rage_UntrackMemory(void* pointer);                                         // @ 0x820F8EE8 (was datResourceMgr_RemoveEntry)
