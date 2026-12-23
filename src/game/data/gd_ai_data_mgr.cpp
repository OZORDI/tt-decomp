/**
 * gd_ai_data_mgr.cpp — loading aidata.xml, and the settings for a difficulty
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_ai_data_mgr.hpp"

// Asset path stack: folder names of 0x80 bytes each, then the current depth.
struct fiAssetManager {
    char m_folders[12][0x80];
    int32_t m_folderDepth;                              // +0x600
};

extern fiAssetManager g_assetManager;                   // @ 0x825D0080
extern uint8_t g_unk825C5F20;                           // @ 0x825C5F20  always plays at the level AllStar

extern void fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder);  // @ 0x822E2E60
extern void rage_debugLog(const void* fmt, ...);        // @ 0x8240E6D0, no-op in the shipped game
extern "C" char* rage_strDuplicate(const char* str);    // @ 0x820C29E0
extern "C" void rage_free(void* ptr);                   // @ 0x820C00C0

namespace {

constexpr float kMaxLevel = 15.0f;

float Clamp01(float value) {
    const double raised = value >= 0.0f ? value : 0.0;
    return static_cast<float>(raised - 1.0 >= 0.0 ? 1.0 : raised);
}

/** Creates the object for an XML element; one copy for each class in the original. */
template <typename Node>
xmlDataNode* CreateNode() {
    return new Node;
}

/** Tells the XML reader about an element. Expanded inline in the original. */
template <typename Node>
void AddNodeType(XmlTree& tree, const char* elementName) {
    XmlNodeType* const type = xmlTree_AddNodeType(&tree.m_pNodeTypes, 16);
    char* const name = rage_strDuplicate(elementName);
    rage_free(type->m_pName);
    type->m_pName = name;
    type->m_unk08 = nullptr;
    type->m_pCreate = CreateNode<Node>;
}

}  // namespace

/** gdaiDataMgr::~gdaiDataMgr @ 0x821EAA80 | size: 0x84 (was rage_AA80) */
gdaiDataMgr::~gdaiDataMgr() {
    m_comeBackLogics.Free();
    m_skillStats.Free();
    m_difficulties.Free();
    xmlTree_Destroy(&m_tree);
}

/** gdaiDataMgr::RegisterNodeTypes @ 0x821EAB08 | size: 0x2DC (was atSingleton_AB08_g) */
void gdaiDataMgr::RegisterNodeTypes() {
    AddNodeType<gdaiDifficulty>(m_tree, "gdaiDifficulty");          // creator @ 0x821E9A20
    AddNodeType<gdaiData>(m_tree, "gdaiData");                      // creator @ 0x821E89A8
    AddNodeType<gdaiSkillStats>(m_tree, "gdaiSkillStats");          // creator @ 0x821E9E68
    AddNodeType<gdaiComeBackLogic>(m_tree, "gdaiComeBackLogic");    // creator @ 0x821EA120
    AddNodeType<gdaiSkillSet>(m_tree, "gdaiSkillSet");              // creator @ 0x821E97A8
    AddNodeType<gdaiMeterLogic>(m_tree, "gdaiMeterLogic");          // creator @ 0x821E9218
    AddNodeType<gdaiDefPos>(m_tree, "gdaiDefPos");                  // creator @ 0x821E8E08
    AddNodeType<gdaiOffPos>(m_tree, "gdaiOffPos");                  // creator @ 0x821E9020
    AddNodeType<gdaiShotSelection>(m_tree, "gdaiShotSelection");    // creator @ 0x821E9430
    AddNodeType<gdaiDeficit>(m_tree, "gdaiDeficit");                // creator @ 0x821EA728
    AddNodeType<gdaiLead>(m_tree, "gdaiLead");                      // creator @ 0x821EA908
}

