/**
 * fx_ambient_mgr.cpp — fxAmbientMgr, the bystanders and the audience of a level
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "fx_ambient_mgr.hpp"

#include <cstdio>
#include <cstring>
#include <new>

#include "game/audio/pong_audio_manager.hpp"
#include "game/camera/replay_data.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_level_data.hpp"
#include "game/level/lvl_level.hpp"
#include "game/level/lvl_level_mgr.hpp"
#include "game/match/pong_message_ids.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/data/xml_field_types.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/game_loop_types.h"
#include "rage/resource_memory.hpp"
#include "rage/sys_param.hpp"

extern gameLoop* g_pShell;                              // @ 0x825EAB30
extern gdReplayMgr* g_pReplayMgr;                       // @ 0x8271A2EC

extern "C" void XMemFree(void* memory, uint32_t attributes);        // @ 0x820C02D0
extern "C" int _stricmp(const char* first, const char* second);     // @ 0x82433A40
extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, empty in the shipped game
/** Binds an XML attribute to a field. @ 0x821A8F58 */
extern void RegisterSerializedField(void* object, const char* name, void* field, const void* type, int flags);

int32_t g_ambientVersion = 0;           // @ 0x826064FC  see kFirstVersion
int32_t g_crowdVersion = 0;             // @ 0x82606504
bool g_hasPigeon = false;               // @ 0x82606671  set once the English level is loaded
bool g_hasPigeonDied = true;            // @ 0x825C2CDA  its sound was played

sysParam g_noAmbientsOption("noambients");      // @ 0x825D0EF0
sysParam g_noAudienceOption("noaudience");      // @ 0x825D0F50
sysParam g_debugCrowdOption("debugcrowd");      // @ 0x825D0F64  only one spectator of each kind

namespace {

constexpr float    kMegabyte       = 1048576.0f;        // @ 0x8207A294
constexpr int32_t  kFirstVersion   = 0x89;              // of the resource files
constexpr uint32_t kPhysicalMemory = 0xE0010000;        // attributes for XMemFree
constexpr const char* kAmbientFolder = "$/fx/ambient";
constexpr const char* kJudgeSits = "jdg_sit_stn";

int32_t ToBytes(float megabytes) {
    return static_cast<int32_t>(megabytes * kMegabyte);
}

void FreeBuffer(void* buffer) {
    if (buffer != nullptr) {
        rage_UntrackMemory(buffer);
        XMemFree(buffer, kPhysicalMemory);
    }
}

/** Reads a resource file into a buffer and restores the object in it. */
template <typename T>
T* LoadIntoBuffer(void* buffer, float bufferSize, const char* name, int32_t version) {
    uint32_t base;
    uint32_t size;
    void* const object = rage_ReloadResource(buffer, ToBytes(bufferSize), name, version, &base, &size);
    if (object == nullptr) {
        return nullptr;
    }
    const rage::ResourceMap map(object, base, size);
    return new (object) T(map);
}

template <typename T>
T* FindByName(T* pFirst, const char* pName) {
    while (pFirst != nullptr && std::strcmp(pName, pFirst->m_pName) != 0) {
        pFirst = pFirst->m_pNext;
    }
    return pFirst;
}

void RestartAnimation(fxLvlAnim* pAnimation) {
    pAnimation->Restart();
    pAnimation->m_runCount = 0;
    if (pAnimation->m_pAnimation != nullptr) {
        pAnimation->m_pAnimation->m_time = 0.0f;
    }
}

void SetSide(fxCharacterAmbient* pFirst, bool isOnPosZSide) {
    for (fxCharacterAmbient* pAmbient = pFirst; pAmbient != nullptr; pAmbient = pAmbient->m_pNext) {
        pAmbient->m_isOnPosZSide = isOnPosZSide;
    }
}

template <typename T>
void SetShown(T* pFirst, bool isShown) {
    for (T* pAmbient = pFirst; pAmbient != nullptr; pAmbient = pAmbient->m_pNext) {
        pAmbient->m_isShown = isShown;
    }
}

}  // namespace

// ── Node ────────────────────────────────────────────────────────────────────

