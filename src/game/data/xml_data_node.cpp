/**
 * xml_data_node.cpp — base class of the game data read from XML
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "xml_data_node.hpp"

#include <cstring>
#include <strings.h>

#include "rage/data/serialized_fields.hpp"
#include "rage/memory/alternate_allocator.hpp"

extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

namespace {

constexpr int kValueTextSize = 0x400;

/** The text of the last property that was asked for. @ 0x8271ACD0, extent not known */
char s_valueText[kValueTextSize + 0x100];

}  // namespace

/** xmlNodeStruct::PreLoadProperties @ 0x821A88D0 | size: 0x10 */
void rage::xmlNodeStruct::PreLoadProperties() {
    RegisterFields();
}

/** xmlNodeStruct::PostLoadProperties @ 0x821A8988 | size: 0xB0 */
void rage::xmlNodeStruct::PostLoadProperties() {
    ClearSerializedFields();
}

/** xmlNodeStruct::PreSave @ 0x821A88E0 | size: 0xA4 */
void rage::xmlNodeStruct::PreSave() {
    AlternateAllocatorScope alternateAllocator;
    RegisterFields();
}

/** xmlNodeStruct::PostSave @ 0x821A8988, the same code as PostLoadProperties */
void rage::xmlNodeStruct::PostSave() {
    ClearSerializedFields();
}

/** xmlNodeStruct::GetNumProperties @ 0x821A9020 | size: 0x14 */
int rage::xmlNodeStruct::GetNumProperties() const {
    return g_serializedFields.m_count + 1;
}

/** xmlNodeStruct::GetPropertyName @ 0x821A9038 | size: 0x30 */
const char* rage::xmlNodeStruct::GetPropertyName(int index) const {
    return index == 0 ? GetTypeName() : g_serializedFields.m_pEntries[index - 1].m_pName;
}

/** xmlNodeStruct::GetPropertyValue @ 0x821A9068 | size: 0xDC — valid until the next call. */
const char* rage::xmlNodeStruct::GetPropertyValue(int index) const {
    if (index == 0) {
        return nullptr;
    }
    const SerializedField& field = g_serializedFields.m_pEntries[index - 1];
    field.m_pType->Save(s_valueText, field.m_pField);
    if (static_cast<int>(strlen(s_valueText)) > kValueTextSize) {
        rage_DebugLog("xmlNodeStruct::SavePropertyValue just trashed memory writing '%s' "
                      "(buffer capacity=%d, strlen=%d)",
                      s_valueText, kValueTextSize, static_cast<int>(strlen(s_valueText)));
    }
    return s_valueText;
}

/** xmlNodeStruct::SetPropertyValue @ 0x821A9148 | size: 0x94 — unknown names are ignored. */
void rage::xmlNodeStruct::SetPropertyValue(const char* name, const char* value) {
    for (int i = 0; i < g_serializedFields.m_count; ++i) {
        const SerializedField& field = g_serializedFields.m_pEntries[i];
        if (strcasecmp(field.m_pName, name) == 0) {
            field.m_pType->Load(field.m_pField, value);
            return;
        }
    }
}

/** xmlNodeStruct::IsType @ 0x821A8898 | size: 0x38 */
bool rage::xmlNodeStruct::IsType(uint32_t typeId) const {
    return typeId == TYPE_XML_NODE_BASE_A || typeId == TYPE_XML_NODE_BASE_B;
}
