/**
 * gd_level_data.cpp — the levels of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * TODO: the constructor of gdLevelData (0x821DAA28), PostLoadProperties (0x821DB9D0), RegisterFields
 * (0x821DAEF0), the lights (0x821DBC38, 0x821DBD48), gdLevelPieceData::RegisterFields (0x821DA8B0) and
 * gdLevelDataManager::AddNodeTypes (0x821DBFB8).
 */

#include "gd_level_data.hpp"

// Folders the files are looked for in, see hud_flash_base.cpp.
struct fiAssetManager {
    char m_folders[12][0x80];
    int32_t m_folderDepth;              // +0x600
};
extern fiAssetManager g_assetManager;                                                   // @ 0x825D0080
extern void fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder);     // @ 0x822E2E60

extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, empty in the shipped game
extern "C" int _stricmp(const char* a, const char* b);  // @ 0x82433A40

namespace {

enum : uint32_t {
    TYPE_LEVEL_REGIONAL_BIAS = 0x825C752C,
    TYPE_LEVEL_PIECE = 0x825C7530,
    TYPE_LEVEL_DATA = 0x825C7544,
    TYPE_LEVEL_ROOT = 0x825C7548,
};

bool IsSameName(const char* a, const char* b) {
    return _stricmp(a, b) == 0;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// gdLevelDataRoot
// ─────────────────────────────────────────────────────────────────────────────

/** gdLevelDataRoot::~gdLevelDataRoot @ 0x821DBE80 */
gdLevelDataRoot::~gdLevelDataRoot() {}

/** gdLevelDataRoot::IsType @ 0x821DBEE0 | size: 0x48 */
bool gdLevelDataRoot::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_LEVEL_ROOT);
}

/** gdLevelDataRoot::GetTypeName @ 0x821DBF28 | size: 0xC */
const char* gdLevelDataRoot::GetTypeName() const {
    return "gdLevelDataRoot";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdLevelRegionalBias
// ─────────────────────────────────────────────────────────────────────────────

/** gdLevelRegionalBias::~gdLevelRegionalBias @ 0x821DA570 */
gdLevelRegionalBias::~gdLevelRegionalBias() {
    rage_free(m_pCharacterName);
}

/** gdLevelRegionalBias::IsType @ 0x821DA5D8 | size: 0x48 */
bool gdLevelRegionalBias::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_LEVEL_REGIONAL_BIAS);
}

/** gdLevelRegionalBias::RegisterFields @ 0x821DA6B8 | size: 0x68 */
void gdLevelRegionalBias::RegisterFields() {
    RegisterSerializedField(this, "CharacterName", &m_pCharacterName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "BiasRating", &m_biasRating, &g_xmlType_Int, 0);
}

/** gdLevelRegionalBias::GetTypeName @ 0x821DA620 | size: 0xC */
const char* gdLevelRegionalBias::GetTypeName() const {
    return "gdLevelRegionalBias";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdLevelPieceData
// ─────────────────────────────────────────────────────────────────────────────

/** gdLevelPieceData::~gdLevelPieceData @ 0x821DA720 */
gdLevelPieceData::~gdLevelPieceData() {
    rage_free(m_pEntityName);
}

/**
 * gdLevelPieceData::PostLoadProperties @ 0x821DA978 | size: 0xB0
 *
 * Makes sure that there is a value for each view. The values that were read are
 * dropped when there are too few of them, and only the missing ones are cleared.
 */
void gdLevelPieceData::PostLoadProperties() {
    if (m_visibleFromViews.m_count != kViewCount) {
        rage_debugLog("wrong number of views in gdLevelPieceData \"%s\", got %d, expected %d", m_pEntityName,
                      m_visibleFromViews.m_count, kViewCount);
        if (m_visibleFromViews.m_count < kViewCount) {
            m_visibleFromViews.Allocate(kViewCount);
            while (m_visibleFromViews.m_count < kViewCount) {
                m_visibleFromViews.Append(false);
            }
        }
    }
    xmlDataNode::PostLoadProperties();
}

/** gdLevelPieceData::IsType @ 0x821DA7A0 | size: 0x48 */
bool gdLevelPieceData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_LEVEL_PIECE);
}