fxAmbientMgr::fxAmbientMgr()
    : m_ambientVersion(g_ambientVersion + kFirstVersion), m_crowdVersion(g_crowdVersion + kFirstVersion) {}

/** fxAmbientMgr::CreateObject @ 0x8237DB58 | size: 0x108 (was xe_DB58) */
fxAmbientMgr* fxAmbientMgr::CreateObject() {
    void* const memory = ::operator new(sizeof(fxAmbientMgr));
    return memory != nullptr ? new (memory) fxAmbientMgr : nullptr;
}

/** fxAmbientMgr::~fxAmbientMgr @ 0x8237DC60 | size: 0x88 */
fxAmbientMgr::~fxAmbientMgr() {
    fxAmbientMgr::Terminate();
}

/** fxAmbientMgr::IsType @ 0x8237DB10 | size: 0x38 */
bool fxAmbientMgr::IsType(uint32_t typeId) const {
    return typeId == 0x825C2E7C || typeId == 0x825C93D0;
}

/** fxAmbientMgr::RegisterFields @ 0x8237E490 | size: 0x88 */
void fxAmbientMgr::RegisterFields() {
    RegisterSerializedField(this, "LvlAmbBufferSize", &m_ambientBufferSize, &g_floatFieldType, 0);
    RegisterSerializedField(this, "CrowdAmbBufferSize", &m_crowdBufferSize, &g_floatFieldType, 0);
    RegisterSerializedField(this, "AmbientBufferSize", &m_characterBufferSize, &g_floatFieldType, 0);
}

/** fxAmbientMgr::Initialize @ 0x8237DCE8 | size: 0x174 */
void fxAmbientMgr::Initialize() {
    if (m_pCharacterAmbients[0] != nullptr || m_pCharacterAmbients[1] != nullptr || m_pAmbients != nullptr) {
        Terminate();
    }
    m_pAmbientBuffer = rage_AllocateResourceMemory(ToBytes(m_ambientBufferSize));
    m_pCrowdBuffer = rage_AllocateResourceMemory(ToBytes(m_crowdBufferSize));
    m_pCharacterBuffer = m_characterBufferSize != 0.0f ? rage_AllocateResourceMemory(ToBytes(m_characterBufferSize))
                                                       : nullptr;
    RegisterMessageSink(this, 0x142);
    g_pAmbientMgr = this;
}

/** fxAmbientMgr::Terminate @ 0x8237DE60 | size: 0x128 */
void fxAmbientMgr::Terminate() {
    FreeBuffer(m_pAmbientBuffer);
    FreeBuffer(m_pCrowdBuffer);
    FreeBuffer(m_pCharacterBuffer);
    // These were parts of the buffers. The original would then destroy those that are not null.
    m_pAmbientBuffer = nullptr;
    m_pCrowdBuffer = nullptr;
    m_pCharacterBuffer = nullptr;
    m_pAmbients = nullptr;
    m_pCharacterAmbients[0] = nullptr;
    m_pCharacterAmbients[1] = nullptr;
    m_pCrowd = nullptr;

    if (m_pLevelAnimations != nullptr) {
        m_pLevelAnimations->Clear();
        m_pLevelAnimations = nullptr;
    }
}

/** fxAmbientMgr::Reset @ 0x8237DF88 | size: 0x1A0 */
void fxAmbientMgr::Reset() {
    if (m_pCrowd != nullptr) {
        if (g_noAudienceOption.IsSet()) {
            for (int i = 0; i < m_pCrowd->m_archetypeCount; ++i) {
                m_pCrowd->m_pArchetypes[i]->m_isShown = false;
            }
        }
        m_pCrowd->m_unk28 = false;
    }
    if (m_pLevelAnimations != nullptr) {
        for (fxLvlAnim* pAnimation = m_pLevelAnimations->m_pFirst; pAnimation != nullptr;
             pAnimation = pAnimation->m_pNext) {
            RestartAnimation(pAnimation);
        }
    }
    if (m_pAmbients != nullptr) {
        m_pAmbients->Reset();
        if (g_hasPigeon) {
            g_hasPigeonDied = false;
        }
    }
    for (int player = 0; player < 2; ++player) {
        if (m_pCharacterAmbients[player] != nullptr) {
            m_pCharacterAmbients[player]->Reset();
            SetSide(m_pCharacterAmbients[player], g_pGameData->m_unk40[player]);
        }
    }
    if (g_noAmbientsOption.IsSet()) {
        ShowAll(false, true);
    }
}

