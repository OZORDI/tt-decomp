/**
 * gd_ai_logic.cpp — computer player tuning: focus meter and reaction to the score
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_ai_data.hpp"

extern void rage_debugLog(const void* fmt, ...);        // @ 0x8240E6D0, no-op in the shipped game

namespace {

enum : uint32_t {
    TYPE_AI_METER_LOGIC = 0x825C60B4,
    TYPE_AI_COME_BACK_LOGIC = 0x825C60C8,
    TYPE_AI_DEFICIT = 0x825C60CC,
    TYPE_AI_LEAD = 0x825C60D0,
};

// @ 0x821EDB80, only called for a count above zero.
void AllocateList(gdaiComeBackLogic::NodeList& list, uint16_t count) {
    list.m_ppNodes = count != 0 ? new gdaiScoreGapNode*[count] : nullptr;
    list.m_capacity = count;
}

void AppendNode(gdaiComeBackLogic::NodeList& list, xmlDataNode* node, int32_t listIndex) {
    gdaiScoreGapNode* const entry = static_cast<gdaiScoreGapNode*>(node);
    list.m_ppNodes[list.m_count++] = entry;
    entry->m_listIndex = listIndex;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// gdaiMeterLogic
// ─────────────────────────────────────────────────────────────────────────────

/** gdaiMeterLogic::IsType @ 0x821E91C0 | size: 0x48 */
bool gdaiMeterLogic::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_AI_METER_LOGIC);
}

/** gdaiMeterLogic::RegisterFields @ 0x821E92B0 | size: 0xC0 */
void gdaiMeterLogic::RegisterFields() {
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
    for (xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_AI_DEFICIT)) {
            ++deficitCount;
        } else if (child->IsType(TYPE_AI_LEAD)) {
            ++leadCount;
        } else {
            rage_debugLog("unknown node type found in shots.xml: %s", child->GetName());
        }
    }

    AllocateList(m_leads, leadCount);
    AllocateList(m_deficits, deficitCount);

    int32_t deficitIndex = 0;
    int32_t leadIndex = 0;
    for (xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_AI_DEFICIT)) {
            AppendNode(m_deficits, child, deficitIndex++);
        } else if (child->IsType(TYPE_AI_LEAD)) {
            AppendNode(m_leads, child, leadIndex++);
        }
    }
}

/** gdaiComeBackLogic::IsType @ 0x821EA0C8 | size: 0x48 */
bool gdaiComeBackLogic::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_AI_COME_BACK_LOGIC);
}

/** gdaiComeBackLogic::GetTypeName @ 0x821EA110 | size: 0xC */
const char* gdaiComeBackLogic::GetTypeName() const {
    return "gdaiComeBackLogic";
}
