/**
 * gd_itz_data.cpp — how fast the players get "in the zone" (ITZ): itzdata.xml
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_itz_data.hpp"
#include "rage/data/xml_field_types.hpp"
#include "rage/debug_log.h"
#include "rage/fiAssetManager.hpp"

gdITZDataMgr* g_pITZDataMgr = nullptr;  // @ 0x8271A39C

namespace {

float Clamp(float value, float lowest, float highest) {
    const float raised = value - lowest >= 0.0f ? value : lowest;
    return raised - highest >= 0.0f ? highest : raised;
}

const float kLargestChange = 1000.0f;

}  // namespace

/** gdITZData::PostLoadProperties @ 0x822133C8 | size: 0x94. "BaseMaxITZSwingCost" has no limits. */
void gdITZData::PostLoadProperties() {
    m_baseHitDelta = Clamp(m_baseHitDelta, -kLargestChange, kLargestChange);
    m_baseLosePointDelta = Clamp(m_baseLosePointDelta, -kLargestChange, kLargestChange);
    m_baseITZSwingCost = Clamp(m_baseITZSwingCost, 0.0f, kLargestChange);
    m_partialITZMultiplier = Clamp(m_partialITZMultiplier, 0.0f, 1.0f);
    rage::xmlNodeStruct::PostLoadProperties();
}

/** gdITZData::IsType @ 0x82213208 | size: 0x48 */
bool gdITZData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdITZData::AddValues @ 0x82213308 | size: 0xC0 */
void gdITZData::AddValues() {
    RegisterSerializedField(this, "BaseHitDelta", &m_baseHitDelta, &g_floatFieldType, 0);
    RegisterSerializedField(this, "BaseLosePointDelta", &m_baseLosePointDelta, &g_floatFieldType, 0);
    RegisterSerializedField(this, "BaseITZSwingCost", &m_baseITZSwingCost, &g_floatFieldType, 0);
    RegisterSerializedField(this, "BaseMaxITZSwingCost", &m_baseMaxITZSwingCost, &g_floatFieldType, 0);
    RegisterSerializedField(this, "PartialITZMultiplier", &m_partialITZMultiplier, &g_floatFieldType, 0);
}

void gdITZDataMgr::Load() {
    rage_DebugLog("loading ITZ data");
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/itz");
    m_tree.Load("itzdata.xml", 0, 1);
    --g_assetManager.m_folderDepth;
    m_pData = static_cast<gdITZData*>(m_tree.m_pRoot);
    rage_DebugLog("finished loading ITZ data");
}
