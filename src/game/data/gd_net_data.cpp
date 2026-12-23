/**
 * gd_net_data.cpp — the nets of the tables and the props of the players
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_net_data.hpp"

#include "game/table_dims.hpp"
#include "gd_game_data.hpp"
#include "gd_level_data.hpp"
#include "xml_enum_types.hpp"

extern gdGameData* g_pGameData;                         // @ 0x825EAB28
extern pongTableDims* g_pGlobalClock;                   // @ 0x8271A304
extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

namespace {

enum : uint32_t {
    TYPE_ASSET = 0x825C5C7C,
    TYPE_PROP = 0x825C5DE4,
    TYPE_NET = 0x825C5F88,
};
const int kGrowAssetsBy = 8;

/** Lists the elements of one type. */
void CollectAssets(gdAssetDataFile& file, uint32_t typeId) {
    for (xmlNode* node = file.m_tree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(typeId)) {
            gdAssetData* const asset = static_cast<gdAssetData*>(node);     // a dynamic_cast in the original
            file.m_assets.Append(kGrowAssetsBy) = asset;
        }
    }
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Nets
// ─────────────────────────────────────────────────────────────────────────────

/** gdNetData::gdNetData @ 0x821EFEC8 | size: 0xFC */
gdNetData::gdNetData() {
    m_upperLeft.x = 0.886f;
    m_upperLeft.y = 0.915f;
    m_upperLeft.z = 0.0f;
    m_lowerRight.x = -0.886f;
    m_lowerRight.y = 0.755f;
    m_lowerRight.z = 0.0f;
    m_initialDampVector.x = 0.1f;
    m_initialDampVector.y = 0.1f;
    m_initialDampVector.z = 1.0f;
}

/** gdNetData::IsType @ 0x821EFFC8 | size: 0x58 */
bool gdNetData::IsType(uint32_t typeId) const {
    return typeId == TYPE_NET || IsTypeOrBase(typeId, TYPE_ASSET);
}

/** gdNetData::GetTypeName @ 0x821F0020 | size: 0xC */
const char* gdNetData::GetTypeName() const {
    return "gdNetData";
}

/** gdNetData::RegisterFields @ 0x821F0098 | size: 0x168 */
void gdNetData::RegisterFields() {
    gdAssetData::RegisterFields();
    RegisterSerializedField(this, "NetConstraints", m_constraints, &g_vector4FieldType, 0);
    RegisterSerializedField(this, "NetUpperLeft", &m_upperLeft, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "NetLowerRight", &m_lowerRight, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "NetInitialImpact", &m_initialImpact, &g_floatFieldType, 0);
    RegisterSerializedField(this, "NetSwingFrequency", &m_swingFrequency, &g_floatFieldType, 0);
    RegisterSerializedField(this, "NetInitialDampVector", &m_initialDampVector, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "NetLooseSize", m_looseSize, &g_vec2FieldType, 0);
    RegisterSerializedField(this, "NetImpactTowardsCenterRate", &m_impactTowardsCenterRate, &g_floatFieldType, 0);
    RegisterSerializedField(this, "NetDampening", &m_dampening, &g_floatFieldType, 0);
    RegisterSerializedField(this, "NetBallFriction", &m_ballFriction, &g_floatFieldType, 0);
    RegisterSerializedField(this, "NetBallElasticity", &m_ballElasticity, &g_floatFieldType, 0);
}

/** gdNetDataFile::AddNodeTypes @ 0x821F0260 | size: 0x78 */
void gdNetDataFile::AddNodeTypes() {
    gdAssetDataFile::AddNodeTypes();
    m_tree.AddNodeType<gdNetData>("gdNetData");    // creator @ 0x821F0030
}

/** gdNetDataFile::OnLoaded @ 0x821F02D8 | size: 0x98. Adds in 0x821F0578, a copy of atArray::Append. */
void gdNetDataFile::OnLoaded() {
    CollectAssets(*this, TYPE_NET);
}

/** gdNetDataMgr::Init @ 0x821F0370 | size: 0x8C */
void gdNetDataMgr::Init() {
    m_folder = "tune/tables";
    m_name = "net";
    m_extension = "xml";
    m_bIsInitialized = true;
}

/** gdNetDataMgr::Shutdown @ 0x821F0400 | size: 0x10 */
void gdNetDataMgr::Shutdown() {
    m_bIsInitialized = false;
}

/** gdNetDataMgr::SelectNet @ 0x821F0410 | size: 0xB8 */
void gdNetDataMgr::SelectNet() const {
    const char* const tableName = g_pLevelDataManager->GetLevel(g_pGameData->m_level)->m_pTableName;
    const AssetId id = g_pNetDataMgr->FindAsset(tableName);
    if (static_cast<int32_t>(id) >= 0) {
        gdAssetData* const asset = g_pNetDataMgr->GetAsset(id);
        g_pGlobalClock->m_pNet = static_cast<const gdNetData*>(asset);      // a dynamic_cast in the original
    } else {
        rage_debugLog("Net data for table: %s is missing! Update tune/tables/net.xml to include this!",
                      g_pLevelDataManager->GetLevel(g_pGameData->m_level)->m_pTableName);
    }
}

/** gdNetDataMgr::CreateFile @ 0x821F04C8 | size: 0xAC */
gdAssetDataFile* gdNetDataMgr::CreateFile() {
    return new gdNetDataFile;
}

// ─────────────────────────────────────────────────────────────────────────────
// Props
// ─────────────────────────────────────────────────────────────────────────────

/** gdPropData::IsType @ 0x82211380 | size: 0x58 */
bool gdPropData::IsType(uint32_t typeId) const {
    return typeId == TYPE_PROP || IsTypeOrBase(typeId, TYPE_ASSET);
}

/** gdPropData::GetTypeName @ 0x822113D8 | size: 0xC */
const char* gdPropData::GetTypeName() const {
    return "gdPropData";
}

/** gdPropData::RegisterFields @ 0x82211478 | size: 0x4C */
void gdPropData::RegisterFields() {
    gdAssetData::RegisterFields();
    RegisterSerializedField(this, "PropType", &m_propType, &g_propTypeFieldType, 0);
}

/** gdPropDataFile::AddNodeTypes @ 0x82211528 | size: 0x78 */
void gdPropDataFile::AddNodeTypes() {
    gdAssetDataFile::AddNodeTypes();
    m_tree.AddNodeType<gdPropData>("gdPropData");  // creator @ 0x822113E8
}

/** gdPropDataFile::OnLoaded @ 0x822115A0 | size: 0x98 */
void gdPropDataFile::OnLoaded() {
    CollectAssets(*this, TYPE_PROP);
}

/** gdPropDataMgr::Init @ 0x82211638 | size: 0x74 */
void gdPropDataMgr::Init() {
    m_folder = "props";
    m_name = "props";
    m_extension = "xml";
    m_bIsInitialized = true;
}

void gdPropDataMgr::Shutdown() {
    m_bIsInitialized = false;
}

/** gdPropDataMgr::CreateFile @ 0x822116B0 | size: 0xAC */
gdAssetDataFile* gdPropDataMgr::CreateFile() {
    return new gdPropDataFile;
}