/** fxAmbientMgr::Update @ 0x8237E128 | size: 0x274 */
void fxAmbientMgr::Update() {
    const bool isRecording = g_pReplayMgr->m_state == gdReplayMgr::kRecording;
    const bool isPlaying = g_pReplayMgr->m_state == gdReplayMgr::kPlaying;

    if (m_pCrowd != nullptr) {
        m_pCrowd->Update();
    }
    if (m_pLevelAnimations != nullptr) {
        for (fxLvlAnim* pAnimation = m_pLevelAnimations->m_pFirst; pAnimation != nullptr;
             pAnimation = pAnimation->m_pNext) {
            pAnimation->Update();
        }
    }

    // Of the bystanders only the judge is the same in the replay.
    for (fxAmbient* pAmbient = m_pAmbients; pAmbient != nullptr; pAmbient = pAmbient->m_pNext) {
        if (std::strstr(pAmbient->m_pName, "judge") == nullptr) {
            pAmbient->Update();
        } else if (isPlaying) {
            const replayJudgeSample& sample = g_pReplayMgr->m_judge.m_sample;
            pAmbient->ShowPose(static_cast<const AnimClip*>(sample.m_pClip), sample.m_clipTime);
        } else {
            pAmbient->Update();
            const fxAmbAnim* const pCurrent = pAmbient->m_animations.m_pCurrent;
            if (isRecording && pCurrent != nullptr && pCurrent->m_pFrame != nullptr) {
                g_pReplayMgr->RecordJudgeSample(pCurrent->m_pClip, pAmbient->m_animations.m_time);
            }
        }
    }

    if (g_hasPigeon && !g_hasPigeonDied) {
        const fxAmbient* const pPigeon = FindByName(m_pAmbients, "pigeon");
        // In its second animation it is hit.
        if (pPigeon != nullptr && pPigeon->m_animations.m_pFirst->m_pNext == pPigeon->m_animations.m_pCurrent) {
            const rage::audVector position = {-0.168f, 1.88f, -9.5f};
            g_hasPigeonDied = true;
            pongAudioManager* const pAudio = static_cast<pongAudioManager*>(g_pAudioManager);
            pAudio->Play3dSound("LS_DP_ENGLAND:BIRD_DEATH", pAudio->m_pSpeechGroup, position, 1.0f, -1);
        }
    }

    for (fxCharacterAmbient* pAmbient : m_pCharacterAmbients) {
        if (pAmbient != nullptr) {
            pAmbient->Update();
        }
    }
}

/** fxAmbientMgr::Draw @ 0x8237E3A0 | size: 0xF0 */
void fxAmbientMgr::Draw() {
    if (m_pCrowd != nullptr) {
        const int count = g_debugCrowdOption.IsSet() ? 1 : m_pCrowd->m_archetypeCount;
        for (int i = 0; i < count; ++i) {
            const fxCrowdArchetype& archetype = *m_pCrowd->m_pArchetypes[i];
            if (archetype.m_isShown) {
                archetype.m_pGfx->AddToBuckets();
            }
        }
    }
    if (m_pAmbients != nullptr) {
        m_pAmbients->AddToBuckets();
    }
    for (fxCharacterAmbient* pAmbient : m_pCharacterAmbients) {
        if (pAmbient != nullptr) {
            pAmbient->AddToBuckets();
        }
    }
}

// ── Messages ────────────────────────────────────────────────────────────────

/** fxAmbientMgr::OnMessage @ 0x8237E518 | size: 0x114 (was fxAmbientMgr_rtti_A980_1) */
void fxAmbientMgr::OnMessage(const pongMessage* pMessage) {
    if (pMessage->m_id == msgGame::kEnterPreGame) {
        for (int player = 0; player < 2; ++player) {
            SetSide(m_pCharacterAmbients[player], g_pGameData->m_unk40[player]);
        }
    } else if (pMessage->m_id == msgGame::kEnterReplay) {
        PlayAnimation(g_pLevelDataManager->GetLevel(g_pGameData->m_level)->m_pJudgeName, kJudgeSits, true);
    }
    ShowPoint(pMessage);
    if (m_pCrowd != nullptr) {
        m_pCrowd->OnMessage(pMessage);
    }
}

