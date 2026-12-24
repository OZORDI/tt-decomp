/**
 * gd_unlock_group.cpp — unlock groups
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_unlock_group.hpp"
#include "xml_enum_types.hpp"

extern "C" void rage_DebugLog(const char* format, ...);        // @ 0x8240E6D0, no-op in the shipped game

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
    m_itemsByName.Clear();
    if (m_itemCapacity != 0) {
        delete[] m_ppItems;
    }
    ::operator delete(m_pPrefix);
}

/** gdUnlockGroupData::PostLoadProperties @ 0x8221C930 | size: 0x50 */
void gdUnlockGroupData::PostLoadProperties() {
    if (m_type < 0 || m_type >= kUnlockGroupTypeCount) {
        rage_DebugLog("Invalid group type found: %d", m_type);
    }
    xmlDataNode::PostLoadProperties();
}

/** gdUnlockGroupData::PostLoadChildren @ 0x8221C7C0 | size: 0x170 */
void gdUnlockGroupData::PostLoadChildren() {
    uint16_t itemCount = 0;
    for (xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_UNLOCK_ITEM_DATA)) {
            ++itemCount;
        } else {
            rage_DebugLog("unknown node type found in %s node: %s", GetName(), child->GetName());
        }
    }

    m_ppItems = itemCount != 0 ? new gdUnlockItemData*[itemCount] : nullptr;
    m_itemCapacity = itemCount;
    m_itemsByName.AllocateBuckets(atHashMap_ChooseBucketCount(itemCount));

    for (xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_UNLOCK_ITEM_DATA)) {
            gdUnlockItemData* const item = static_cast<gdUnlockItemData*>(child);
            m_ppItems[m_itemCount++] = item;
            m_itemsByName.Insert(item->m_pName, item);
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
