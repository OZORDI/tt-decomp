/**
 * gd_itz_data.cpp — how fast the players get "in the zone" (ITZ): itzdata.xml
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_itz_data.hpp"

// Asset path stack: folder names of 0x80 bytes each, then the current depth.
struct fiAssetManager {
    char m_folders[12][0x80];
    int32_t m_folderDepth;                              // +0x600
};

extern fiAssetManager g_assetManager;                   // @ 0x825D0080

extern void fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder);  // @ 0x822E2E60
extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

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
    m_baseSwingCost = Clamp(m_baseSwingCost, 0.0f, kLargestChange);
    m_partialMultiplier = Clamp(m_partialMultiplier, 0.0f, 1.0f);
    xmlDataNode::PostLoadProperties();
}

/** gdITZData::IsType @ 0x82213208 | size: 0x48 */
bool gdITZData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdITZData::RegisterFields @ 0x82213308 | size: 0xC0 */
void gdITZData::RegisterFields() {
    RegisterSerializedField(this, "BaseHitDelta", &m_baseHitDelta, &g_floatFieldType, 0);
    RegisterSerializedField(this, "BaseLosePointDelta", &m_baseLosePointDelta, &g_floatFieldType, 0);
    RegisterSerializedField(this, "BaseITZSwingCost", &m_baseSwingCost, &g_floatFieldType, 0);
    RegisterSerializedField(this, "BaseMaxITZSwingCost", &m_baseMaxSwingCost, &g_floatFieldType, 0);
    RegisterSerializedField(this, "PartialITZMultiplier", &m_partialMultiplier, &g_floatFieldType, 0);
}

void gdITZDataMgr::Load() {
    rage_debugLog("loading ITZ data");
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/itz");
    m_tree.Load("itzdata.xml", 0, 1);
    --g_assetManager.m_folderDepth;
    m_pData = static_cast<gdITZData*>(m_tree.m_pRoot);
    rage_debugLog("finished loading ITZ data");
}
