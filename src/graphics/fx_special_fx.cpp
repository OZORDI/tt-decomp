/**
 * fx_special_fx.cpp — the particle effects of the levels
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "fx_special_fx.hpp"

#include <cstring>
#include <new>

#include "game/camera/camera_viewport.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_level_data.hpp"
#include "graphics/grc_sprite.hpp"
#include "graphics/grc_state.hpp"
#include "graphics/grc_texture.hpp"
#include "physics/ph_bound_layout.hpp"
#include "rage/fiAsciiTokenizer.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/spin_lock.h"

extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, empty in the shipped game

extern void* g_pHudOverlay;                             // @ 0x825EBAA0  the current cameraViewport
extern void* g_pDrawBucketManager;                      // @ 0x826064F4
extern "C" float g_cm_frameTime;                            // @ 0x825CAEC0
extern rage::cmMatrix34 g_identityMatrix;               // @ 0x825CB800

fxSpecialFx* g_pSpecialFx = nullptr;                    // @ 0x826066F8

namespace {

constexpr uint32_t kTypeId     = 0x825C2AB8;
constexpr float    kSortKey    = 1000.0f;
constexpr uint32_t kBucketMask = 2;

}  // namespace

// ── Effects ──────────────────────────────────────────────────────────────────────────────────────

/** fxEffect::~fxEffect @ 0x82427338 | size: 0xD0 (was atSingleton_7338_fw). The emitters stay. */
fxEffect::~fxEffect() {
    for (int i = 0; i < m_instances.GetCount(); ++i) {
        delete m_instances[i];
    }
}

/** fxEffectTable::~fxEffectTable @ 0x82427238 | size: 0xFC (was atSingleton_7238) */
fxEffectTable::~fxEffectTable() {
    for (int i = 0; i < m_effects.GetCount(); ++i) {
        delete m_effects.GetValue(i);
    }
}

/** fxEffectTable::Find @ 0x82426E78 | size: 0x8C (was game_6E78) */
fxEffect* fxEffectTable::Find(const char* pName) const {
    fxEffect* const* const ppEffect = m_effects.Find(pName);
    return ppEffect != nullptr ? *ppEffect : nullptr;
}

// ── fxSpecialFx ──────────────────────────────────────────────────────────────────────────────────

/** fxSpecialFx::~fxSpecialFx @ 0x824270A0 | size: 0x198 (was atSingleton_70A0_g). Deletes the kinds of particles. */
fxSpecialFx::~fxSpecialFx() {
    for (int i = 0; i < m_table.m_effects.GetCount(); ++i) {
        const fxEffect& effect = *m_table.m_effects.GetValue(i);
        for (int j = 0; j < effect.m_instances.GetCount(); ++j) {
            const rmPtxEmitter& emitter = *effect.m_instances[j]->m_pEmitter;
            for (int k = 0; k < emitter.m_entries.GetCount(); ++k) {
                delete emitter.m_entries[k]->m_pSystem->m_pBirth;
            }
        }
    }
    for (int i = 0; i < m_levelCount; ++i) {
        m_levelEmitters[i].Reset();
    }
    m_levelCount = 0;
}

/** fxSpecialFx::IsType @ 0x82426F08 | size: 0x38 */
bool fxSpecialFx::IsType(uint32_t typeId) const {
    return typeId == kTypeId || typeId == TYPE_SG_NODE;
}

/** fxSpecialFx::GetTypeName @ 0x82426F40 | size: 0xC */
const char* fxSpecialFx::GetTypeName() const {
    return "fxSpecialFx";
}

/** fxSpecialFx::Initialize @ 0x82427408 | size: 0xC4 */
void fxSpecialFx::Initialize() {
    PreLoadProperties();
    fiAssetManager_PushFolder(&g_assetManager, "$/fx/tex");
    m_pTexture = g_pGrcTextureFactory->Create("fx_particles_4x4.dds");
    --g_assetManager.m_folderDepth;
    for (int i = 0; i < g_pLevelDataManager->m_levelCount; ++i) {
        ++m_levelCount;
        LoadLevel(g_pLevelDataManager->GetLevel(i)->m_pName, i);
    }
}

/** fxSpecialFx::LoadLevel @ 0x82427600 | size: 0x264 (was rage_7600) */
void fxSpecialFx::LoadLevel(const char* pName, int32_t level) {
    fiAssetManager_PushFolder(&g_assetManager, "$/rmptx/levelfx");
    fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, pName, "levelfx", 1, true);
    --g_assetManager.m_folderDepth;
    if (pStream == nullptr) {
        return;
    }
    // The name is that of the current level and not of the one that is read.
    rage::fiAsciiTokenizer tokenizer;
    tokenizer.Start(g_pLevelDataManager->GetLevel(g_pGameData->m_level)->m_pName, pStream);
    const int count = tokenizer.MatchIntField("");    // labels are skipped, and are not in the image
    for (int i = 0; i < count; ++i) {
        tokenizer.SkipToken("");
        char name[256];
        while (tokenizer.ReadLine(name, 64, '\n', true) == 0) {
        }
        rage::cmVec4 position;
        tokenizer.MatchVector3NoStageField("", &position.x);
        if (m_isLocked) {
            rage_DebugLog("Not Allowed to Load PTX Effects at this point");
            continue;
        }
        if (AddEmitter(name) == nullptr) {
            continue;
        }
        rmPtxEmitter* const pEmitter = TakeEmitter(name, -1, 0, true, -1.0f);
        m_levelEmitters[level].Append(16) = pEmitter;
        pEmitter->m_lastMatrix.m_aRows[3] = position;
        pEmitter->m_matrix.m_aRows[3] = position;
        pEmitter->Start();
    }
    fiStreamBuf_Close(pStream);
}

