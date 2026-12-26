/**
 * cutscene_manager.cpp — the cut scenes of the game and the one that plays
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "cutscene_manager.hpp"

#include "../char_view/char_view_internal.hpp"
#include "cutscene_internal.hpp"
#include "game/data/gd_level_data.hpp"
#include "game/level/lvl_level_mgr.hpp"
#include "game/match/pong_message_ids.hpp"
#include "graphics/fx_ambient_mgr.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/time_manager.hpp"
#include "game/match/event_targets.hpp"
#include "game/match/pong_message.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/pong_shell.hpp"

pongCutScenePlayer* g_pCutScenePlayer = nullptr;  // @ 0x8271A340
pongCutSceneManager* g_pCutSceneManager = nullptr;  // @ 0x8271A824


namespace {

bool IsCutSceneMessage(uint16_t id) {
    return id >= msgCS::kSceneStart && id <= msgCS::kEndCurCutScene;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Levels
// ─────────────────────────────────────────────────────────────────────────────

const gdLevelData* GetActiveLevel() {
    const int32_t index = g_pShell->m_bInFrontEnd != 0 ? g_pLevelDataManager->m_frontEndLevel
                                                       : g_pLevelMgr->m_currentLevel;
    return index > -1 ? g_pLevelDataManager->GetLevel(index) : nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCutScenePlayer
// ─────────────────────────────────────────────────────────────────────────────

/** pongCutScenePlayer::Update @ 0x82346E28 | size: 0x11C. The scene ends one frame after it has finished. */
void pongCutScenePlayer::Update() {
    if (IsScreenBlocked()) {
        return;
    }
    if (m_isPlaying) {
        m_pScene->Update(g_timeManager.m_frameTime);
        if (m_pScene->IsFinished()) {
            m_isPlaying = false;
            StartTransition(pongScrnTransitionMgr::TRANSITION_FREEZE_AND_CROSS_FADE, true);
        }
    } else if (m_pScene != nullptr) {
        m_pScene->Reset();
        m_pScene = nullptr;
        m_isPlaying = false;
        m_animatedPlayer = -1;
        PostGameMessage(msgCS::kSceneEnd, kEventSendNow, 0, nullptr);
        GetAmbientManager()->ShowAll(true, false);
    }
}