/** gdaiDataMgr::Load @ 0x821EAED0 | size: 0x310 (was atSingleton_AED0_g) */
void gdaiDataMgr::Load() {
    rage_debugLog("Loading AI data...");
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/ai");
    const bool isLoaded = xmlTree_Load(&m_tree, "aidata.xml", nullptr, 1);
    --g_assetManager.m_folderDepth;

    if (isLoaded) {
        uint16_t difficultyCount = 0;
        uint16_t skillStatsCount = 0;
        uint16_t comeBackCount = 0;
        for (auto* node = m_tree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
            if (node->IsType(gdaiDifficulty::kTypeId)) {
                ++difficultyCount;
            } else if (node->IsType(gdaiSkillStats::kTypeId)) {
                ++skillStatsCount;
            } else if (node->IsType(gdaiComeBackLogic::kTypeId)) {
                ++comeBackCount;
            } else {
                rage_debugLog("unknown node type found in shots.xml: %s", node->GetName());
            }
        }
        m_difficulties.Allocate(difficultyCount);
        m_skillStats.Allocate(skillStatsCount);
        m_comeBackLogics.Allocate(comeBackCount);

        auto* const root = m_tree.m_pRoot;
        if (root->IsType(gdaiData::kTypeId)) {
            m_pData = static_cast<gdaiData*>(root);
        }
        int32_t difficultyIndex = 0;
        int32_t skillStatsIndex = 0;
        int32_t comeBackIndex = 0;
        for (auto* node = m_tree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
            if (node->IsType(gdaiDifficulty::kTypeId)) {
                m_difficulties.Append(static_cast<gdaiDifficulty*>(node), difficultyIndex++);
            } else if (node->IsType(gdaiSkillStats::kTypeId)) {
                m_skillStats.Append(static_cast<gdaiSkillStats*>(node), skillStatsIndex++);
            } else if (node->IsType(gdaiComeBackLogic::kTypeId)) {
                m_comeBackLogics.Append(static_cast<gdaiComeBackLogic*>(node), comeBackIndex++);
            }
        }
    }
    CreateMissingNodes();
    rage_debugLog("AI data load done...");
}

/**
 * gdaiDataMgr::CreateMissingNodes @ 0x821EB270 | size: 0x584 (was xe_B270)
 *
 * Without any levels in the file one empty level is made. It does not get the
 * groups of settings, as the loop only covers what the file had.
 */
