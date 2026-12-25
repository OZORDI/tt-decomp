/**
 * gd_ai_logic.cpp — computer player tuning: focus meter and reaction to the score
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_ai_data.hpp"
#include "gd_ai_data_mgr.hpp"
#include "rage/data/xml_field_types.hpp"
#include "rage/debug_log.h"

namespace {

// @ 0x821EDB80
void AllocateList(gdaiComeBackLogic::NodeList& list, uint32_t count) {
    list.m_ppNodes = new gdaiScoreGapNode*[count];
    list.m_capacity = static_cast<uint16_t>(count);
}

// Expanded inline in the original.
void ReserveList(gdaiComeBackLogic::NodeList& list, uint32_t count) {
    if (count != 0) {
        AllocateList(list, count);
    } else {
        list.m_ppNodes = nullptr;
        list.m_capacity = 0;
    }
}

int Distance(int a, int b) {
    return b - a < 0 ? a - b : b - a;
}

void AppendNode(gdaiComeBackLogic::NodeList& list, xmlNode* node, int32_t listIndex) {
    gdaiScoreGapNode* const entry = static_cast<gdaiScoreGapNode*>(node);
    list.m_ppNodes[list.m_count++] = entry;
    entry->m_listIndex = listIndex;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// gdaiMeterLogic
// ─────────────────────────────────────────────────────────────────────────────

/** gdaiMeterLogic::PostLoadProperties @ 0x821E9370 | size: 0x4 */
void gdaiMeterLogic::PostLoadProperties() {
    rage::xmlNodeStruct::PostLoadProperties();
}

/** gdaiMeterLogic::IsType @ 0x821E91C0 | size: 0x48 */
bool gdaiMeterLogic::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdaiMeterLogic::AddValues @ 0x821E92B0 | size: 0xC0 */
void gdaiMeterLogic::AddValues() {
    RegisterSerializedField(this, "Awareness", &m_awareness, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ChargeMeter", &m_chargeMeter, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ConserveMeter", &m_conserveMeter, &g_floatFieldType, 0);
    RegisterSerializedField(this, "DoFocusShot", &m_doFocusShot, &g_floatFieldType, 0);
    RegisterSerializedField(this, "LearningModifier", &m_learningModifier, &g_floatFieldType, 0);
}

/** gdaiMeterLogic::GetTypeName @ 0x821E9208 | size: 0xC */
const char* gdaiMeterLogic::GetTypeName() const {
    return "gdaiMeterLogic";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdaiComeBackLogic
// ─────────────────────────────────────────────────────────────────────────────

/** gdaiComeBackLogic::~gdaiComeBackLogic @ 0x821EA040 | size: 0x88 */
gdaiComeBackLogic::~gdaiComeBackLogic() {
    if (m_deficits.m_capacity != 0) {
        delete[] m_deficits.m_ppNodes;
    }
    if (m_leads.m_capacity != 0) {
        delete[] m_leads.m_ppNodes;
    }
}

/** gdaiComeBackLogic::PostLoadChildren @ 0x821EA1B8 | size: 0x1B0 */
void gdaiComeBackLogic::PostLoadChildren() {
    uint16_t deficitCount = 0;
    uint16_t leadCount = 0;
    for (xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(gdaiDeficit::kTypeId)) {
            ++deficitCount;
        } else if (child->IsType(gdaiLead::kTypeId)) {
            ++leadCount;
        } else {
            rage_DebugLog("unknown node type found in shots.xml: %s", child->GetName());
        }
    }

    ReserveList(m_leads, leadCount);
    ReserveList(m_deficits, deficitCount);

    int32_t deficitIndex = 0;
    int32_t leadIndex = 0;
    for (xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(gdaiDeficit::kTypeId)) {
            AppendNode(m_deficits, child, deficitIndex++);
        } else if (child->IsType(gdaiLead::kTypeId)) {
            AppendNode(m_leads, child, leadIndex++);
        }
    }
}

/** gdaiComeBackLogic::IsType @ 0x821EA0C8 | size: 0x48 */
bool gdaiComeBackLogic::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdaiComeBackLogic::GetTypeName @ 0x821EA110 | size: 0xC */
const char* gdaiComeBackLogic::GetTypeName() const {
    return "gdaiComeBackLogic";
}

/** gdaiComeBackLogic::CreateDefaults @ 0x821EA368 | size: 0x14C */
void gdaiComeBackLogic::CreateDefaults() {
    AllocateList(m_leads, 1);
    AllocateList(m_deficits, 1);
    gdaiScoreGapNode* const deficit = new gdaiDeficit;
    gdaiScoreGapNode* const lead = new gdaiLead;
    m_leads.m_ppNodes[m_leads.m_count++] = lead;
    m_deficits.m_ppNodes[m_deficits.m_count++] = deficit;
}

/**
 * gdaiComeBackLogic::OnScoreChanged @ 0x821EA4B8 | size: 0x1B4
 *
 * Every entry for this change of the gap applies its offset to the difficulty
 * that was chosen, and what the player had learned so far is forgotten.
 */
void gdaiComeBackLogic::OnScoreChanged(int previousOwn, int previousOther, int own, int other) const {
    const int gap = Distance(own, other);
    const int previousGap = Distance(previousOwn, previousOther);
    const NodeList& list = other - own <= 0 ? m_deficits : m_leads;
    gdaiDataMgr* const manager = g_pAIDataMgr;
    for (int i = 0; i < list.m_count; ++i) {
        const gdaiScoreGapNode* const entry = list.m_ppNodes[i];
        if (entry->m_previousGap == previousGap && entry->m_currentGap == gap) {
            manager->SetDifficultyOffset(entry->m_difficultyOffset);
        }
    }
}
