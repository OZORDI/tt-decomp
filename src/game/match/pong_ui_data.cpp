/**
 * pong_ui_data.cpp — XML-backed data nodes of the credits, front end and dialogs
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 *   fontData         a font of the credits
 *   cellData         one text of the credits
 *   creditsData      one block of the credits roll
 *   creditsSettings  scroll tuning
 *   frontendData     front end tuning
 *   dialogData       one dialog entry
 */

#include "pong_ui_data.hpp"

#include <cstring>

#include "../data/xml_enum_types.hpp"

extern "C" void rage_DebugLog(const char* format, ...);    // @ 0x8240E6D0, no-op in the shipped game

namespace {

enum : uint32_t {
    TYPE_FONT_DATA = 0x825C2BAC,
    TYPE_CELL_DATA = 0x825C2BB0,
    TYPE_CREDITS_DATA = 0x825C2BB4,
    TYPE_CREDITS_SETTINGS = 0x825C2BB8,
    TYPE_FRONTEND_DATA = 0x825C2BBC,
    TYPE_DIALOG_DATA = 0x825C2BCC,
};

const int kDialogIdLimit = 210;

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// fontData
// ─────────────────────────────────────────────────────────────────────────────

/** fontData::~fontData @ 0x821D05D8, shared with other nodes that own one string */
fontData::~fontData() {
    rage_free(m_pFontName);
}

/** fontData::PostLoadProperties @ 0x8240BDF0 | size: 0xC8 */
void fontData::PostLoadProperties() {
    if (m_pFontName == nullptr) {
        rage_DebugLog("You must specify a name for each font");
    }
    if (m_defaultAlignment < 0 || m_defaultAlignment >= xmlNodeStructAlignmentType::kCount) {
        rage_DebugLog("Invalid alignment found: %d, using default: %d", m_defaultAlignment, 0);
        m_defaultAlignment = 0;
    }
    if (m_face < 0 || m_face >= xmlNodeStructFaceType::kCount) {
        rage_DebugLog("Invalid face type found: %d, using default: %d", m_face, 0);
        m_face = 0;
    }
    if (m_scale <= 0) {
        rage_DebugLog("Invalid scale found: %d, using default", m_scale, 100);
        m_scale = 100;
    }
    xmlDataNode::PostLoadProperties();
}

/** fontData::IsType @ 0x8240BCC0 | size: 0x48 */
bool fontData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_FONT_DATA);
}

/** fontData::RegisterFields @ 0x8240BD08 | size: 0xE8 */
void fontData::RegisterFields() {
    RegisterSerializedField(this, "Name", &m_pFontName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "Face", &m_face, &g_faceFieldType, 0);
    RegisterSerializedField(this, "Indent", &m_indent, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "Scale", &m_scale, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "Color", &m_color, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "DefaultAlign", &m_defaultAlignment, &g_alignmentFieldType, 0);
}

/** fontData::GetTypeName @ 0x8231F1F8 | size: 0xC */
const char* fontData::GetTypeName() const {
    return "Font";
}

// ─────────────────────────────────────────────────────────────────────────────
// cellData
// ─────────────────────────────────────────────────────────────────────────────

/** cellData::~cellData @ 0x8240F9A0 | size: 0x68 */
cellData::~cellData() {
    rage_free(m_pFontName);
    rage_free(m_pText);
}

/** cellData::PostLoadProperties @ 0x8240BFB0 | size: 0xC0 — drops the line feeds; the movie wants only 0x0D. */
void cellData::PostLoadProperties() {
    if (m_pText != nullptr && !m_bIsStringId) {
        const int size = static_cast<int>(strlen(m_pText)) + 1;
        char* const text = new char[size];
        char* end = text;
        for (int i = 0; i < size; ++i) {
            if (m_pText[i] != '\n') {
                *end++ = m_pText[i];
            }
        }
        char* const copy = rage_strDuplicate(text);
        rage_free(m_pText);
        m_pText = copy;
        delete[] text;
    }
    xmlDataNode::PostLoadProperties();
}

/** cellData::IsType @ 0x8240BEB8 | size: 0x48 */
bool cellData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CELL_DATA);
}

/** cellData::RegisterFields @ 0x8240BF00 | size: 0xB0 */
void cellData::RegisterFields() {
    RegisterSerializedField(this, "Text", &m_pText, &g_stringFieldType, 0);
    RegisterSerializedField(this, "Font", &m_pFontName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "Align", &m_alignment, &g_alignmentFieldType, 0);
    RegisterSerializedField(this, "StringTableizeMe", &m_bIsStringId, &g_boolFieldType, 0);
}

/** cellData::GetTypeName @ 0x8231F2A8 | size: 0xC */
const char* cellData::GetTypeName() const {
    return "Cell";
}

// ─────────────────────────────────────────────────────────────────────────────
// creditsData
// ─────────────────────────────────────────────────────────────────────────────

/** creditsData::~creditsData @ 0x8240C0B8 | size: 0x68 */
creditsData::~creditsData() {}

/** creditsData::PostLoadChildren @ 0x8240C188 | size: 0x134 */
void creditsData::PostLoadChildren() {
    int cellCount = 0;
    for (xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_CELL_DATA)) {
            ++cellCount;
        } else {
            const char* const childName = child->GetName();
            rage_DebugLog("unknown node type found in %s node: %s", GetName(), childName);
        }
    }

    m_cells.Allocate(cellCount);
    for (xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_CELL_DATA)) {
            m_cells.Append(static_cast<cellData*>(child));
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
        rage_DebugLog("Invalid dialog ID[%d]", m_id);
    }
    if (m_lineCount < 1) {
        rage_DebugLog("Invalid Lines[%d] for dialog[%d]", m_lineCount, m_id);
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
