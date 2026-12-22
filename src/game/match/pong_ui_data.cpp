/**
 * pong_ui_data.cpp — XML-backed data nodes of the credits, front end and dialogs
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 *   creditsData      one block of the credits roll
 *   creditsSettings  scroll tuning
 *   frontendData     front end tuning
 *   dialogData       one dialog entry
 */

#include "pong_ui_data.hpp"

extern void rage_debugLog(const void* fmt, ...);    // @ 0x8240E6D0, no-op in the shipped game

namespace {

enum : uint32_t {
    TYPE_CELL_DATA = 0x825C2BB0,
    TYPE_CREDITS_DATA = 0x825C2BB4,
    TYPE_CREDITS_SETTINGS = 0x825C2BB8,
    TYPE_FRONTEND_DATA = 0x825C2BBC,
    TYPE_DIALOG_DATA = 0x825C2BCC,
};

const int kDialogIdLimit = 210;

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// creditsData
// ─────────────────────────────────────────────────────────────────────────────

/** creditsData::~creditsData @ 0x8240C0B8 | size: 0x68 */
creditsData::~creditsData() {
    if (m_cellCapacity != 0) {
        delete[] m_ppCells;
    }
}

/** creditsData::PostLoadChildren @ 0x8240C188 | size: 0x134 */
void creditsData::PostLoadChildren() {
    uint32_t cellCount = 0;
    for (xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_CELL_DATA)) {
            ++cellCount;
        } else {
            rage_debugLog("unknown node type found in %s node: %s", GetName(), child->GetName());
        }
    }

    m_ppCells = cellCount != 0 ? new xmlDataNode*[cellCount] : nullptr;
    m_cellCapacity = static_cast<uint16_t>(cellCount);

    // m_cellCount is appended to, not reset; the loader starts it at 0.
    for (xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_CELL_DATA)) {
            m_ppCells[m_cellCount++] = child;
        }
    }
}

/** creditsData::IsType @ 0x8240C070 | size: 0x48 */
bool creditsData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CREDITS_DATA);
}

/** creditsData::RegisterFields @ 0x8240C120 | size: 0x64 */
void creditsData::RegisterFields() {
    RegisterSerializedField(this, "NoGap", &m_bNoGap, &g_boolFieldType, 0);
    RegisterSerializedField(this, "Flags", &m_flags, &g_xmlType_Int, 0);
}

/** creditsData::GetTypeName @ 0x8231F358 | size: 0xC */
const char* creditsData::GetTypeName() const {
    return "Credit";
}

// ─────────────────────────────────────────────────────────────────────────────
// creditsSettings
// ─────────────────────────────────────────────────────────────────────────────

/** creditsSettings::IsType @ 0x8240C2C0 | size: 0x48 */
bool creditsSettings::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CREDITS_SETTINGS);
}

/** creditsSettings::RegisterFields @ 0x8240C308 | size: 0x118 */
void creditsSettings::RegisterFields() {
    RegisterSerializedField(this, "OffsetClamp", &m_offsetClamp, &g_floatFieldType, 0);
    RegisterSerializedField(this, "InitialOffset", &m_initialOffset, &g_floatFieldType, 0);
    RegisterSerializedField(this, "InitialSpeed", &m_initialSpeed, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Acceleration", &m_acceleration, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxSpeed", &m_maxSpeed, &g_floatFieldType, 0);
    RegisterSerializedField(this, "GapSize", &m_gapSize, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FontPointSize", &m_fontPointSize, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxStringTableLength", &m_maxStringTableLength, &g_xmlType_Int, 0);
}

/** creditsSettings::GetTypeName @ 0x8231F408 | size: 0xC */
const char* creditsSettings::GetTypeName() const {
    return "Settings";
}

// ─────────────────────────────────────────────────────────────────────────────
// frontendData
// ─────────────────────────────────────────────────────────────────────────────

/** frontendData::IsType @ 0x8240BBF0 | size: 0x48 */
bool frontendData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_FRONTEND_DATA);
}

/** frontendData::RegisterFields @ 0x8240BC38 | size: 0x64 */
void frontendData::RegisterFields() {
    RegisterSerializedField(this, "DrawCharacterStall", &m_drawCharacterStall, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "LockedLevelBlur", &m_lockedLevelBlur, &g_floatFieldType, 0);
}

/** frontendData::GetTypeName @ 0x8231F408, the same function as creditsSettings::GetTypeName */
const char* frontendData::GetTypeName() const {
    return "Settings";
}

// ─────────────────────────────────────────────────────────────────────────────
// dialogData
// ─────────────────────────────────────────────────────────────────────────────

/** dialogData::PostLoadProperties @ 0x8240AF20 | size: 0x6C */
void dialogData::PostLoadProperties() {
    if (m_id <= 0 || m_id >= kDialogIdLimit) {
        rage_debugLog("Invalid dialog ID[%d]", m_id);
    }
    if (m_lineCount < 1) {
        rage_debugLog("Invalid Lines[%d] for dialog[%d]", m_lineCount, m_id);
    }
    xmlDataNode::PostLoadProperties();
}

/** dialogData::IsType @ 0x8240AE68 | size: 0x48 */
bool dialogData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_DIALOG_DATA);
}

/** dialogData::RegisterFields @ 0x8240AEB0 | size: 0x64 */
void dialogData::RegisterFields() {
    RegisterSerializedField(this, "ID", &m_id, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "Lines", &m_lineCount, &g_xmlType_Int, 0);
}

/** dialogData::GetTypeName @ 0x822EC760 | size: 0xC */
const char* dialogData::GetTypeName() const {
    return "Dialog";
}