/** fxSpecialFx::AddEmitter @ 0x82427868 | size: 0x15C */
rmPtxEmitter* fxSpecialFx::AddEmitter(const char* pName) {
    fxEffect* pEffect = m_table.Find(pName);
    if (pEffect == nullptr) {
        pEffect = new fxEffect;
        std::strcpy(pEffect->m_name, pName);
        m_table.m_effects.Insert(pName, pEffect);
    }
    fiAssetManager_PushFolder(&g_assetManager, "$/rmptx/rmptxemitter");
    rmPtxEmitter* const pEmitter = rmPtxEmitter::Create(pName, &g_rmPtxShaderGroup);
    --g_assetManager.m_folderDepth;
    if (pEmitter == nullptr) {
        return nullptr;
    }
    auto* const pInstance = new fxEffect::Instance;
    pEffect->m_instances.Append(16) = pInstance;
    pInstance->m_pEmitter = pEmitter;
    return pEmitter;
}

/** fxSpecialFx::TakeEmitter @ 0x824279C8 | size: 0xB0 (was fxSpecialFx_79C8_p46) */
rmPtxEmitter* fxSpecialFx::TakeEmitter(const char* pName, int32_t /*unused1*/, int32_t /*unused2*/, bool /*unused3*/,
                                       float /*unused4*/) {
    const fxEffect* const pEffect = m_table.Find(pName);
    if (pEffect == nullptr) {
        return nullptr;
    }
    for (int i = 0; i < pEffect->m_instances.GetCount(); ++i) {
        fxEffect::Instance& instance = *pEffect->m_instances[i];
        if (!instance.m_unk00 && !instance.m_isUsed) {
            instance.m_unk00 = true;
            instance.m_isUsed = true;
            return instance.m_pEmitter;
        }
    }
    return nullptr;
}

/** fxSpecialFx::Reset @ 0x824274E8 | size: 0x118. Stops everything and starts the effects of the current level. */
void fxSpecialFx::Reset() {
    m_level = g_pGameData->m_level;
    m_isLocked = false;
    for (int i = 0; i < m_table.m_effects.GetCount(); ++i) {
        const fxEffect& effect = *m_table.m_effects.GetValue(i);
        for (int j = 0; j < effect.m_instances.GetCount(); ++j) {
            effect.m_instances[j]->m_isUsed = false;
            effect.m_instances[j]->m_pEmitter->Reset();
        }
    }
    for (int i = 0; i < m_levelEmitters[m_level].GetCount(); ++i) {
        m_levelEmitters[m_level][i]->Start();
    }
}

/** fxSpecialFx::Restart @ 0x824274D0 | size: 0x18 */
void fxSpecialFx::Restart() {
    m_level = g_pGameData->m_level;
}

/** fxSpecialFx::Update @ 0x82427A78 | size: 0x90 */
void fxSpecialFx::Update() {
    for (int i = 0; i < m_table.m_effects.GetCount(); ++i) {
        const fxEffect& effect = *m_table.m_effects.GetValue(i);
        for (int j = 0; j < effect.m_instances.GetCount(); ++j) {
            effect.m_instances[j]->m_pEmitter->Update(g_cm_frameTime);
        }
    }
}

/** fxSpecialFx::Render @ 0x82427B08 | size: 0x20 */
void fxSpecialFx::Draw() {
    m_sortKey = kSortKey;
    pongDrawBucket_AddEntry(static_cast<pongDrawBucketManager*>(g_pDrawBucketManager), static_cast<pongRenderable*>(this),
                            kBucketMask);
}

/** fxSpecialFx::Render @ 0x82427B28 | size: 0x118 (was fxSpecialFx_rtti_9840_0) */
void fxSpecialFx::Render(int) {
    grcSprite_SetCamera();
    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(g_identityMatrix, g_identityMatrix);
    const atArray<rmPtxEmitter*>& emitters = m_levelEmitters[g_pGameData->m_level];
    for (int i = 0; i < emitters.GetCount(); ++i) {
        grcState_Reset();
        grcSetTexture(m_pTexture);
        const rmPtxEmitter& emitter = *emitters[i];
        sysSpinLock_Enter(&g_rmPtxLock);
        for (int j = 0; j < emitter.m_entries.GetCount(); ++j) {
            emitter.m_entries[j]->m_pSystem->Draw();
        }
        sysSpinLock_Leave(&g_rmPtxLock);
    }
}