/** pongCutScenePlayer::Process @ 0x82346F48 | size: 0xE8 */
void pongCutScenePlayer::Process(const pongMessage* message) {
    if (message->m_id == msgCS::kEndCurCutScene) {
        m_isPlaying = false;
        int32_t isFadeWanted = 0;
        message->ReadArguments("i", &isFadeWanted);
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

/** Expanded inline in the original. */
pongCutSceneManager::pongCutSceneManager() {}

/** pongCutSceneManager::~pongCutSceneManager @ 0x823479F8 | size: 0x74 */
pongCutSceneManager::~pongCutSceneManager() {
    Unload();
}

/** pongCutSceneManager::Load @ 0x82347A70 | size: 0x420 */
void pongCutSceneManager::Load() {
    rage_DebugLog("Loading cut scene scripts...");
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/cutscene");

    m_names.AddNodeType<gdCutSceneNames>("gdCutSceneNames");    // creates at 0x8240E650
    m_names.AddNodeType<gdCSNameData>("gdCSNameData");          // 0x8240E730
    if (!m_names.Load("cutscene_names", 0, 1)) {
        --g_assetManager.m_folderDepth;
        return;
    }

    uint32_t count = 0;
    for (const xmlNode* node = m_names.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(gdCSNameData::kTypeId)) {
            ++count;
        } else {
            rage_DebugLog("unknown node type: %s", node->GetName());
        }
    }
    m_scenes.SetCount(count);
    m_scripts.SetCount(count);

    int index = 0;
    for (xmlNode* node = m_names.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (!node->IsType(gdCSNameData::kTypeId)) {
            continue;
        }
        gdCSNameData* const name = static_cast<gdCSNameData*>(node);
        pongCutScene* const scene = new pongCutScene;
        m_scenes[index] = scene;
        scene->Init();

        XmlTree* const script = new XmlTree;
        m_scripts[index] = script;
        rage_DebugLog("\tfile: %s", name->m_fileName);
        AddActionTypes(*script);
        if (!script->Load(name->m_fileName, 0, 1)) {
            rage_DebugLog("pongCutSceneManager::Load() - cannot load cut scene '%s'", name->m_fileName);
        }
        // As in the original, a script that could not be read is not handled.
        if (script->m_pRoot->IsType(gdCutSceneData::kTypeId)) {
            scene->SetData(static_cast<gdCutSceneData*>(script->m_pRoot));
        }
        scene->m_pNameData = name;
        ++index;
    }

    for (int i = 0; i < m_scenes.m_count; ++i) {
        m_scenes[i]->Load();
    }
    --g_assetManager.m_folderDepth;
    rage_DebugLog("... Cut scene script load done.");
}

/** pongCutSceneManager::Unload @ 0x82348018 | size: 0x14C */
void pongCutSceneManager::Unload() {
    for (int i = 0; i < m_scenes.m_count; ++i) {
        delete m_scenes[i];
    }
    m_scenes.Clear();

    for (int i = 0; i < m_scripts.m_count; ++i) {
        delete m_scripts[i];
    }
    m_scripts.Clear();
}

/**
 * pongCutSceneManager::Process @ 0x82347E90 | size: 0x188
 *
 * Starts the scene that a message triggers. The introduction of a match is
 * only shown in an arena; elsewhere the scene is reported as left out.
 */
void pongCutSceneManager::Process(const pongMessage* message) {
    if (message->m_id == msgCS::kPlayCSMatchIntro) {
        const gdLevelData* const level = GetActiveLevel();
        if (level == nullptr || level->m_bIsUnlockable) {
            PostGameMessage(msgCS::kSceneBypass, kEventSendNow, 0, nullptr);
            return;
        }
    }
    if (!IsCutSceneMessage(message->m_id)) {
        return;
    }
    for (int i = 0; i < m_scenes.m_count; ++i) {
        pongCutScene* const scene = m_scenes[i];
        if (scene->m_pNameData->m_triggerMessageId != message->m_id) {
            continue;
        }
        pongCutScenePlayer* const player = g_pCutScenePlayer;
        player->m_pScene = scene;
        ResetLastCharacterAnimation();
        player->m_pScene->Reset();
        PostGameMessage(msgCS::kSceneStart, kEventSendNow, 0, nullptr);
        player->m_pScene->Play();
        player->m_isPlaying = true;
    }
}

/** pongCutSceneManager::AddActionTypes @ 0x82348168 | size: 0x6F8. The addresses are those of the CreateObject functions. */
void pongCutSceneManager::AddActionTypes(XmlTree& script) {
    const gdCutSceneData cutScene;
    script.AddNodeType(cutScene);  // 0x82347040
    const gdCSActionDoTogetherData actionDoTogether;
    script.AddNodeType(actionDoTogether);  // 0x823470E8
    const gdCSActionDoInOrderData actionDoInOrder;
    script.AddNodeType(actionDoInOrder);  // 0x82347180
    const gdCSActionLoopData actionLoop;
    script.AddNodeType(actionLoop);  // 0x82347218
    const gdCSActionIfData actionIf;
    script.AddNodeType(actionIf);  // 0x823472B8
    const gdCSActionElseData actionElse;
    script.AddNodeType(actionElse);  // 0x82347370
    const gdCSActionWaitData actionWait;
    script.AddNodeType(actionWait);  // 0x82347408
    const gdCSActionCamAnimData actionCamAnim;
    script.AddNodeType(actionCamAnim);  // 0x823474A8
    const gdCSActionCharAnimData actionCharAnim;
    script.AddNodeType(actionCharAnim);  // 0x82347548
    const gdCSActionCharVisibleData actionCharVisible;
    script.AddNodeType(actionCharVisible);  // 0x823475F8
    const gdCSActionPlayAudioData actionPlayAudio;
    script.AddNodeType(actionPlayAudio);  // 0x82347698
    const gdCSActionLvlAnimData actionLvlAnim;
    script.AddNodeType(actionLvlAnim);  // 0x82347740
    const gdCSActionLvlAmbAnimData actionLvlAmbAnim;
    script.AddNodeType(actionLvlAmbAnim);  // 0x823477D8
    const gdCSActionCharAmbAnimData actionCharAmbAnim;
    script.AddNodeType(actionCharAmbAnim);  // 0x82347878
    const gdCSActionShowAllAmbientsData actionShowAllAmbients;
    script.AddNodeType(actionShowAllAmbients);  // 0x82347920
}