void gdaiDataMgr::CreateMissingNodes() {
    const int32_t count = m_difficulties.m_count;
    if (count <= 0) {
        m_difficulties.m_capacity = 1;
        m_difficulties.m_ppNodes = new gdaiDifficulty*[1];
        m_difficulties.Append(new gdaiDifficulty, 0);
    }
    for (int32_t i = 0; i < count; ++i) {
        gdaiDifficulty** const levels = m_difficulties.m_ppNodes;
        if (levels[i] == nullptr) {
            m_difficulties.Append(new gdaiDifficulty, i);
        }
        gdaiDifficulty* const level = levels[i];
        if (level->m_pDefPos == nullptr) {
            rage_debugLog("Missing Defensive Positioning Difficulty");
            level->m_pDefPos = new gdaiDefPos;
        }
        if (level->m_pOffPos == nullptr) {
            rage_debugLog("Missing Offensive Positioning Difficulty");
            level->m_pOffPos = new gdaiOffPos;
        }
        if (level->m_pMeterLogic == nullptr) {
            rage_debugLog("Missing ITZ Awareness Difficulty");
            level->m_pMeterLogic = new gdaiMeterLogic;
        }
        if (level->m_pShotSelection == nullptr) {
            rage_debugLog("Missing AI Shots Difficulty");
            level->CreateShotSelection();
        }
        if (level->m_pSkillSet == nullptr) {
            rage_debugLog("Missing AI Skill Set");
            level->m_pSkillSet = new gdaiSkillSet;
        }
    }
    if (m_skillStats.m_count == 0) {
        m_skillStats.m_ppNodes = new gdaiSkillStats*[1];
        m_skillStats.m_capacity = 1;
        gdaiSkillStats* const stats = new gdaiSkillStats;
        m_skillStats.Append(stats, 0);
        stats->m_worstShotTiming = 0.1f;
        stats->m_worstPositioning = 0.1f;
        stats->m_worstReactionTime = 0.1f;
        stats->m_worstPrecision = 0.1f;
        stats->m_worstAccuracy = 0.1f;
        stats->m_minTopSpeed = 0.1f;
        stats->m_maxTopSpeed = 0.1f;
    }
    if (m_comeBackLogics.m_count == 0) {
        m_comeBackLogics.m_ppNodes = new gdaiComeBackLogic*[1];
        m_comeBackLogics.m_capacity = 1;
        gdaiComeBackLogic* const logic = new gdaiComeBackLogic;
        m_comeBackLogics.m_ppNodes[m_comeBackLogics.m_count++] = logic;
        logic->CreateDefaults();
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Difficulty
// ─────────────────────────────────────────────────────────────────────────────

/** gdaiDataMgr::SetDifficulty @ 0x821EADE8 | size: 0xE4 (was pongPlayer_ADE8_p42) */
void gdaiDataMgr::SetDifficulty(int gameMode, int setting, int /*unused*/) {
    if (gameMode == 1 && g_unk825C5F20) {
        m_baseDifficulty = static_cast<float>(m_pData->m_exhibitionAllStar);
        m_difficulty = m_baseDifficulty;
        return;
    }
    const float difficulty = m_pData->GetDifficulty(setting, gameMode);
    m_baseDifficulty = difficulty;
    m_difficulty = difficulty;
}

/** gdaiDataMgr::GetLevel @ 0x821EB1E0 | size: 0x90. The first level for a difficulty outside of the list. */
const gdaiDifficulty* gdaiDataMgr::GetLevel(float difficulty) const {
    if (difficulty + 1.0f <= static_cast<float>(m_difficulties.m_count) && difficulty >= 0.0f) {
        const float raised = difficulty >= 0.0f ? difficulty : 0.0f;
        return m_difficulties.m_ppNodes[static_cast<int>(raised - kMaxLevel >= 0.0f ? kMaxLevel : raised)];
    }
    return m_difficulties.m_ppNodes[0];
}

/** The common part of the functions below, expanded inline in each. */
template <typename Group>
__attribute__((always_inline)) inline float gdaiDataMgr::Interpolate(Group* gdaiDifficulty::*group,
                                                                    float Group::*field) const {
    const float difficulty = m_difficulty;
    const int level = static_cast<int>(difficulty);
    const float low = GetLevel(static_cast<float>(level))->*group->*field;
    const float high = GetLevel(static_cast<float>(level + 1))->*group->*field;
    const int tenths = static_cast<int>(difficulty * 10.0f) % 10;
    return __builtin_fmaf(static_cast<float>(tenths) * 0.1f, high - low, low);
}

/** gdaiDataMgr::GetChooseBestPosition @ 0x821EB7F8 | size: 0xFC */
float gdaiDataMgr::GetChooseBestPosition() const {
    return Interpolate(&gdaiDifficulty::m_pOffPos, &gdaiOffPos::m_chooseBestPosition);
}

/** gdaiDataMgr::GetDefPosAwareness @ 0x821EB8F8 | size: 0x124 */
float gdaiDataMgr::GetDefPosAwareness() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pDefPos, &gdaiDefPos::m_awareness) + m_defPosLearned);
}

/** gdaiDataMgr::GetDefendSlam @ 0x821EBA20 | size: 0xFC */
float gdaiDataMgr::GetDefendSlam() const {
    return Interpolate(&gdaiDifficulty::m_pDefPos, &gdaiDefPos::m_defendSlam);
}