/** fxAmbientMgr::ShowPoint @ 0x8237EBC8 | size: 0x160 (was pg_EBC8_h) */
void fxAmbientMgr::ShowPoint(const pongMessage* pMessage) {
    const char* const pJudge = g_pLevelDataManager->GetLevel(g_pGameData->m_level)->m_pJudgeName;
    if (pJudge == nullptr) {
        return;
    }
    // His left and right depend on the side of the table where he sits.
    const fxAmbient* const pAmbient = FindByName(m_pAmbients, pJudge);
    const bool isOnPosXSide = pAmbient == nullptr || pAmbient->m_matrix.m_aRows[3].x >= 0.0f;

    int player;
    if (pMessage->m_id == msgGame::kPointScoredA) {
        player = 0;
    } else if (pMessage->m_id == msgGame::kPointScoredB) {
        player = 1;
    } else {
        return;
    }
    const bool isLeft = g_pGameData->m_unk40[player] == isOnPosXSide;
    PlayAnimation(pJudge, isLeft ? "jdg_pnt_lft" : "jdg_pnt_rgt", true);
    PlayAnimation(pJudge, kJudgeSits, false);
}

// ── Loading ─────────────────────────────────────────────────────────────────

/** fxAmbientMgr::LoadLevel @ 0x8237E630 | size: 0x158 (was ke_E630) */
void fxAmbientMgr::LoadLevel() {
    const gdLevelData* const pLevel = g_pLevelDataManager->GetLevel(g_pGameData->m_level);
    const gdLevelData* const pPrevious = m_level >= 0 ? g_pLevelDataManager->GetLevel(m_level) : nullptr;
    const bool isNew = pLevel != pPrevious;
    m_level = g_pGameData->m_level;

    fiAssetManager_PushFolder(&g_assetManager, kAmbientFolder);
    if (pLevel != nullptr) {
        const lvlLevelMgr& levels = *static_cast<const lvlLevelMgr*>(g_pLevelMgr);
        const lvlLevel* const pModel = g_pShell->m_bClearColor ? levels.m_pFrontEndLevel : levels.m_pLevel;
        m_pLevelAnimations = pModel != nullptr ? pModel->m_pAnimations : nullptr;
        if (isNew) {
            LoadAmbients(*pLevel);
        }
    }
    --g_assetManager.m_folderDepth;

    if (pLevel != nullptr) {
        if (isNew) {
            LoadCrowd(*pLevel);
        }
        if (_stricmp("dp_england", pLevel->m_pName) == 0) {
            g_hasPigeon = true;
        }
    }
}

/** fxAmbientMgr::LoadAllAmbients @ 0x8237E788 | size: 0x88 (was pg_E788_g) */
void fxAmbientMgr::LoadAllAmbients() {
    fiAssetManager_PushFolder(&g_assetManager, kAmbientFolder);
    for (int i = 0; i < g_pLevelDataManager->m_levelCount; ++i) {
        if (const gdLevelData* const pLevel = g_pLevelDataManager->GetLevel(i)) {
            LoadAmbients(*pLevel);
        }
    }
    --g_assetManager.m_folderDepth;
}

/** fxAmbientMgr::LoadAmbients @ 0x8237E9F0 | size: 0x108 (was ke_E9F0) */
void fxAmbientMgr::LoadAmbients(const gdLevelData& level) {
    const int32_t version = g_ambientVersion + kFirstVersion;
    if (m_pAmbients != nullptr) {
        m_pAmbients->~fxAmbient();
        m_pAmbients = nullptr;
    }
    char name[0x100];
    snprintf(name, sizeof(name), "%s/%s", "$/resource/ambients", level.m_pName);
    rage_debugLog("loading ambient resource for level '%s'...", level.m_pName);
    m_pAmbients = LoadIntoBuffer<fxAmbient>(m_pAmbientBuffer, m_ambientBufferSize, name, version);
    rage_debugLog("ambient resource load complete");
    m_ambientVersion = version;
}

