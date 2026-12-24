/**
 * gd_stats_data.cpp — settings of the statistics, read from XML
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_stats_data.hpp"

#include <cstdio>

#include "xml_enum_types.hpp"

extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

namespace {

enum : uint32_t {
    TYPE_STATS_THRESHOLDS = 0x825C5B48,
    TYPE_LIST_ITEM = 0x825C5B4C,
    TYPE_LIST = 0x825C5B50,
};

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// statsThresholdData
// ─────────────────────────────────────────────────────────────────────────────

/** statsThresholdData::PostLoadProperties @ 0x82218828 | size: 0x110 */
void statsThresholdData::PostLoadProperties() {
    if (m_ballSpin < 0.0f) {
        rage_DebugLog("Incorrect BallSpin[%.2f], setting to default", m_ballSpin);
        m_ballSpin = 0.25f;
    }
    if (m_comebackWin < 0) {
        rage_DebugLog("Incorrect ComebackWin[%d]", m_comebackWin);
        m_comebackWin = 7;
    }
    if (m_forcedFromTableCenterDist < 0.0f) {
        rage_DebugLog("Incorrect ForcedFromTableCenterDist[%.2f]", m_forcedFromTableCenterDist);
        m_forcedFromTableCenterDist = 0.25f;
    }
    if (m_missedBallDist < 0.0f) {
        rage_DebugLog("Incorrect MissedBallDist[%.2f]", m_missedBallDist);
        m_missedBallDist = 0.0f;
    }
    if (m_focusMeterFull < 0.0f) {
        rage_DebugLog("Incorrect FocusMeterFull[%.2f]", m_focusMeterFull);
        m_focusMeterFull = 0.5f;
    }
    xmlDataNode::PostLoadProperties();
}

/** statsThresholdData::IsType @ 0x82218718 | size: 0x48 */
bool statsThresholdData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_STATS_THRESHOLDS);
}

/** statsThresholdData::RegisterFields @ 0x82218760 | size: 0xC8 */
void statsThresholdData::RegisterFields() {
    RegisterSerializedField(this, "BallSpin", &m_ballSpin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ComebackWin", &m_comebackWin, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "ForcedFromTableCenterDist", &m_forcedFromTableCenterDist, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MissedBallDist", &m_missedBallDist, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FocusMeterFull", &m_focusMeterFull, &g_floatFieldType, 0);
}

/** statsThresholdData::GetTypeName @ 0x821E1070 | size: 0xC */
const char* statsThresholdData::GetTypeName() const {
    return "Thresholds";
}

// ─────────────────────────────────────────────────────────────────────────────
// listItemData
// ─────────────────────────────────────────────────────────────────────────────

/** listItemData::~listItemData @ 0x821E1DC8 | size: 0x78 */
listItemData::~listItemData() {
    for (int i = kColumns - 1; i >= 0; --i) {
        rage_free(m_columns[i].m_pText);
    }
}

/** listItemData::PostLoadProperties @ 0x82218440 | size: 0x68 */
void listItemData::PostLoadProperties() {
    for (Column& column : m_columns) {
        if (column.m_type < 0 || column.m_type >= COLUMN_TYPE_COUNT) {
            rage_DebugLog("Invalid column type found[ %d ], using default[ %d ]", column.m_type, COLUMN_NORMAL);
            column.m_type = COLUMN_NORMAL;
        }
    }
    xmlDataNode::PostLoadProperties();
}

/** listItemData::IsType @ 0x822182A8 | size: 0x48 */
bool listItemData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_LIST_ITEM);
}

/** listItemData::RegisterFields @ 0x82218340 | size: 0x100 */
void listItemData::RegisterFields() {
    RegisterSerializedField(this, "GroupIndex", &m_group, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "ItemIndex", &m_value, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "SubItemIndex", &m_subItem, &g_xmlType_Int, 0);
    for (int i = 0; i < kColumns; ++i) {
        char name[0x20];
        snprintf(name, sizeof(name), "Text%d", i);
        RegisterSerializedField(this, name, &m_columns[i].m_pText, &g_stringFieldType, 0);
        snprintf(name, sizeof(name), "Type%d", i);
        RegisterSerializedField(this, name, &m_columns[i].m_type, &g_colTypeFieldType, 0);
    }
}

/** listItemData::GetTypeName @ 0x821E0F00 | size: 0xC */
const char* listItemData::GetTypeName() const {
    return "Item";
}

// ─────────────────────────────────────────────────────────────────────────────
// listData
// ─────────────────────────────────────────────────────────────────────────────

/** listData::PostLoadChildren @ 0x822185E0 | size: 0x138 */
void listData::PostLoadChildren() {
    int itemCount = 0;
    for (xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_LIST_ITEM)) {
            ++itemCount;
        } else {
            const char* const childName = child->GetName();
            rage_DebugLog("unknown node type found in %s node: %s", GetName(), childName);
        }
    }

    m_items.Allocate(itemCount);
    for (xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_LIST_ITEM)) {
            m_items.Append(static_cast<listItemData*>(child));
        }
    }
}

/** listData::IsType @ 0x822184A8 | size: 0x48 */
bool listData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_LIST);
}

/** listData::RegisterFields @ 0x82218558 | size: 0x88 */
void listData::RegisterFields() {
    RegisterSerializedField(this, "MinScrollDelay", &m_minScrollDelay, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxScrollDelay", &m_maxScrollDelay, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ScrollAcceleration", &m_scrollAcceleration, &g_floatFieldType, 0);
}

/** listData::GetTypeName @ 0x821E0FC0 | size: 0xC */
const char* listData::GetTypeName() const {
    return "List";
}