/** gdaiDataMgr::GetDefPosLearningModifier @ 0x821EBB20 | size: 0x124 */
float gdaiDataMgr::GetDefPosLearningModifier() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pDefPos, &gdaiDefPos::m_learningModifier) + m_defPosLearned);
}

/** gdaiDataMgr::GetShotSelectionAwareness @ 0x821EBC48 | size: 0x124 */
float gdaiDataMgr::GetShotSelectionAwareness() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pShotSelection, &gdaiShotSelection::m_awareness) + m_shotSelectionLearned);
}

/** gdaiDataMgr::GetCharging @ 0x821EBD70 | size: 0x124 */
float gdaiDataMgr::GetCharging() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pShotSelection, &gdaiShotSelection::m_charging) + m_shotSelectionLearned);
}

/** gdaiDataMgr::GetUseTargetCounter @ 0x821EBE98 | size: 0x124 */
float gdaiDataMgr::GetUseTargetCounter() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pShotSelection, &gdaiShotSelection::m_useTargetCounter) + m_shotSelectionLearned);
}

/** gdaiDataMgr::GetUseSpinCounter @ 0x821EBFC0 | size: 0x124 */
float gdaiDataMgr::GetUseSpinCounter() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pShotSelection, &gdaiShotSelection::m_useSpinCounter) + m_shotSelectionLearned);
}

/** gdaiDataMgr::GetAttackOpenSide @ 0x821EC0E8 | size: 0x124 */
float gdaiDataMgr::GetAttackOpenSide() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pShotSelection, &gdaiShotSelection::m_attackOpenSide) + m_shotSelectionLearned);
}

/** gdaiDataMgr::GetCombineSpin @ 0x821EC210 | size: 0x124 */
float gdaiDataMgr::GetCombineSpin() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pShotSelection, &gdaiShotSelection::m_combineSpin) + m_shotSelectionLearned);
}

/** gdaiDataMgr::GetAttackWeakSide @ 0x821EC338 | size: 0x124 */
float gdaiDataMgr::GetAttackWeakSide() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pShotSelection, &gdaiShotSelection::m_attackWeakSide) + m_shotSelectionLearned);
}

/** gdaiDataMgr::GetShotSelectionLearningModifier @ 0x821EC460 | size: 0x11C */
float gdaiDataMgr::GetShotSelectionLearningModifier() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pShotSelection, &gdaiShotSelection::m_learningModifier));
}

/** gdaiDataMgr::GetAttackLong @ 0x821EC580 | size: 0x124 */
float gdaiDataMgr::GetAttackLong() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pShotSelection, &gdaiShotSelection::m_attackLong) + m_shotSelectionLearned);
}

/** gdaiDataMgr::GetAttackShort @ 0x821EC6A8 | size: 0x124 */
float gdaiDataMgr::GetAttackShort() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pShotSelection, &gdaiShotSelection::m_attackShort) + m_shotSelectionLearned);
}

/** gdaiDataMgr::GetAttackWide @ 0x821EC7D0 | size: 0x124 */
float gdaiDataMgr::GetAttackWide() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pShotSelection, &gdaiShotSelection::m_attackWide) + m_shotSelectionLearned);
}

/** gdaiDataMgr::GetDefendSoftShot @ 0x821EC8F8 | size: 0x124 */
float gdaiDataMgr::GetDefendSoftShot() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pShotSelection, &gdaiShotSelection::m_defendSoftShot) + m_shotSelectionLearned);
}

/** gdaiDataMgr::GetAimForEdge @ 0x821ECA20 | size: 0x124 */
float gdaiDataMgr::GetAimForEdge() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pShotSelection, &gdaiShotSelection::m_aimForEdge) + m_shotSelectionLearned);
}

/** gdaiDataMgr::GetUseTouch @ 0x821ECB48 | size: 0x124 */
float gdaiDataMgr::GetUseTouch() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pShotSelection, &gdaiShotSelection::m_useTouch) + m_shotSelectionLearned);
}