/** fxAmbientMgr::LoadCrowd @ 0x8237ED28 | size: 0x1C4 (was ke_ED28) */
void fxAmbientMgr::LoadCrowd(const gdLevelData& level) {
    if (!level.m_bHasCrowd) {
        return;
    }
    const int32_t version = g_crowdVersion + kFirstVersion;
    if (m_pCrowd != nullptr) {
        m_pCrowd->~fxCrowdManager();
        m_pCrowd = nullptr;
    }
    char name[0x100];
    snprintf(name, sizeof(name), "%s/%s_%s", "$/resource/crowd", level.m_pName, "std");
    rage_debugLog("loading crowd resource for level: %s", level.m_pName);
    m_pCrowd = LoadIntoBuffer<fxCrowdManager>(m_pCrowdBuffer, m_crowdBufferSize, name, version);

    // Everybody begins with any of the animations for the first mood.
    for (fxCrowdArchetype* const pArchetype : m_pCrowd->m_pArchetypes) {
        const fxCrowdAnimSet& anims = *m_pCrowd->m_pAnims[pArchetype->m_series - 1][kCrowdIdle];
        pArchetype->m_pPlayer->Queue(anims.GetRandom());
    }
    rage_debugLog("crowd resource load complete");
    m_crowdVersion = version;
}

/** fxAmbientMgr::PrepareMatch @ 0x8237EAF8 | size: 0xD0 (was pg_EAF8_g) */
void fxAmbientMgr::PrepareMatch() {
    if (m_pCrowd != nullptr) {
        m_pCrowd->ChooseSpectators();
        m_pCrowd->m_pOrder30->Shuffle();
        m_pCrowd->m_pOrder34->Shuffle();
        for (int i = 0; i < m_pCrowd->m_archetypeCount; ++i) {
            m_pCrowd->m_pArchetypes[i]->m_pGfx->m_slotList = m_pCrowd->m_pOrder30->Next();
        }
    }
    if (m_pAmbients != nullptr) {
        m_pAmbients->ConnectToSkeleton();
    }
    for (fxCharacterAmbient* pAmbient : m_pCharacterAmbients) {
        if (pAmbient != nullptr) {
            pAmbient->ConnectToSkeleton();
        }
    }
}

// ── Requests ────────────────────────────────────────────────────────────────

/** fxAmbientMgr::PlayAnimation @ 0x8237E8E8 | size: 0x70 (was util_E8E8) */
bool fxAmbientMgr::PlayAnimation(const char* pName, const char* pAnimation, bool isImmediate) {
    fxAmbient* const pAmbient = FindByName(m_pAmbients, pName);
    return pAmbient != nullptr && pAmbient->Play(pAnimation, isImmediate);
}

/** fxAmbientMgr::RestartLevelAnimation @ 0x8237E810 | size: 0xD8 (was fxAmbientMgr_E810_2hr) */
bool fxAmbientMgr::RestartLevelAnimation(const char* pAnimation) {
    for (fxLvlAnim* pEntry = m_pLevelAnimations->m_pFirst; pEntry != nullptr; pEntry = pEntry->m_pNext) {
        if (pEntry->m_pAnimation != nullptr && std::strcmp(pAnimation, pEntry->m_pAnimation->m_pClip->m_name) == 0) {
            RestartAnimation(pEntry);
            if (pEntry->m_state == fxLvlAnim::kStopped) {
                pEntry->m_state = fxLvlAnim::kPlaying;
            }
            return true;
        }
    }
    return false;
}

/** fxAmbientMgr::ShowAll @ 0x8237E958 | size: 0x94 (was fxAmbientMgr_E958_p39) */
void fxAmbientMgr::ShowAll(bool isShown, bool isForced) {
    if (!isForced && g_noAmbientsOption.IsSet()) {
        return;
    }
    SetShown(m_pAmbients, isShown);
    for (fxCharacterAmbient* pAmbient : m_pCharacterAmbients) {
        SetShown(pAmbient, isShown);
    }
}
