/**
 * gd_data.cpp — unlock groups and the resource memory registry
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The statistics groups that used to be here are in data/gd_stats.cpp.
 */

#include "data/gd_unlock_group.hpp"

#include "globals.h"

extern void rage_debugLog(const void* fmt, ...);        // @ 0x8240E6D0, no-op in the shipped game

// Hash map from string to pointer, see src/rage/data/at_types.cpp.
extern "C" void atHashMap_Clear(void* map);                             // @ 0x8234C0E0
extern "C" void atHashMap_Init(void* map, uint16_t bucketCount);        // @ 0x8221CAB8
extern "C" uint16_t atHashMap_ChooseBucketCount(uint16_t entryCount);   // @ 0x8223A710
extern "C" void atHashMap_Insert(void* map, const char* key, void* const* value);   // @ 0x8221C980

extern void* g_unlockGroupFieldType;                    // @ 0x825CB688  enumeration of group types

namespace {

enum : uint32_t {
    TYPE_UNLOCK_GROUP_DATA = 0x825C5A60,
    TYPE_UNLOCK_ITEM_DATA = 0x825C5A40,
};

const int kUnlockGroupTypeCount = 7;

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// gdUnlockGroupData
// ─────────────────────────────────────────────────────────────────────────────

/** gdUnlockGroupData::~gdUnlockGroupData @ 0x82213748 | size: 0x78 */
gdUnlockGroupData::~gdUnlockGroupData() {
    atHashMap_Clear(&m_itemsByName);
    if (m_itemCapacity != 0) {
        delete[] m_ppItems;
    }
    ::operator delete(m_pPrefix);
}

/** gdUnlockGroupData::PostLoadProperties @ 0x8221C930 | size: 0x50 */
void gdUnlockGroupData::PostLoadProperties() {
    if (m_type < 0 || m_type >= kUnlockGroupTypeCount) {
        rage_debugLog("Invalid group type found: %d", m_type);
    }
    xmlDataNode::PostLoadProperties();
}

/** gdUnlockGroupData::PostLoadChildren @ 0x8221C7C0 | size: 0x170 */
void gdUnlockGroupData::PostLoadChildren() {
    uint16_t itemCount = 0;
    for (xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_UNLOCK_ITEM_DATA)) {
            ++itemCount;
        } else {
            rage_debugLog("unknown node type found in %s node: %s", GetName(), child->GetName());
        }
    }

    m_ppItems = itemCount != 0 ? new gdUnlockItemData*[itemCount] : nullptr;
    m_itemCapacity = itemCount;
    atHashMap_Init(&m_itemsByName, atHashMap_ChooseBucketCount(itemCount));

    for (xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_UNLOCK_ITEM_DATA)) {
            gdUnlockItemData* const item = static_cast<gdUnlockItemData*>(child);
            m_ppItems[m_itemCount++] = item;
            void* const value = item;
            atHashMap_Insert(&m_itemsByName, item->m_pName, &value);
        }
    }
}

/** gdUnlockGroupData::IsType @ 0x8221C6D0 | size: 0x48 */
bool gdUnlockGroupData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_UNLOCK_GROUP_DATA);
}

/** gdUnlockGroupData::RegisterFields @ 0x8221C718 | size: 0xA4 */
void gdUnlockGroupData::RegisterFields() {
    RegisterSerializedField(this, "Type", &m_type, &g_unlockGroupFieldType, 0);
    RegisterSerializedField(this, "PerUpdateLimit", &m_perUpdateLimit, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "Prefix", &m_pPrefix, &g_stringFieldType, 0);
    RegisterSerializedField(this, "NotifyUser", &m_bNotifyUser, &g_boolFieldType, 0);
}

/** gdUnlockGroupData::GetTypeName @ 0x82213680 | size: 0xC */
const char* gdUnlockGroupData::GetTypeName() const {
    return "UnlockGroup";
}

// ─────────────────────────────────────────────────────────────────────────────
// Resource memory registry (g_templateRegistry @ 0x82607C40)
//
// A sorted list of address ranges that belong to loaded resource files. Code
// that frees a pointer asks it first, because memory inside a resource must
// not go back to the heap.
// ─────────────────────────────────────────────────────────────────────────────

/**
 * game_94F0 @ 0x820F94F0 | size: 0xA4
 *
 * Index of the entry whose range field1..field2 covers range[0]..range[1], or
 * -1.
 */
int32_t game_94F0(const TemplateRegistry* registry, const uint32_t* range) {
    int32_t low = 0;
    int32_t high = static_cast<int32_t>(registry->count) - 1;
    if (high < 0) {
        return -1;
    }

    do {
        const int32_t middle = (low + high) >> 1;
        const TemplateRegistryEntry& entry = registry->entries[middle];
        if (range[0] >= entry.field1 && range[1] <= entry.field2) {
            return middle;
        }
        if (range[1] < entry.field1) {
            high = middle - 1;
        } else {
            low = middle + 1;
        }
    } while (low <= high);
    return -1;
}

/**
 * rage_UntrackMemory @ 0x820F8EE8 (was datResourceMgr_RemoveEntry) | size: 0xC8
 *
 * Drops the range that contains the pointer. Called UntrackMemory in the
 * original's own message. Without a match the original goes on with index -1,
 * which moves the whole list down by one and overwrites the eight bytes in
 * front of it; that part is left out here.
 */
void rage_UntrackMemory(void* pointer) {
    TemplateRegistry* const registry = &g_templateRegistry;
    const uint32_t address = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
    const uint32_t range[2] = { address, address };

    const int32_t index = game_94F0(registry, range);
    if (index == -1) {
        rage_debugLog("Invalid pointer passed to UntrackMemory");
        return;
    }

    for (uint32_t i = index; i + 1 < registry->count; ++i) {
        registry->entries[i] = registry->entries[i + 1];
    }
    --registry->count;
}