/** gdaiDataMgr::GetMixUpTargets @ 0x821ECC70 | size: 0x124 */
float gdaiDataMgr::GetMixUpTargets() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pShotSelection, &gdaiShotSelection::m_mixUpTargets) + m_shotSelectionLearned);
}

/** gdaiDataMgr::GetUseKillShot @ 0x821ECD98 | size: 0x124 */
float gdaiDataMgr::GetUseKillShot() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pShotSelection, &gdaiShotSelection::m_useKillShot) + m_shotSelectionLearned);
}

/** gdaiDataMgr::GetMeterLogicAwareness @ 0x821ECEC0 | size: 0x124 */
float gdaiDataMgr::GetMeterLogicAwareness() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pMeterLogic, &gdaiMeterLogic::m_awareness) + m_meterLogicLearned);
}

/** gdaiDataMgr::GetChargeMeter @ 0x821ECFE8 | size: 0x124 */
float gdaiDataMgr::GetChargeMeter() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pMeterLogic, &gdaiMeterLogic::m_chargeMeter) + m_meterLogicLearned);
}

/** gdaiDataMgr::GetDoFocusShot @ 0x821ED110 | size: 0x124 */
float gdaiDataMgr::GetDoFocusShot() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pMeterLogic, &gdaiMeterLogic::m_doFocusShot) + m_meterLogicLearned);
}

/** gdaiDataMgr::GetMeterLogicLearningModifier @ 0x821ED238 | size: 0x11C */
float gdaiDataMgr::GetMeterLogicLearningModifier() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pMeterLogic, &gdaiMeterLogic::m_learningModifier));
}

/** gdaiDataMgr::GetShotTiming @ 0x821ED358 | size: 0x124 */
float gdaiDataMgr::GetShotTiming() const {
    return Clamp01(Interpolate(&gdaiDifficulty::m_pSkillSet, &gdaiSkillSet::m_shotTiming) + m_shotTimingLearned);
}

/** gdaiDataMgr::GetPositioning @ 0x821ED480 | size: 0xFC */
float gdaiDataMgr::GetPositioning() const {
    return Interpolate(&gdaiDifficulty::m_pSkillSet, &gdaiSkillSet::m_positioning);
}

/** gdaiDataMgr::GetReactionTime @ 0x821ED580 | size: 0xFC */
float gdaiDataMgr::GetReactionTime() const {
    return Interpolate(&gdaiDifficulty::m_pSkillSet, &gdaiSkillSet::m_reactionTime);
}

/** gdaiDataMgr::GetDecisiveness @ 0x821ED680 | size: 0xFC */
float gdaiDataMgr::GetDecisiveness() const {
    return Interpolate(&gdaiDifficulty::m_pSkillSet, &gdaiSkillSet::m_decisiveness);
}

/** gdaiDataMgr::GetPrecision @ 0x821ED780 | size: 0xFC */
float gdaiDataMgr::GetPrecision() const {
    return Interpolate(&gdaiDifficulty::m_pSkillSet, &gdaiSkillSet::m_precision);
}

/** gdaiDataMgr::GetAccuracy @ 0x821ED880 | size: 0xFC */
float gdaiDataMgr::GetAccuracy() const {
    return Interpolate(&gdaiDifficulty::m_pSkillSet, &gdaiSkillSet::m_accuracy);
}

/** gdaiDataMgr::GetTopSpeed @ 0x821ED980 | size: 0xFC */
float gdaiDataMgr::GetTopSpeed() const {
    return Interpolate(&gdaiDifficulty::m_pSkillSet, &gdaiSkillSet::m_topSpeed);
}

/** gdaiDataMgr::GetIntelligence @ 0x821EDA80 | size: 0xFC */
float gdaiDataMgr::GetIntelligence() const {
    return Interpolate(&gdaiDifficulty::m_pSkillSet, &gdaiSkillSet::m_intelligence);
}
