/**
 * pong_draw_bucket.cpp — Lists of what is drawn, in the order of drawing
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/pong_draw_bucket.hpp"

#include <cstdlib>
#include <cstring>

#include "game/camera/camera_viewport.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "game/pong_graphics_manager.hpp"
#include "game/pong_level_view.hpp"
#include "game/pong_shadow_map.hpp"
#include "game/screen_capture.hpp"
#include "graphics/d3d_device.hpp"
#include "graphics/draw_frames.h"
#include "graphics/grc_device.hpp"
#include "graphics/grc_state.hpp"
#include "platform/host_scene.hpp"
#include "platform/new_memory.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/grmodel/grm_internal.hpp"
#include "rage/grmodel/grm_model.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "rage/misc/rage_cm_types.hpp"
#include "rage/time_manager.hpp"

pongDrawBucketManager* g_pDrawBucketManager = nullptr;  // @ 0x826064F4

/** The order in which the buckets are drawn. @ 0x825C5888 */
static const int s_drawOrder[] = {17, 18, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 19, 20, 21, 22, -1};

/** Names of pongDrawBucket::Sort. @ 0x825C5874 */
static const char* const s_sortNames[] = {"None", "BackToFront", "FrontToBack", "DrawOrder", "State"};

static constexpr float kMipmapBias = -1.0f;    // @ 0x825C5938
bool g_isMipmapBiasEnabled = false;            // @ 0x826064E2  adds kMipmapBias; nothing sets it

static float GetDefaultMipmapBias() {
    return g_isMipmapBiasEnabled ? kMipmapBias : 0.0f;
}

