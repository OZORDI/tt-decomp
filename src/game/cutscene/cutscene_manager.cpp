/**
 * cutscene_manager.cpp — the cut scenes of the game and the one that plays
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "cutscene_manager.hpp"

#include "../char_view/char_view_internal.hpp"
#include "cutscene_internal.hpp"

/** Stack of folders that files are looked for in. */
struct fiAssetManager {
    char    m_folders[12][0x80];
    int32_t m_folderDepth;                  // +0x600
};
extern fiAssetManager g_assetManager;       // @ 0x825D0080
extern void fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder);     // @ 0x822E2E60

extern void* g_pLevelDataManager;           // @ 0x8271A310  CutSceneLevels
extern void* g_pLevelMgr;                   // @ 0x82606564
extern void* g_pAmbientMgr;                 // @ 0x8260668C  the bystanders of the level
extern float lbl_825CAEB8[];                // @ 0x825CAEB8  [2]: length of a frame in seconds
extern "C" void* xmlNodeStruct_GetChild(void* levels, uint32_t index);          // @ 0x821DC2A0 (was pg_C2A0_g)
extern void fxAmbientMgr_E958_p39(void* ambientManager, bool isShown, bool unk);    // @ 0x8237E958

namespace {

// Ids of cut scene messages; see FindCutSceneMessage for the others.
constexpr uint16_t kMessageSceneStart = 0x2801;
constexpr uint16_t kMessageSceneEnd = 0x2802;
constexpr uint16_t kMessageSceneBypass = 0x2803;
constexpr uint16_t kMessagePlayMatchIntro = 0x2807;
constexpr uint16_t kMessageEndCurrentScene = 0x280E;

bool IsCutSceneMessage(uint16_t id) {
    return id > 0x2800 && id < 0x280F;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Levels
// ─────────────────────────────────────────────────────────────────────────────

const CutSceneLevels* GetLevels() {
    return static_cast<const CutSceneLevels*>(g_pLevelDataManager);
}

const CutSceneLevel* GetLevel(int index) {
    return static_cast<const CutSceneLevel*>(xmlNodeStruct_GetChild(g_pLevelDataManager, index));
}

const CutSceneLevel* GetActiveLevel() {
    struct LoadedLevelView {
        uint8_t m_unk00[0x14];
        int32_t m_level;                    // +0x14
    };
    const int32_t index = g_pShell->m_bClearColor != 0
                              ? GetLevels()->m_unk20
                              : static_cast<const LoadedLevelView*>(g_pLevelMgr)->m_level;
    return index > -1 ? GetLevel(index) : nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// cutScenePlayer
// ─────────────────────────────────────────────────────────────────────────────

/** pg_6E28_h @ 0x82346E28 | size: 0x11C. The scene ends one frame after it has finished. */
void cutScenePlayer::Update() {
    if (IsScreenBlocked()) {
        return;
    }
    if (m_isPlaying) {
        m_pScene->Update(lbl_825CAEB8[2]);
        if (m_pScene->IsFinished()) {
            m_isPlaying = false;
            StartTransition(pongScrnTransitionMgr::TRANSITION_FREEZE_AND_CROSS_FADE, true);
        }
    } else if (m_pScene != nullptr) {
        m_pScene->Reset();
        m_pScene = nullptr;
        m_isPlaying = false;
        m_animatedPlayer = -1;
        SendContextMessage(kMessageSceneEnd, kMessageTargetsUi, 0, 0);
        fxAmbientMgr_E958_p39(g_pAmbientMgr, true, false);
    }
}

/** cutScenePlayer::OnMessage @ 0x82346F48 | size: 0xE8 */
void cutScenePlayer::OnMessage(const pongMessage* message) {
    if (message->m_id == kMessageEndCurrentScene) {
        m_isPlaying = false;
        int32_t isFadeWanted = 0;
        Message_ReadArguments(message, "i", &isFadeWanted);
        if (isFadeWanted > 0) {
            StartTransition(pongScrnTransitionMgr::TRANSITION_FREEZE_AND_CROSS_FADE, true);
        }
    } else if (IsScreenBlocked()) {
        return;
    }
    if (m_pScene != nullptr) {
        m_pScene->OnMessage(message);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCutSceneManager
// ─────────────────────────────────────────────────────────────────────────────

/** Inlined in the original. */
pongCutSceneManager::pongCutSceneManager() : m_names(MakeXmlTree()) {}

/** pongCutSceneManager::~pongCutSceneManager @ 0x823479F8 | size: 0x74 */
pongCutSceneManager::~pongCutSceneManager() {
    Unload();
    xmlTree_Destroy(&m_names);
}

/** pongCutSceneManager::Load @ 0x82347A70 | size: 0x420 */
void pongCutSceneManager::Load() {
    rage_debugLog("Loading cut scene scripts...");
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/cutscene");

    AddXmlNodeType<gdCutSceneNames>(m_names, "gdCutSceneNames");    // creates at 0x8240E650
    AddXmlNodeType<gdCSNameData>(m_names, "gdCSNameData");          // 0x8240E730
    if (!xmlTree_Load(&m_names, "cutscene_names", nullptr, 1)) {
        --g_assetManager.m_folderDepth;
        return;
    }

    uint32_t count = 0;
    for (const xmlDataNode* node = m_names.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(gdCSNameData::kTypeId)) {
            ++count;
        } else {
            rage_debugLog("unknown node type: %s", node->GetName());
        }
    }
    if (m_sceneCapacity == 0) {
        m_ppScenes = count != 0 ? new pongCutScene*[count]() : nullptr;
        m_sceneCapacity = static_cast<uint16_t>(count);
    }
    m_sceneCount = static_cast<uint16_t>(count);
    if (m_scriptCapacity == 0) {        // inlined here, a function of its own (0x8240A250) in the original
        m_ppScripts = count != 0 ? new XmlTree*[count]() : nullptr;
        m_scriptCapacity = static_cast<uint16_t>(count);
    }
    m_scriptCount = static_cast<uint16_t>(count);

    int index = 0;
    for (xmlDataNode* node = m_names.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (!node->IsType(gdCSNameData::kTypeId)) {
            continue;
        }
        gdCSNameData* const name = static_cast<gdCSNameData*>(node);
        pongCutScene* const scene = new pongCutScene;
        m_ppScenes[index] = scene;
        scene->Init();

        XmlTree* const script = new XmlTree(MakeXmlTree());
        m_ppScripts[index] = script;
        rage_debugLog("\tfile: %s", name->m_fileName);
        AddActionTypes(*script);
        if (!xmlTree_Load(script, name->m_fileName, nullptr, 1)) {
            rage_debugLog("pongCutSceneManager::Load() - cannot load cut scene '%s'", name->m_fileName);
        }
        // As in the original, a script that could not be read is not handled.
        if (script->m_pRoot->IsType(gdCutSceneData::kTypeId)) {
            scene->SetData(static_cast<gdCutSceneData*>(script->m_pRoot));
        }
        scene->m_pNameData = name;
        ++index;
    }

    for (int i = 0; i < m_sceneCount; ++i) {
        m_ppScenes[i]->Load();
    }
    --g_assetManager.m_folderDepth;
    rage_debugLog("... Cut scene script load done.");
}

/** atSingleton_8018_fw @ 0x82348018 | size: 0x14C */
void pongCutSceneManager::Unload() {
    for (int i = 0; i < m_sceneCount; ++i) {
        delete m_ppScenes[i];
    }
    delete[] m_ppScenes;
    m_ppScenes = nullptr;
    m_sceneCount = 0;
    m_sceneCapacity = 0;

    for (int i = 0; i < m_scriptCount; ++i) {
        if (m_ppScripts[i] != nullptr) {
            xmlTree_Destroy(m_ppScripts[i]);
            delete m_ppScripts[i];
        }
    }
    delete[] m_ppScripts;
    m_ppScripts = nullptr;
    m_scriptCount = 0;
    m_scriptCapacity = 0;
}

/**
 * pongCutSceneManager::OnMessage @ 0x82347E90 | size: 0x188
 *
 * Starts the scene that a message triggers. The introduction of a match is
 * only shown in an arena; elsewhere the scene is reported as left out.
 */
void pongCutSceneManager::OnMessage(const pongMessage* message) {
    if (message->m_id == kMessagePlayMatchIntro) {
        const CutSceneLevel* const level = GetActiveLevel();
        if (level == nullptr || level->m_isNonArena) {
            SendContextMessage(kMessageSceneBypass, kMessageTargetsUi, 0, 0);
            return;
        }
    }
    if (!IsCutSceneMessage(message->m_id)) {
        return;
    }
    for (int i = 0; i < m_sceneCount; ++i) {
        pongCutScene* const scene = m_ppScenes[i];
        if (scene->m_pNameData->m_triggerMessageId != message->m_id) {
            continue;
        }
        cutScenePlayer* const player = g_pCutScenePlayer;
        player->m_pScene = scene;
        ResetLastCharacterAnimation();
        player->m_pScene->Reset();
        SendContextMessage(kMessageSceneStart, kMessageTargetsUi, 0, 0);
        player->m_pScene->Play();
        player->m_isPlaying = true;
    }
}

/** atSingleton_8168_g @ 0x82348168 | size: 0x6F8. The addresses are those of the functions that create the objects. */
void pongCutSceneManager::AddActionTypes(XmlTree& script) {
    AddXmlNodeType<gdCutSceneData>(script, "CutScene");                         // 0x82347040
    AddXmlNodeType<gdCSActionDoTogetherData>(script, "DoTogether");             // 0x823470E8
    AddXmlNodeType<gdCSActionDoInOrderData>(script, "DoInOrder");               // 0x82347180
    AddXmlNodeType<gdCSActionLoopData>(script, "Loop");                         // 0x82347218
    AddXmlNodeType<gdCSActionIfData>(script, "If");                             // 0x823472B8
    AddXmlNodeType<gdCSActionElseData>(script, "Else");                         // 0x82347370
    AddXmlNodeType<gdCSActionWaitData>(script, "Wait");                         // 0x82347408
    AddXmlNodeType<gdCSActionCamAnimData>(script, "CamAnim");                   // 0x823474A8
    AddXmlNodeType<gdCSActionCharAnimData>(script, "CharAnim");                 // 0x82347548
    AddXmlNodeType<gdCSActionCharVisibleData>(script, "CharVisible");           // 0x823475F8
    AddXmlNodeType<gdCSActionPlayAudioData>(script, "PlayAudio");               // 0x82347698
    AddXmlNodeType<gdCSActionLvlAnimData>(script, "LvlAnim");                   // 0x82347740
    AddXmlNodeType<gdCSActionLvlAmbAnimData>(script, "LvlAmbAnim");             // 0x823477D8
    AddXmlNodeType<gdCSActionCharAmbAnimData>(script, "CharAmbAnim");           // 0x82347878
    AddXmlNodeType<gdCSActionShowAllAmbientsData>(script, "ShowAllAmbients");   // 0x82347920
}
