/**
 * fx_light_shaft.cpp — Shafts of light in the air of a level
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "graphics/fx_light_shaft.hpp"

#include <cstddef>
#include <cstdio>

#include "game/data/gd_level_data.hpp"
#include "game/data/xml_tree.hpp"
#include "graphics/fx_light_shaft_tune.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "rage/grmodel/grm_shader_group.hpp"

extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, empty in the shipped game

#if defined(__powerpc__)
static_assert(offsetof(fxLightShaftMgr, m_pShaders) == 0x14, "wrong fxLightShaftMgr layout");
static_assert(sizeof(fxLightShaftMgr) == 0x7C, "size of fxLightShaftMgr");
#endif

static constexpr uint32_t kLightShaftTuneType = 0x825C2EA8;

/** fxLightShaftMgr::~fxLightShaftMgr @ 0x82379EF0 | size: 0xF0 */
fxLightShaftMgr::~fxLightShaftMgr() {
    delete[] m_pShafts;
    m_shaftCount = 0;
    delete m_pShader;
    delete m_pShaders;
    if (m_pReservedTexture != nullptr) {
        m_pReservedTexture->Release();
    }
    if (m_pSecondReservedTexture != nullptr) {
        m_pSecondReservedTexture->Release();
    }
}

/** fxLightShaftMgr::Init @ 0x82379C20 | size: 0x2D0 */
void fxLightShaftMgr::Init() {
    m_pReservedTexture = nullptr;
    m_bEnabled = true;
    m_pSecondReservedTexture = nullptr;
    m_pShaders = g_pGrmShaderFactory->CreateGroup();
    m_pShader = g_pGrmShaderFactory->Create("pong_lightshaft", 0, nullptr);
    m_pShader->Load("pong_lightshaft", 0, nullptr, 0);

    const auto lookup = [this](const char* pName) { return m_pShader->m_effect.LookupVar(pName, true); };
    m_projectionVar = lookup("projMat");
    m_worldVar = lookup("worldMtx");
    m_lightProjectionVar = lookup("lightProjMtx");
    m_shadowProjectionVars[0] = lookup("lightProjMtxS0");
    m_shadowProjectionVars[1] = lookup("lightProjMtxS1");
    m_shadowProjectionVars[2] = lookup("lightProjMtxS2");
    m_shadowProjectionVars[3] = lookup("lightProjMtxS3");
    m_cookieTextureVar = lookup("CookieTex");
    m_noiseTextureVar = lookup("NoiseTex");
    m_particleTextureVar = lookup("PtxTex");
    m_lightPositionVar = lookup("lightPos");
    m_isMonoVar = lookup("isMono");
    m_falloffDistanceVar = lookup("lightFalloffDist");
    m_falloffExponentVar = lookup("lightFalloffExp");
    m_sampleColorVar = lookup("sampleColorMod");
    m_particleColorVar = lookup("ptxColorMod");
    m_noiseScaleVar = lookup("noiseScale");
}

// ── Tune files ──────────────────────────────────────────────────────────────

/** fxLightShaftMgr::LoadTunes @ 0x82379FE0 | size: 0x188 (was atSingleton_9FE0_g) */
void fxLightShaftMgr::LoadTunes() {
    const int levelCount = g_pLevelDataManager->m_levelCount;
    m_ppTuneFiles = new XmlTree*[levelCount];
    for (int i = 0; i < levelCount; ++i) {
        m_ppTuneFiles[i] = new XmlTree;
        m_ppTuneFiles[i]->AddNodeType<fxLightShaftTune>("fxLightShaftTune");  // creator @ 0x82379978
        LoadTune(m_ppTuneFiles[i], g_pLevelDataManager->GetLevel(i)->m_pName);
    }
    CreateShafts();
}

/** fxLightShaftMgr::LoadTune @ 0x8237A168 | size: 0x90 (was atSingleton_A168_g) */
void fxLightShaftMgr::LoadTune(XmlTree* pTree, const char* pLevelName) {
    rage_DebugLog("Loading light shaft tuning...");
    fiAssetManager_PushFolder(&g_assetManager, "tune/level");
    char name[0x40];
    snprintf(name, sizeof(name), "%s_light_shafts.xml", pLevelName);
    pTree->Load(name, 0, 1);
    --g_assetManager.m_folderDepth;
    rage_DebugLog("light shaft tuning load done...");
}

/** fxLightShaftMgr::SetLevel @ 0x8237A1F8 | size: 0x98 (was phBoundCapsule_A1F8_p46) */
void fxLightShaftMgr::SetLevel(int level) {
    m_shaftCount = 0;
    const xmlNode* const pRoot = m_ppTuneFiles[level]->m_pRoot;
    if (pRoot == nullptr) {
        return;
    }
    int count = 0;
    for (xmlNode* pNode = pRoot->m_pFirstChild; pNode != nullptr; pNode = pNode->m_pNextSibling) {
        if (pNode->IsType(kLightShaftTuneType)) {
            m_pShafts[count++].m_pTune = static_cast<fxLightShaftTune*>(pNode);
        }
    }
    m_shaftCount = count;
}

/** fxLightShaftMgr::CreateShafts @ 0x8237A290 | size: 0x184 (was phBoundCapsule_A290_h) */
void fxLightShaftMgr::CreateShafts() {
    int maxCount = -1000;
    for (int i = 0; i < g_pLevelDataManager->m_levelCount; ++i) {
        const xmlNode* const pRoot = m_ppTuneFiles[i]->m_pRoot;
        if (pRoot == nullptr) {
            continue;
        }
        int count = 0;
        for (const xmlNode* pNode = pRoot->m_pFirstChild; pNode != nullptr; pNode = pNode->m_pNextSibling) {
            if (pNode->IsType(kLightShaftTuneType)) {
                ++count;
            } else {
                rage_DebugLog("unknown node type found in light shaft tune file: %s", pNode->GetName());
            }
        }
        if (count > maxCount) {
            maxCount = count;
        }
    }
    m_maxShaftCount = maxCount;
    m_shaftCount = 0;
    m_pShafts = new fxLightShaft[maxCount];
}

/** fxLightShaftMgr::Render @ 0x8237A4B8 | size: 0x58 (was fxLightShaftMgr_rtti_A624_0) */
void fxLightShaftMgr::Render(int bucket) {
    if (m_bEnabled) {
        for (int i = 0; i < m_shaftCount; ++i) {
            m_pShafts[i].Draw();
        }
    }
}