/** gdLevelPieceData::GetTypeName @ 0x821DA7E8 | size: 0xC */
const char* gdLevelPieceData::GetTypeName() const {
    return "gdLevelPieceData";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdLevelData
// ─────────────────────────────────────────────────────────────────────────────

/** gdLevelData::~gdLevelData @ 0x821DAD98 */
gdLevelData::~gdLevelData() {
    rage_free(m_pIntroMusic);
    rage_free(m_pCrowdBankName);
    rage_free(m_pBallBankName);
    rage_free(m_pJudgeName);
    rage_free(m_pTableName);
    rage_free(m_pName);
    rage_free(m_pFriendlyName);
}

/** gdLevelData::IsType @ 0x821DAE30 | size: 0x48 */
bool gdLevelData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_LEVEL_DATA);
}

/** gdLevelData::GetTypeName @ 0x821DAE78 | size: 0xC */
const char* gdLevelData::GetTypeName() const {
    return "gdLevelData";
}

/** gdLevelData::PostLoadChildren @ 0x821DBA38 | size: 0x200 */
void gdLevelData::PostLoadChildren() {
    m_pieceCount = 0;
    m_biasCount = 0;
    for (xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_LEVEL_PIECE)) {
            ++m_pieceCount;
        } else if (child->IsType(TYPE_LEVEL_REGIONAL_BIAS)) {
            ++m_biasCount;
        } else {
            rage_debugLog("unknown node type (%s) found in gdLevelData", child->GetName());
        }
    }

    m_ppPieces = new gdLevelPieceData*[m_pieceCount];
    m_ppBiases = new gdLevelRegionalBias*[static_cast<uint32_t>(m_biasCount)];
    m_pieceCount = 0;
    m_biasCount = 0;
    for (xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_LEVEL_PIECE)) {
            m_ppPieces[m_pieceCount++] = static_cast<gdLevelPieceData*>(child);
        } else if (child->IsType(TYPE_LEVEL_REGIONAL_BIAS)) {
            m_ppBiases[m_biasCount++] = static_cast<gdLevelRegionalBias*>(child);
        }
    }
}

/** gdLevelData::GetRegionalBias @ 0x821DBCC0 | size: 0x88 */
int32_t gdLevelData::GetRegionalBias(const char* characterName) const {
    if (m_bHasCrowd) {
        for (int i = 0; i < m_biasCount; ++i) {
            if (IsSameName(characterName, m_ppBiases[i]->m_pCharacterName)) {
                return m_ppBiases[i]->m_biasRating;
            }
        }
    }
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// gdLevelDataManager
// ─────────────────────────────────────────────────────────────────────────────

/** gdLevelDataManager::Load @ 0x821DC0D8 | size: 0x138 */
void gdLevelDataManager::Load() {
    fiAssetManager_PushFolder(&g_assetManager, "level");
    xmlTree_Load(&m_tree, "levels.xml", nullptr, 1);
    --g_assetManager.m_folderDepth;

    m_levelCount = 0;
    m_selectableCount = 0;
    for (xmlDataNode* node = m_tree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (!node->IsType(TYPE_LEVEL_DATA)) {
            rage_debugLog("found non-leveldata node in level tree");
            continue;
        }
        const gdLevelData* const level = static_cast<gdLevelData*>(node);
        if (IsSameName(level->m_pName, "lvl_training")) {
            m_trainingLevel = m_levelCount;
        } else if (IsSameName(level->m_pName, "frontend")) {
            m_frontEndLevel = m_levelCount;
        }
        ++m_levelCount;
        if (level->m_bIsSelectable) {
            ++m_selectableCount;
        }
    }
}

/** gdLevelDataManager::FindLevel @ 0x821DC210 | size: 0x90. Nodes of other types count too, as in GetLevel. */
int32_t gdLevelDataManager::FindLevel(const char* name) const {
    int32_t index = 0;
    for (xmlDataNode* node = m_tree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(TYPE_LEVEL_DATA) && IsSameName(static_cast<gdLevelData*>(node)->m_pName, name)) {
            return index;
        }
        ++index;
    }
    return -1;
}

/** gdLevelDataManager::GetLevel @ 0x821DC2A0 | size: 0x54 */
gdLevelData* gdLevelDataManager::GetLevel(uint32_t index) const {
    xmlDataNode* node = m_tree.m_pRoot->m_pFirstChild;
    while (node != nullptr && index != 0) {
        node = node->m_pNextSibling;
        --index;
    }
    return static_cast<gdLevelData*>(node);
}