static uint32_t GetFloatBits(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

// ── Callbacks ────────────────────────────────────────────────────────────────────────────────────

struct DrawCallback {
    const char*  m_pName;
    netCallback* m_pCallback;
};
/** The first one stands for no callback and has an empty name; InitStatics sets the others. @ 0x825C58E8 */
static DrawCallback s_callbacks[9] = {{"", nullptr}, {"", nullptr}, {"", nullptr},
                                      {"", nullptr}, {"", nullptr}, {"", nullptr}};

static void SetCallback(int index, const char* pName, void* pFunction) {
    s_callbacks[index].m_pName = pName;
    s_callbacks[index].m_pCallback = new netCallback{nullptr, pFunction, nullptr, netCallback::kPlain};
}

static void InvokeCallback(int index) {
    if (s_callbacks[index].m_pCallback != nullptr) {
        s_callbacks[index].m_pCallback->Invoke(nullptr);
    }
}

/** Index of a name, or the number of names if there is none like it. The first name is not looked at by the caller. */
static int FindCallback(const char* pName) {
    int i = 0;
    while (i < 9 && _stricmp(pName, s_callbacks[i].m_pName) != 0) {
        ++i;
    }
    return i;
}

// ── pongDrawBucket ───────────────────────────────────────────────────────────────────────────────

/** pongDrawBucket::pongDrawBucket @ 0x82224F40 | size: 0x130 */
pongDrawBucket::pongDrawBucket(int size)
    : m_sort(kNone), m_preDrawCallback(0), m_postDrawCallback(0), m_bEnabled(true) {
    for (int list = 0; list < 2; ++list) {
        m_entryCounts[list] = 0;
        m_entries[list].Resize(size);
        for (int i = 0; i < size; ++i) {
            m_entries[list][i] = nullptr;
        }
        for (int i = 0; i < kMaxEntries; ++i) {
            m_order[list][i] = static_cast<uint8_t>(i);
        }
    }
    m_name[0] = '\0';
}

/** pongDrawBucket::~pongDrawBucket @ 0x82225070 | size: 0xE0 */
pongDrawBucket::~pongDrawBucket() {
    m_name[0] = '\0';
    m_sort = kNone;
    for (int list = 0; list < 2; ++list) {
        for (int i = 0; i < m_entries[list].GetCount(); ++i) {
            m_entries[list][i] = nullptr;
        }
        m_entryCounts[list] = 0;
    }
    m_postDrawCallback = 0;
    m_preDrawCallback = 0;
}

/** pongDrawBucket::Load @ 0x82225150 | size: 0x1F0 */
void pongDrawBucket::Load(rage::fiBaseTokenizer* pTokenizer) {
    char text[32];

    m_sort = kNone;
    if (fiAsciiTokenizer_CheckTokenNoCase(pTokenizer, "BucketSort:", 1)) {
        pTokenizer->GetToken(text, sizeof(text));
        int sort = 1;
        while (sort < 5 && _stricmp(text, s_sortNames[sort]) != 0) {
            ++sort;
        }
        if (sort < 5) {
            m_sort = sort;
        } else {
            rage_DebugLog("pongDrawBucket::Load() - unknown sort type '%s' for bucket '%s'", text, m_name);
        }
    }

    m_postDrawCallback = 0;
    m_preDrawCallback = 0;
    if (fiAsciiTokenizer_CheckTokenNoCase(pTokenizer, "PreDrawCallback:", 1)) {
        pTokenizer->GetToken(text, sizeof(text));
        const int callback = FindCallback(text);
        if (callback < 9) {
            m_preDrawCallback = callback;
        } else {
            rage_DebugLog("pongDrawBucket::Load() - unknown pre-draw callback '%s' for bucket '%s'", text, m_name);
        }
    }
    if (fiAsciiTokenizer_CheckTokenNoCase(pTokenizer, "PostDrawCallback:", 1)) {
        pTokenizer->GetToken(text, sizeof(text));
        const int callback = FindCallback(text);
        if (callback < 9) {
            m_postDrawCallback = callback;
        } else {
            rage_DebugLog("pongDrawBucket::Load() - unknown post-draw callback '%s' for bucket '%s'", text, m_name);
        }
    }
}

static const pongDrawBucket* s_pSortedBucket = nullptr;    // @ 0x826064F0  for CompareEntries

/** For qsort, on elements of m_order. @ 0x82226F00 | size: 0x78 */
static int CompareEntries(const void* pLeft, const void* pRight) {
    const atArray<pongRenderable*>& entries = s_pSortedBucket->m_entries[g_phFrameIndex];
    const pongRenderable* const pLeftEntry = entries[*static_cast<const uint8_t*>(pLeft)];
    const pongRenderable* const pRightEntry = entries[*static_cast<const uint8_t*>(pRight)];
    if (pLeftEntry->m_sortKey < pRightEntry->m_sortKey) {
        return -1;
    }
    return pLeftEntry->m_sortKey > pRightEntry->m_sortKey ? 1 : 0;
}

/** pongDrawBucket::Sort @ 0x82225340 | size: 0x110 */
void pongDrawBucket::Sort() {
    if (m_sort == kNone || m_sort == kState) {
        return;
    }
    const uint32_t list = g_phFrameIndex;
    for (int i = 0; i < m_entryCounts[list]; ++i) {
        m_order[list][i] = static_cast<uint8_t>(i);
    }
    if (m_sort == kBackToFront) {
        for (int i = 0; i < m_entryCounts[list]; ++i) {
            m_entries[list][i]->m_sortKey = -m_entries[list][i]->m_sortKey;
        }
    }
    s_pSortedBucket = this;
    qsort(m_order[list], m_entryCounts[list], 1, CompareEntries);
    s_pSortedBucket = nullptr;
}

/** pongDrawBucket::Draw @ 0x82225D90 | size: 0x328 */
void pongDrawBucket::Draw(int bucket) {
    InvokeCallback(m_preDrawCallback);
    if (m_bEnabled) {
        const uint32_t list = g_phFrameCounter;
        pongDrawBucket_SetDefaultStates(bucket);

        grcLightGroup defaultLights;
        defaultLights.Reset(-1);
        for (float& component : defaultLights.m_ambient.f) {
            component = 1.0f;
        }

        // Entries without a light group are first given to the sorter, which draws them shader by shader.
        auto* pManager = g_pDrawBucketManager;
        const int passCount = pManager->m_pSorter != nullptr && m_sort == kState ? 2 : 1;

        const gdLevelData* const pLevel = pongGetCurrentLevel();

        grmShaderSorter* pPreviousSorter = nullptr;
        for (int pass = passCount - 1; pass >= 0; --pass) {
            if (pass == 1) {
                pPreviousSorter = grmShaderSorter::s_pActive;
                grmShaderSorter::s_pActive = pManager->m_pSorter;
            }
            grcState_SetLightingGroup(defaultLights);
            for (int i = 0; i < m_entryCounts[list]; ++i) {
                pongRenderable* const pEntry = m_entries[list][m_order[list][i]];
                const int group = pEntry->m_lightGroup;
                if (pass == 1) {
                    if (group < 0) {
                        pEntry->Render(bucket);
                    }
                } else if (group >= 0) {
                    if (pLevel != nullptr) {
                        grcState_SetLightingGroup(pLevel->GetLights(group));
                    }
                    pEntry->Render(bucket);
                    if (passCount == 1) {
                        grcState_SetLightingGroup(defaultLights);
                    }
                } else if (passCount == 1) {
                    pEntry->Render(bucket);
                }
            }
            pManager = g_pDrawBucketManager;
            if (pass == 1) {
                pManager->m_pSorter->Draw();
                pManager = g_pDrawBucketManager;
                grmShaderSorter::s_pActive = pPreviousSorter;
            }
        }
        // TODO: for bucket -1 the original also starts something in the command buffer (command 0x84000000, an
        // inlined library function). No configuration can have that bucket: there would have to be 24 of them, and
        // the manager would read in front of its array.
    }
    InvokeCallback(m_postDrawCallback);
}

// ── States ───────────────────────────────────────────────────────────────────────────────────────

static void SetDefault(int state, int32_t value) {
    g_grcDefaultState[state] = value;
    grcSetState(state, value);
}

/** pongDrawBucket_SetDefaultSamplerStates @ 0x82225450 | size: 0x140 */
void pongDrawBucket_SetDefaultSamplerStates() {
    grcState_Reset();
    for (int sampler = 0; sampler < 16; ++sampler) {
        const float mipmapBias = GetDefaultMipmapBias();
        g_pD3DDevice->SetSamplerState(sampler, D3DSAMP_MIPFILTER, 0);
        g_pD3DDevice->SetSamplerState(sampler, D3DSAMP_MAGFILTER, 4);
        g_pD3DDevice->SetSamplerState(sampler, D3DSAMP_MINFILTER, 4);
        g_pD3DDevice->SetSamplerState(sampler, D3DSAMP_MAXANISOTROPY, 2);
        g_pD3DDevice->SetSamplerState(sampler, D3DSAMP_ADDRESSU, 0);
        g_pD3DDevice->SetSamplerState(sampler, D3DSAMP_ADDRESSV, 0);
        g_pD3DDevice->SetSamplerState(sampler, D3DSAMP_ADDRESSW, 0);
        g_pD3DDevice->SetSamplerState(sampler, D3DSAMP_MIPMAPLODBIAS, GetFloatBits(mipmapBias));
        g_pD3DDevice->SetSamplerState(sampler, D3DSAMP_TRILINEARTHRESHOLD, 3);
    }
}

/** pongDrawBucket_SetDefaultStates @ 0x82225590 | size: 0x800 */
void pongDrawBucket_SetDefaultStates(int bucket) {
    // Buckets 4 to 16 are drawn on the screen, and write alpha. 13 and 14 are the ones that ignore the cull mode.
    const bool isScreenBucket = bucket < 0 || (bucket >= 4 && bucket < 17);
    const int cullMode = bucket < 0 ? 1 : bucket == 13 || bucket == 14 ? 0 : 2;

    SetDefault(grcsAlphaBlend, bucket >= 1 && bucket <= 16 ? 1 : 0);
    SetDefault(grcsBlendSet, grcbsNormal);
    SetDefault(grcsAlphaTest, 0);
    SetDefault(grcsAlphaRef, 0);
    SetDefault(grcsDepthFunc, grccfLessEqual);
    SetDefault(grcsDepthTest, 1);
    SetDefault(grcsDepthWrite, 1);
    SetDefault(grcsColorWrite, isScreenBucket ? 15 : 7);
    SetDefault(grcsCullMode, cullMode);
    g_grcMaxLighting = grclmPoint;
    SetDefault(grcsLighting, grclmPoint);
    for (int i = 0; i < kGrcTextureStageCount; ++i) {
        g_grcDefaultTextureStages[i].m_pTexture = g_pNoneTexture;
        g_grcTextureStages[i].m_pTexture = g_pNoneTexture;
        const uint32_t bit = 1u << (i * 4);
        if (g_grcDeviceTextureStages[i].m_pTexture == g_pNoneTexture) {
            g_grmShaderFx_forceResetFlag &= ~bit;
        } else {
            g_grmShaderFx_forceResetFlag |= bit;
        }
    }
    pongDrawBucket_SetDefaultSamplerStates();

    // The effects of the bucket read the shadow map or its counterpart for the hidden pass.
    if (bucket == 17 || bucket == 18 || bucket == 0) {
        const pongShadowMap& shadowMap = *pongGetGraphicsManager()->m_pShadowMap;
        if (shadowMap.m_shadowTextureVar != 0) {
            grcEffect::SetGlobalVar(shadowMap.m_shadowTextureVar, bucket == 18 ? shadowMap.m_pFloor : shadowMap.m_pTable);
        }
    }

    SetRenderStateDefault(D3DRS_ALPHABLENDENABLE, bucket > 0 && bucket < 17 ? 1 : 0);
    SetRenderStateDefault(D3DRS_BLENDOP, 0);
    SetRenderStateDefault(D3DRS_SRCBLEND, 6);
    SetRenderStateDefault(D3DRS_DESTBLEND, 7);
    SetRenderStateDefault(D3DRS_ALPHATESTENABLE, 0);
    SetRenderStateDefault(D3DRS_ALPHAREF, 0);
    SetRenderStateDefault(D3DRS_ZFUNC, g_depthBufferFormat == D3DFMT_D24FS8 ? 6 : 3);
    SetRenderStateDefault(D3DRS_ZENABLE, 1);
    SetRenderStateDefault(D3DRS_ZWRITEENABLE, 1);
    SetRenderStateDefault(D3DRS_COLORWRITEENABLE, isScreenBucket ? 15 : 7);
    SetRenderStateDefault(D3DRS_CULLMODE, bucket < 0 ? 6 : bucket == 13 || bucket == 14 ? 0 : 2);

    SetSamplerStateDefault(D3DSAMP_MIPFILTER, 0);
    SetSamplerStateDefault(D3DSAMP_MAGFILTER, 4);
    SetSamplerStateDefault(D3DSAMP_MINFILTER, 4);
    SetSamplerStateDefault(D3DSAMP_MAXANISOTROPY, 2);
    SetSamplerStateDefault(D3DSAMP_ADDRESSU, 0);
    SetSamplerStateDefault(D3DSAMP_ADDRESSV, 0);
    SetSamplerStateDefault(D3DSAMP_ADDRESSW, 0);
    SetSamplerStateDefault(D3DSAMP_MIPMAPLODBIAS, GetFloatBits(GetDefaultMipmapBias()));
    SetSamplerStateDefault(D3DSAMP_TRILINEARTHRESHOLD, 3);
}

/** pongDrawBucket_ResetDevice @ 0x82226368 | size: 0xC0 */
void pongDrawBucket_ResetDevice() {
    rage::Matrix34 farAway = g_identityMatrix;
    farAway.m_aRows[3].x = 100.0f;
    farAway.m_aRows[3].y = 100.0f;
    farAway.m_aRows[3].z = 12356.0f;
    auto* const pViewport = g_pHudOverlay;
    pViewport->SetWorldMatrix(farAway, farAway);
    pViewport->SetWorldMatrix(g_identityMatrix, g_identityMatrix);
    grcState_Reset();
}

/** The callback "FogDisableCB": alpha is not written any more. @ 0x82226320 | size: 0x48 */
static void DisableAlphaWrite() {
    grcSetState(grcsColorWrite, 7);
}

/** Stands for the callbacks that do nothing in this build. */
static void DoNothing() {}

/** pongDrawBucket::InitStatics @ 0x822260B8 | size: 0x268 */
void pongDrawBucket::InitStatics() {
    if (s_callbacks[1].m_pCallback != nullptr) {
        rage_DebugLog("pongDrawBucket::InitStatics() - this function should only be called once!");
        return;
    }
    SetCallback(1, "FogEnableCB", reinterpret_cast<void*>(DoNothing));
    SetCallback(2, "FogDisableCB", reinterpret_cast<void*>(DisableAlphaWrite));
    SetCallback(3, "GfxDirtyCB", reinterpret_cast<void*>(pongDrawBucket_ResetDevice));
    SetCallback(4, "BeginPostFxCB", reinterpret_cast<void*>(pongPostEffects_BeginCallback));
    SetCallback(5, "EndPostFxCB", reinterpret_cast<void*>(pongPostEffects_EndCallback));
    SetCallback(6, "LevelAlpha1CB", reinterpret_cast<void*>(DoNothing));
    SetCallback(7, "MotionBlurBeginCB", reinterpret_cast<void*>(pongMotionBlur_BeginCallback));
    SetCallback(8, "MotionBlurEndCB", reinterpret_cast<void*>(pongMotionBlur_EndCallback));
}

// ── pongDrawBucketManager ────────────────────────────────────────────────────────────────────────

/** Inlined in the original. */
static void SetPointLight(grcLight& light, const FXLConstant& source, const FXLConstant& color, float intensity,
                                float falloff) {
    light.m_type = grcLight::kPoint;
    light.m_isNegative = false;
    light.m_bIsNegative = false;
    light.m_direction = {{0.0f, -1.0f, 0.0f}};
    light.m_position = source;
    light.m_color.f[0] = color.f[0];
    light.m_color.f[1] = color.f[1];
    light.m_color.f[2] = color.f[2];
    light.m_intensity = intensity;
    light.m_falloff = falloff;
}

/** pongDrawBucketManager::pongDrawBucketManager @ 0x82226F78 | size: 0x338 */
pongDrawBucketManager::pongDrawBucketManager() : m_uiBucketMask(0), m_effectsBucketMask(0), m_isHudImmediate(false) {
    newMemory_LeaveOn(m_bEnabled);
    m_configExt[0] = '\0';
    m_configBasename[0] = '\0';

    m_pLights = new grcLightGroup;
    m_pLights->m_count = 3;
    m_pLights->m_ambient = {{0.039215688f, 0.039215688f, 0.039215688f, 1.0f}};

    SetPointLight(m_pLights->m_lights[0], {{0.0f, 2.9f, -1.5f}}, {{1.0f, 0.9607843f, 0.92156863f}}, 1.3f, 4.8f);
    SetPointLight(m_pLights->m_lights[1], {{7.0f, 0.0f, 5.0f}}, {{1.0f, 1.0f, 1.0f}}, 0.5f, 25.0f);
    SetPointLight(m_pLights->m_lights[2], {{-6.0f, 0.0f, 5.0f}}, {{1.0f, 1.0f, 1.0f}}, 0.3f, 25.0f);

    m_pSorter = new grmShaderSorter(512, 4095);
    m_postEffects[1] = 0;
    m_postEffects[0] = 0;
}

/** pongDrawBucketManager::~pongDrawBucketManager @ 0x82227300 | size: 0x130 (deleting: 0x822272B0) — m_pLights
 *  and m_pSorter are not freed. */
pongDrawBucketManager::~pongDrawBucketManager() {
    for (int i = 0; i < m_buckets.GetCount(); ++i) {
        delete m_buckets[i];
    }
    m_buckets.Reset();
    m_configExt[0] = '\0';
    m_configBasename[0] = '\0';
    m_effectsBucketMask = 0;
    m_uiBucketMask = 0;
    g_pDrawBucketManager = nullptr;
}

/** Skips a bracket. Inlined in the original. */
static int SkipToken(rage::fiBaseTokenizer& tokenizer) {
    char token[64];
    token[0] = '\0';
    return tokenizer.GetToken(token, sizeof(token));
}

/** Reads the label in front of a value: whether it is the expected one, which nobody asks. Inlined in the original. */
static bool CheckLabel(rage::fiBaseTokenizer& tokenizer, const char* expected) {
    char label[64];
    label[0] = '\0';
    return tokenizer.GetToken(label, sizeof(label)) != 0 && _stricmp(expected, label) == 0;
}

/** pongDrawBucketManager::Load @ 0x82227430 | size: 0x438 — wrong numbers are only reported. */
void pongDrawBucketManager::Load() {
    strncpy(m_configBasename, "bucket", sizeof(m_configBasename));
    strncpy(m_configExt, "cfg", sizeof(m_configExt));
    pongDrawBucket::InitStatics();

    rage_DebugLog("loading draw bucket config file...");
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/settings");
    fiStream* const pStream = fiStream_OpenAll(&g_assetManager, m_configBasename, m_configExt, 0, true);
    --g_assetManager.m_folderDepth;
    if (pStream == nullptr) {
        rage_DebugLog("pongDrawBucketManager::Load() - cannot load draw bucket config file '%s.%s'", m_configBasename,
                      m_configExt);
    }
    rage::fiAsciiTokenizer tokenizer;
    grmStartTokenizer(tokenizer, "unavailable", pStream);

    tokenizer.ExpectToken("BucketCount:");
    const int bucketCount = tokenizer.GetInt();
    if (bucketCount < 1) {
        rage_DebugLog("pongDrawBucketManager::Load() - cannot have %d draw buckets!", bucketCount);
    } else if (bucketCount > kMaxBuckets) {
        rage_DebugLog("pongDrawBucketManager::Load() - cannot have more than %d draw buckets!", kMaxBuckets);
    }
    tokenizer.ExpectToken("DefaultBucket:");
    const uint32_t defaultBucket = tokenizer.GetInt();
    if (defaultBucket <= kMaxBuckets) {
        grmShader::s_defaultBucket = defaultBucket;
    } else {
        rage_DebugLog("pongDrawBucketManager::Load() - invalid default bucket: %d", defaultBucket);
    }

    m_buckets.Resize(bucketCount);
    for (int i = 0; i < bucketCount; ++i) {
        char name[32];
        CheckLabel(tokenizer, "DrawBucket:");
        tokenizer.rage::fiAsciiTokenizer::GetToken(name, sizeof(name));
        SkipToken(tokenizer);     // "{"
        if (_stricmp(name, "UI") == 0) {
            m_uiBucketMask = 1u << i;
        } else if (_stricmp(name, "Effects") == 0) {
            m_effectsBucketMask = 1u << i;
        }

        CheckLabel(tokenizer, "BucketSize:");
        const int size = tokenizer.GetInt();
        if (size < 1) {
            rage_DebugLog("pongDrawBucketManager::Load() - cannot have %d entries in draw bucket '%s'!", size, name);
        } else if (size > pongDrawBucket::kMaxEntries) {
            rage_DebugLog("pongDrawBucketManager::Load() - cannot have more than %d entries in bucket '%s'!",
                          pongDrawBucket::kMaxEntries, name);
        }
        m_buckets[i] = new pongDrawBucket(size);
        strncpy(m_buckets[i]->m_name, name, sizeof(m_buckets[i]->m_name));
        g_grmBucketNames[i] = m_buckets[i]->m_name;
        m_buckets[i]->Load(&tokenizer);
        SkipToken(tokenizer);     // "}"
    }

    m_buckets[15]->m_bEnabled = false;
    m_buckets[12]->m_bEnabled = false;
    if (m_buckets.GetCount() > 16) {
        m_buckets[16]->m_bEnabled = false;
    }
    rage_DebugLog("draw bucket config load done");
    if (pStream != nullptr) {
        fiStream_Close(pStream);
    }
}

/** pongDrawBucketManager::Clear @ 0x82227868 | size: 0x70 */
void pongDrawBucketManager::Clear(bool bothFrames) {
    for (int i = 0; i < m_buckets.GetCount(); ++i) {
        m_buckets[i]->m_entryCounts[g_phFrameIndex] = 0;
        if (bothFrames) {
            m_buckets[i]->m_entryCounts[g_phFrameCounter] = 0;
        }
    }
}

/** pongDrawBucketManager::AddEntry @ 0x822278D8 | size: 0xE8 — an entry that does not fit is only reported. */
void pongDrawBucketManager::AddEntry(pongRenderable* renderable, uint32_t bucketMask) {
    if (!m_bEnabled) {
        return;
    }
    renderable->SaveDrawData();
    const uint32_t list = g_phFrameIndex;
    for (int i = 0; i < m_buckets.GetCount() && bucketMask != 0; ++i, bucketMask >>= 1) {
        if ((bucketMask & 1) == 0) {
            continue;
        }
        pongDrawBucket* const pBucket = m_buckets[i];
        atArray<pongRenderable*>& entries = pBucket->m_entries[list];
        if (++pBucket->m_entryCounts[list] > entries.GetCount()) {
            rage_DebugLog("pongDrawBucket::AddEntry() - adding more than %d entries to bucket '%s'", entries.GetCount(),
                          pBucket->m_name);
        }
        entries[pBucket->m_entryCounts[list] - 1] = renderable;
    }
}

/**
 * Not part of the original: the place in s_drawOrder where drawing begins. While the match is paused, the still picture of
 * pongScreenCapture hides everything in front of the bucket "UI". Until it begins to fade, the host leaves that out.
 */
static int GetFirstVisible(const pongDrawBucketManager& manager) {
    if (!hostScene_SkipsHidden()) {
        return 0;
    }
    const uint32_t list = g_phFrameCounter;
    for (int i = 0; i < manager.m_buckets.GetCount(); ++i) {
        if (manager.m_uiBucketMask != 1u << s_drawOrder[i]) {
            continue;
        }
        const pongDrawBucket& bucket = *manager.m_buckets[s_drawOrder[i]];
        for (int entry = 0; bucket.m_bEnabled && entry < bucket.m_entryCounts[list]; ++entry) {
            for (const pongScreenCapture& capture : g_pScreenCaptureMgr->m_captures) {
                if (bucket.m_entries[list][entry] == &capture && capture.m_bWanted) {
                    // As in pongPostEffects_EndCallback.
                    for (bool(&castsShadow)[pongShadowMap::kFrameCount] : g_pShadowMap->m_bCastsShadow) {
                        castsShadow[list] = false;
                    }
                    return i;
                }
            }
        }
        break;
    }
    return 0;
}

/** pongDrawBucketManager::Draw @ 0x822279C0 | size: 0xF0 */
void pongDrawBucketManager::Draw() {
    if (!m_bEnabled) {
        return;
    }
    if (const FXLHANDLE timeVar = pongGetGraphicsManager()->m_globalShaderTimeVar) {
        grcEffect::SetGlobalVar(timeVar, g_timeManager.m_time);
    }
    for (int i = GetFirstVisible(*this); i < m_buckets.GetCount(); ++i) {
        m_buckets[s_drawOrder[i]]->Draw(s_drawOrder[i]);
    }
}
