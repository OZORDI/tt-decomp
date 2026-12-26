/**
 * pong_shadow_map.cpp — Shadows of the players and the ball
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/pong_shadow_map.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "game/ball/pong_ball.hpp"
#include "game/ball/pong_paddle.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/player_slots.hpp"
#include "game/level/lvl_level.hpp"
#include "game/level/lvl_level_mgr.hpp"
#include "game/player/pong_player.hpp"
#include "game/pong_draw_bucket.hpp"
#include "game/pong_drawable.hpp"
#include "game/pong_graphics_manager.hpp"
#include "game/pong_level_view.hpp"
#include "game/pong_post_effects.hpp"
#include "graphics/grc_device.hpp"
#include "graphics/grc_draw.hpp"
#include "graphics/grc_effect.hpp"
#include "graphics/grc_immediate.hpp"
#include "graphics/grc_matrix.hpp"
#include "graphics/grc_state.hpp"
#include "graphics/grc_texture.hpp"
#include "platform/host_shadows.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/grmodel/grm_internal.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "rage/grmodel/grm_shader_group.hpp"
#include "rage/math/dot_product.hpp"
#include "rage/math/refined_estimate.hpp"
#include "rage/math/rounded_product.hpp"
#include "rage/rmcore/rmc_drawable.hpp"
#include "rage/sys_param.hpp"
#include "game/data/gd_level_data.hpp"
#include "rage/misc/rage_cm_types.hpp"

using rage::Matrix34;
using rage::cmVec4;

extern "C" {
}
extern void* g_pPlayerMgr;    // @ 0x82606430
void* AnimSkeletonData_FindBone(void* pSkeletonData, const char* pName, unsigned int unused2,
                                unsigned int unused3);             // @ 0x8214B8D8
struct pongPlayer;
const grcLightGroup& pongPlayer_GetLights(pongPlayer* player);     // @ 0x8218E640

sysParam PARAM_noshadowdraw("noshadowdraw");      // @ 0x825CA3D8
sysParam PARAM_noselfshadows("noselfshadows");    // @ 0x825CA3EC
sysParam PARAM_shadowtest("shadowtest");          // @ 0x825CA400  shows the textures on the screen

// Techniques, see pongGraphicsManager.
int32_t g_selfShadowVariant = -1;      // @ 0x825C909C
int32_t g_preShadowVariant = -1;       // @ 0x825C90A0
int32_t g_netShadowVariant = -1;       // @ 0x825C90A4
int32_t g_blurShadowVariant = -1;      // @ 0x825C90A8
int32_t g_noBlurShadowVariant = -1;    // @ 0x825C90AC

grmShaderGroup* g_pShadowShaderGroup = nullptr;    // @ 0x826063DC
grmShader* g_pShadowDepthShader = nullptr;         // @ 0x826063E0
grmShader* g_pShadowMapShader = nullptr;           // @ 0x826063E4

static bool g_bShowsTargets = false;               // @ 0x826063D3
static bool g_bUsesFewPixelRegisters = false;      // @ 0x826063D9  nothing sets it
static FXLConstant s_misc;                         // @ 0x82617DF0
static bool s_clearsDepth = true;                  // @ 0x825D4AF0
static int32_t s_boneLevel = -10;                  // @ 0x825D4A88  the level g_shadowBones was filled in
static float s_tableBlur = 4.0f;                   // @ 0x825C90BC
static float s_ballEdge = 1.5f;                    // @ 0x825C9C8C
static float s_intensityMapScale = 0.3f;           // @ 0x825C4890
/** What unlocking a target leaves in it. @ 0x825CA438 */
static grcResolveFlags s_resolveFlags = {true, true, 0xFF000000, 1.0f, 0};

static constexpr uint32_t kWhite = 0xFFFFFFFF;
static constexpr uint32_t kHalfWhite = 0x80FFFFFF;
static constexpr int kDepthPixelRegisters = 32;
static constexpr float kPlaneDistance = 0.001f;    // between a plane and what is drawn on it
static constexpr float kFloorX = 1.75f;            // @ 0x825CA4A0  of the texture that the floor already has
static constexpr float kFloorZ = 2.0f;             // @ 0x825CA4A4

static pongPlayer* GetPlayer(int player) {
    return plrPlayerMgr::GetPlayer(player);
}

static const FXLConstant* AsConstants(const void* pVectors) {
    return static_cast<const FXLConstant*>(pVectors);
}

static void SetMatrices(FXLHANDLE var, const cameraMatrix44* pMatrices, int count) {
    ++grcEffect::s_globalVarCount;
    FXLEffectPool_SetMatrixArray(grcEffect::s_pPool, var, AsConstants(pMatrices), count);
}

// ── The net ──────────────────────────────────────────────────────────────────────────────────────

/** The net of the table in g_pLevelMgr; only what its shadow needs. */
struct pongShadowNet {
    struct Part {
        uint32_t     m_skippedBeforeDrawable;  // +0x00
        rmcDrawable* m_pDrawable;        // +0x04
    };

    void Draw() const;

    uint8_t    m_skippedBeforeMatrix[0x10];
    Matrix34 m_matrix;                 // +0x10
    uint8_t    m_skippedAfterMatrix[0x8C];
    Part*      m_pParts[3];              // +0xDC
    bool       m_bVisible;               // +0xE8
};

/** pongShadowNet::Draw @ 0x822434A0 | size: 0xDC */
void pongShadowNet::Draw() const {
    static constexpr uint32_t kBucket = 6;
    for (const Part* const pPart : m_pParts) {
        if (pPart != nullptr && m_bVisible) {
            pPart->m_pDrawable->Draw(m_matrix, kBucket, 0, nullptr);
        }
    }
}

// ── Life cycle ───────────────────────────────────────────────────────────────────────────────────

/** pongShadowCaster::pongShadowCaster @ 0x82144180 | size: 0xD8 — the clips and the angles are not set. */
pongShadowCaster::pongShadowCaster() : m_bEnabled(false), m_depthBias(-0.005f), m_set(0) {
    m_camera.Identity();
    m_composite = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f},
                    {0.0f, 0.0f, 0.0f, 1.0f}}};
    m_color = {};
    m_reservedAfterColor = {};
    m_reservedBeforeNearClip = {};
}

/** pongShadowLevel::pongShadowLevel @ 0x82144258 | size: 0x258 */
pongShadowLevel::pongShadowLevel() : m_casterCount(0), m_boundsCount(0), m_blur(6.0f), m_selfBlur(3.0f) {
    std::memcpy(m_name, "uninitilized", sizeof("uninitilized"));
    for (pongShadowCaster& caster : m_casters) {
        caster.m_bEnabled = true;
        caster.m_camera.Identity();
        caster.m_camera.m_aRows[3].x = 3.15f;
        caster.m_camera.m_aRows[3].y = 2.7f;
        caster.m_camera.m_aRows[3].z = -1.287f;
        caster.m_color = {1.0f, 0.803f, 0.739f, 0.9788f};
        caster.m_nearClip = 8.5f;
        caster.m_farClip = 50.0f;
        caster.m_fieldOfView = 40.0f;
        caster.m_aspectRatio = 4.0f / 3.0f;
    }
    const auto place = [this](int caster, float x, float y, float z, float intensity) {
        cmVec4& position = m_casters[caster].m_camera.m_aRows[3];
        position.x = x;
        position.y = y;
        position.z = z;
        m_casters[caster].m_color.w = intensity;
    };
    place(0, -4.5f, 11.8f, 2.287f, 0.32f);
    place(1, 4.9f, 10.0f, 3.468f, 0.5f);
    place(2, -0.102f, 10.0f, 5.741f, 1.01f);
}

/** pongShadowMap::pongShadowMap @ 0x821444B0 | size: 0x1B0 */
pongShadowMap::pongShadowMap()
    : m_pLevels(nullptr), m_pLevel(nullptr), m_bEnabled(!PARAM_noshadowdraw.IsSet()), m_pTable(nullptr),
      m_pFloor(nullptr), m_pReservedAfterFloor(nullptr), m_shadowmapMiscVar(0), m_shadowmapShadowColorVar(0), m_shadowmapLightCompositMatrixVar(0),
      m_shadowPoissonVar(0),
      m_intensityMapScaleVar(0), m_playerAlpha{1.0f, 1.0f}, m_bCastsShadow{}, m_selfShadowCount(0), m_pBall(nullptr) {
    s_misc = FXLConstant();
}

static void ReleaseTarget(grcRenderTarget* pTarget) {
    if (pTarget != nullptr) {
        pTarget->Release();
    }
}

/** pongShadowMap::~pongShadowMap @ 0x821446B0 | size: 0x1D8 */
pongShadowMap::~pongShadowMap() {
    delete g_pShadowMapShader;
    delete g_pShadowDepthShader;
    delete[] m_pLevels;
    m_pLevels = nullptr;
    ReleaseTarget(m_pFloor);
    ReleaseTarget(m_pTable);
    ReleaseTarget(m_pReservedAfterFloor);
    ReleaseTarget(m_pReservedBeforeSelfShadow);
    for (int light = 0; light < kLightCount; ++light) {
        for (int row = 0; row < kRowCount; ++row) {
            if (grcRenderTarget* const pTarget = m_pSelfShadow[row][light]) {
                pTarget->ReleaseInPlace();
            }
        }
    }
}

/** pongShadowMap::LoadLevel @ 0x82144888 | size: 0x728 */
void pongShadowMap::LoadLevel(int level) {
    static constexpr float kMinLightOffset = 1e-05f;
    static constexpr float kSelfShadowBias = -0.005f;
    static constexpr float kMinIntensity = 0.0001f;

    pongShadowLevel& settings = m_pLevels[level];
    std::sprintf(settings.m_name, g_pLevelDataManager->GetLevel(level)->m_pLevelName);

    fiAssetManager_PushFolder(&g_assetManager, "tune/shadows");
    if (fiStream* const pStream = fiStream_OpenAll(&g_assetManager, settings.m_name, "txt", 0, true)) {
        rage::fiAsciiTokenizer tokenizer;
        grmStartTokenizer(tokenizer, "Shadows", pStream);
        const auto readVector3 = [&tokenizer](const char* pName, cmVec4& value) {
            if (fiAsciiTokenizer_CheckToken(&tokenizer, pName, true)) {
                tokenizer.GetVector3NoStage(&value.x);
            }
        };
        const auto readVector4 = [&tokenizer](const char* pName, cmVec4& value) {
            if (fiAsciiTokenizer_CheckToken(&tokenizer, pName, true)) {
                tokenizer.GetVector4NoStage(&value.x);
            }
        };
        const auto skipFloat = [&tokenizer](const char* pName) {
            if (fiAsciiTokenizer_CheckToken(&tokenizer, pName, true)) {
                tokenizer.GetFloat();
            }
        };

        if (fiAsciiTokenizer_CheckToken(&tokenizer, "Bounds:", true)) {
            settings.m_boundsCount = tokenizer.GetInt();
            if (settings.m_boundsCount > pongShadowLevel::kMaxBounds) {
                rage_DebugLog("Too many bounds specified (Max=%d)", pongShadowLevel::kMaxBounds);
            }
            for (int i = 0; i < settings.m_boundsCount; ++i) {
                if (i < pongShadowLevel::kMaxBounds) {
                    readVector3("BoundOffset:", settings.m_bounds[i].m_offset);
                    readVector3("BoundSize:", settings.m_bounds[i].m_size);
                }
            }
            if (fiAsciiTokenizer_CheckToken(&tokenizer, "Shadows:", true)) {
                settings.m_casterCount = tokenizer.GetInt();
                if (settings.m_casterCount > pongShadowLevel::kMaxCasters) {
                    rage_DebugLog("Too many shadows specified (Max=%d)", pongShadowLevel::kMaxCasters);
                }
            } else {
                rage_DebugLog("Number of casters not specified, assuming %d (OLD STYLE)", 3);
                settings.m_casterCount = 3;
            }
            for (int i = 0; i < settings.m_casterCount; ++i) {
                if (i >= pongShadowLevel::kMaxCasters) {
                    continue;
                }
                pongShadowCaster& caster = settings.m_casters[i];
                cmVec4& position = caster.m_camera.m_aRows[3];
                readVector3("LightPosition:", position);
                readVector4("ShadowColor:", caster.m_color);
                skipFloat("ShadowBlur:");
                if (fiAsciiTokenizer_CheckToken(&tokenizer, "ShadowSet:", true)) {
                    caster.m_set = tokenizer.GetInt();
                }
                if (std::fabs(position.x) < kMinLightOffset && std::fabs(position.z) < kMinLightOffset) {
                    position.x = 0.001f;
                }
                if (caster.m_set > 0) {
                    caster.m_depthBias = kSelfShadowBias;
                }
            }
            if (fiAsciiTokenizer_CheckToken(&tokenizer, "ShadowBlur:", true)) {
                settings.m_blur = tokenizer.GetFloat();
            }
            skipFloat("SelfShadowBlur:");
        } else {
            // As in the original there is room for four bounds only: the last three would go to the start of the next
            // level. No file of the game has this old form.
            pongShadowBounds* const pBounds = settings.m_bounds;
            settings.m_boundsCount = 3;
            settings.m_casterCount = 3;
            for (int i = 0; i < pongShadowLevel::kMaxCasters; ++i) {
                readVector3("LightPosition:", settings.m_casters[i].m_camera.m_aRows[3]);
                readVector4("ShadowColor:", settings.m_casters[i].m_color);
                skipFloat("ShadowBlur:");
                readVector3("BoundOffset:", pBounds[i].m_offset);
                readVector3("BoundSize:", pBounds[i].m_size);
            }
        }
        if (settings.m_casterCount < pongShadowLevel::kMaxCasters) {
            // The second light of the players starts as a copy of the first.
            settings.m_casters[5] = settings.m_casters[3];
            settings.m_casters[6] = settings.m_casters[4];
            settings.m_casterCount = pongShadowLevel::kMaxCasters;
        }
        fiStream_Close(pStream);
    }
    for (int i = 0; i < settings.m_casterCount; ++i) {
        if (settings.m_casters[i].m_color.w < kMinIntensity) {
            settings.m_casters[i].m_bEnabled = false;
        }
    }
    --g_assetManager.m_folderDepth;
    g_shadowBones[0][0] = -1;
    g_shadowBones[1][0] = -1;
}

/** pongShadowMap::Init @ 0x82144FB0 | size: 0x1E8 */
void pongShadowMap::Init() {
    g_shadowBones[0][0] = -1;
    g_shadowBones[1][0] = -1;
    g_pShadowShaderGroup = g_pGrmShaderFactory->CreateGroup();
    g_pShadowDepthShader = g_pGrmShaderFactory->Create("pong_shadowdepth", 0, nullptr);
    g_pShadowDepthShader->Load("pong_shadowdepth", 0, nullptr, nullptr);
    g_pShadowMapShader = g_pGrmShaderFactory->Create("pong_shadowmap", 0, nullptr);
    g_pShadowMapShader->Load("pong_shadowmap", 0, nullptr, nullptr);
    m_shadowTextureVar = grcEffect::LookupGlobalVar("ShadowTexture", true);
    m_shadowDepthTextureVar = grcEffect::LookupGlobalVar("ShadowDepthTexture", true);
    m_shadowDepthLinearTextureVar = grcEffect::LookupGlobalVar("ShadowDepthLinearTexture", true);
    m_shadowDepth2TextureVar = grcEffect::LookupGlobalVar("ShadowDepth2Texture", true);
    m_shadowDepth2LinearTextureVar = grcEffect::LookupGlobalVar("ShadowDepth2LinearTexture", true);
    m_shadowmapShadowColorVar = grcEffect::LookupGlobalVar("Shadowmap_ShadowColor", true);
    m_shadowmapLightCompositMatrixVar = grcEffect::LookupGlobalVar("Shadowmap_LightCompositMatrix", true);
    m_shadowmapMiscVar = grcEffect::LookupGlobalVar("Shadowmap_Misc", true);
    m_shadowPoissonVar = grcEffect::LookupGlobalVar("Shadow_Poisson", true);
    m_intensityMapScaleVar = grcEffect::LookupGlobalVar("IntensityMapScale", true);
    CreateTargets();
}

/** pongShadowMap::CreateTargets @ 0x82145198 | size: 0x230 */
void pongShadowMap::CreateTargets() {
    const pongPostEffects& effects = *static_cast<const pongPostEffects*>(g_renderContext);
    const int width = effects.m_width;
    const int height = effects.m_height;
    if (PARAM_shadowtest.IsSet()) {
        g_bShowsTargets = true;
    }
    grcRenderTargetParams params;
    params.m_bFloat = false;
    params.m_multiSample = 0;
    params.m_bHasTexture = true;
    params.m_bHasSurface = true;
    params.m_bPlaceAfter = true;
    params.m_pPrevious = nullptr;
    params.m_format = 0;
    for (int light = 0; light < kLightCount; ++light) {
        const auto create = [&params](const char* pName, int targetWidth, int targetHeight) {
            return g_pGrcTextureFactory->CreateRenderTarget(pName, grcRenderTarget::kDepthBuffer, targetWidth,
                                                            targetHeight, 32, &params);
        };
        params.m_bHierarchicalZ = false;
        m_pSelfShadow[0][light] = create("SelfShadowDepthBuffer1", 640, 480);
        m_pSelfShadow[1][light] = create("SelfShadowDepthBuffer2", 640, 480);
        m_pSelfShadow[kNearest][light] = create("SelfShadowDepthBuffer2med", 1120, 704);
        params.m_bHierarchicalZ = false;
        m_pSelfShadow[kOnlyOne][light] = create("SelfShadowDepthBuffer2high", 1440, 1280);
    }
    params.m_bFloat = false;
    params.m_multiSample = 4;
    params.m_bHierarchicalZ = true;
    params.m_bPlaceAfter = true;
    params.m_pPrevious = nullptr;
    params.m_format = 2;
    m_pTable = g_pGrcTextureFactory->CreateRenderTarget("ShadowCompositeTable", grcRenderTarget::kPermanent, width / 2,
                                                        height / 2, 32, &params);
    m_pFloor = g_pGrcTextureFactory->CreateRenderTarget("ShadowCompositeFloor", grcRenderTarget::kPermanent, width / 2,
                                                        height / 2, 32, &params);
}

// ── One frame ────────────────────────────────────────────────────────────────────────────────────

/** pongShadowMap::GetSelfShadow @ 0x821453C8 | size: 0x90 */
grcRenderTarget* pongShadowMap::GetSelfShadow(int player, int light) const {
    return FindSelfShadow(player, light);
}

inline grcRenderTarget* pongShadowMap::FindSelfShadow(int player, int light) const {
    grcRenderTarget* const pNone = static_cast<grcRenderTarget*>(static_cast<void*>(g_pNoneTexture));
    if (!m_pLevel->m_casters[pongShadowLevel::GetPlayerCaster(player, light)].m_bEnabled) {
        return pNone;
    }
    if (m_selfShadowCount < 2) {
        return player == m_nearestPlayer ? m_pSelfShadow[kOnlyOne][light] : pNone;
    }
    if (player == m_nearestPlayer) {
        return m_pSelfShadow[kNearest][light];
    }
    // The other player has only one light.
    return light > 0 ? pNone : m_pSelfShadow[player][light];
}

/** Looks up the bones of both players. Inlined in the original. */
void pongShadowMap::UpdateBones() {
    static const char* const s_boneNames[kShadowBoneCount] = {
        "head",     "neck",        "neck",    "pelvis",      "neck",    "arm_r",  "spine03",  "arm_r",       "arm_r",
        "elbow_r",  "arm_r",       "elbow_r", "elbow_r",     "wrist_r", "wrist_r", "finger_13_r", "wrist_r", "finger_33_r",
        "neck",     "arm_l",       "spine03", "arm_l",       "arm_l",   "elbow_l", "elbow_l", "wrist_l",     "wrist_l",
        "finger_13_l", "wrist_l",  "finger_43_l", "arm_r",   "hip_r",   "arm_l",  "hip_l",    "pelvis",      "hip_r",
        "hip_r",    "knee_r",      "knee_r",  "ankle_r",     "ankle_r", "toe_r",  "pelvis",   "hip_l",       "hip_l",
        "knee_l",   "knee_l",      "ankle_l", "ankle_l",     "toe_l",
    };    // @ 0x825C90D0
    for (int player = 0; player < kPlayerCount; ++player) {
        for (int i = 0; i < kShadowBoneCount; ++i) {
            const pongPlayer* const pPlayer = GetPlayer(player);
            if (pPlayer == nullptr) {
                continue;
            }
            const AnimSkeleton* const pSkeleton = pPlayer->m_creature->m_skeleton;
            if (pSkeleton == nullptr) {
                continue;
            }
            if (const void* const pBone = AnimSkeletonData_FindBone(pSkeleton->m_data, s_boneNames[i], 0, 0)) {
                g_shadowBones[player][i] = static_cast<const crBoneData*>(pBone)->m_index;
            } else {
                rage_DebugLog("pongShadowMap::GenerateShadowMaps() - Missing bone data for %s", s_boneNames[i]);
            }
        }
    }
}

/** The shadows of a player on himself come from the first two lights he is drawn with. Inlined in the original. */
void pongShadowMap::UpdatePlayerLights() {
    static constexpr float kMinIntensity = 0.0001f;
    for (int player = 0; player < kPlayerCount; ++player) {
        void* const pPlayer = GetPlayer(player);
        if (pPlayer == nullptr) {
            continue;
        }
        const grcLightGroup& lights = pongPlayer_GetLights(static_cast<pongPlayer*>(pPlayer));
        for (int light = 0; light < kLightCount; ++light) {
            const FXLConstant& position = lights.m_lights[light].m_position;
            m_pLevel->m_casters[pongShadowLevel::GetPlayerCaster(player, light)].m_camera.m_aRows[3] = {
                position.f[0], position.f[1], position.f[2], position.f[3]};
        }
        for (int light = 0; light < kLightCount; ++light) {
            if (lights.m_lights[light].m_intensity < kMinIntensity) {
                m_pLevel->m_casters[pongShadowLevel::GetPlayerCaster(player, light)].m_bEnabled = false;
            }
        }
    }
}

/** Inlined in the original. */
void pongShadowMap::UpdateNearestPlayer() {
    float distances[kPlayerCount];
    for (int player = 0; player < kPlayerCount; ++player) {
        distances[player] = 1e+08f;
        if (GetPlayer(player) != nullptr && m_bCastsShadow[player][g_phFrameCounter]) {
            const Matrix34& matrix = *g_pGameData->m_pPlayerMatrices[player];
            const cmVec4 offset =
                matrix.m_aRows[3] - pongCameraMgr_GetViewport(g_pCameraMgr)->m_camera.m_aRows[3];
            distances[player] = rage::RefinedLength(rage::DotProduct3(offset, offset));
        }
    }
    m_nearestPlayer = distances[1] < distances[0] ? 1 : 0;
}

/** Draws all textures side by side on the screen, for option -shadowtest. Inlined in the original. */
void pongShadowMap::ShowTargets() {
    const int screenWidth = g_screenWidth;
    const int screenHeight = g_screenHeight;
    grcState_Reset();
    const int width = screenWidth;
    const int height = screenHeight;
    grcClear(true, 0, true, 1.0f, 0);
    grcSetState(grcsAlphaBlend, 1);
    grcSetState(grcsAlphaTest, 0);
    grcState_FlushIfNeeded();
    const auto draw = [](grcRenderTarget* pTarget, int x1, int y1, int x2, int y2, uint32_t color) {
        grcSetTexture(pTarget);
        const int targetHeight = pTarget->GetHeight();
        grcBlit(x1, y1, x2, y2, 0.0f, 0, 0, pTarget->GetWidth(), targetHeight, {color});
    };
    draw(GetSelfShadow(0, 0), 0, 0, width / 2, height / 2, kWhite);
    draw(GetSelfShadow(0, 1), 0, 0, width / 2, height / 2, kHalfWhite);
    draw(GetSelfShadow(1, 0), width / 2, 0, width, height / 2, kWhite);
    draw(GetSelfShadow(1, 1), width / 2, 0, width, height / 2, kHalfWhite);
    draw(m_pTable, 0, height / 2, width / 2, height, kWhite);
    draw(m_pFloor, width / 2, height / 2, width, height, kWhite);
}

/** pongShadowMap::GenerateShadowMaps @ 0x82145458 | size: 0xED0 */
void pongShadowMap::GenerateShadowMaps() {
    if (m_pFloor == nullptr) {
        return;
    }
    int level = pongGetCurrentLevelIndex();
    if (level < 0) {
        return;
    }
    m_pLevel = &m_pLevels[level];
    const int ownLevel = g_pLevelDataManager->m_frontEndLevel;
    if (level == ownLevel || s_boneLevel != level || g_shadowBones[0][0] == -1) {
        UpdateBones();
        s_boneLevel = level;
        if (level != g_pLevelDataManager->m_frontEndLevel) {
            level = -1;    // no shadows in the first frame of a level
        }
    }
    UpdatePlayerLights();
    UpdateNearestPlayer();

    if (m_bEnabled && level >= 0) {
        const int32_t oldVariant = g_grmForcedVariant;
        g_pGrmOverrideShader = g_pShadowDepthShader;
        pongDrawBucket_SetDefaultStates(0);
        if (m_shadowTextureVar != 0) {
            grcEffect::SetGlobalVar(m_shadowTextureVar, m_pFloor);
        }
        s_resolveFlags.m_color = 0xFFFFFFFF;
        pongGetGraphicsManager()->SetPixelRegisters(kDepthPixelRegisters);

        for (int i = 0; i < kBoundsCount; ++i) {
            m_accumulated[i].m_center = cmVec4();
            m_accumulated[i].m_size = cmVec4();
            m_current[i].SetEmpty();
        }
        for (int set = 0; set < 3; ++set) {
            UpdateSceneBounds(set);
            for (int i = 0; i < m_pLevel->m_casterCount; ++i) {
                if (m_pLevel->m_casters[i].m_set != set || i >= 5) {
                    continue;
                }
                UpdateShadowBounds(set, m_pLevel->m_casters[i]);
                if (set == 0) {
                    for (int bounds = kFloor; bounds < kPlayers; ++bounds) {
                        m_accumulated[bounds].Add(m_current[bounds]);
                    }
                }
            }
        }

        const bool isVisible[kPlayerCount] = {!m_current[kPlayers].IsEmpty(), !m_current[kPlayers + 1].IsEmpty()};
        if (!isVisible[0] && m_nearestPlayer == 0) {
            m_nearestPlayer = 1;
        } else if (!isVisible[1] && m_nearestPlayer == 1) {
            m_nearestPlayer = 0;
        }
        m_selfShadowCount = isVisible[1] + isVisible[0];
        bool clears = true;
        for (int pass = 2; pass >= 0; --pass) {
            for (int set = 1; set <= 2; ++set) {
                DrawSelfShadows(set, pass, clears);
                clears = false;
            }
        }
        grcSetState(grcsColorWrite, 15);
        pongGetGraphicsManager()->SetPixelRegisters(g_bUsesFewPixelRegisters ? kDepthPixelRegisters : -1);
        s_resolveFlags.m_color = 0;
        hostShadows_BeginPlanes(*pongCameraMgr_GetViewport(g_pCameraMgr));
        DrawPlaneShadows(true);
        s_resolveFlags.m_color = 0xFFFFFFFF;
        DrawPlaneShadows(false);
        BlurTable();
        BlurFloor();
        hostShadows_EndPlanes();
        g_grmForcedVariant = oldVariant;
        g_pGrmOverrideShader = nullptr;
    } else {
        s_resolveFlags.m_color = 0xFFFFFFFF;
        const auto clear = [](grcRenderTarget* pColor, grcRenderTarget* pDepth, bool isDepth) {
            g_pGrcTextureFactory->LockRenderTarget(0, pColor, pDepth, 0, true);
            grcClear(!isDepth, 0xFFFFFFFF, isDepth, 1.0f, 0);
            g_pGrcTextureFactory->UnlockRenderTarget(0, nullptr);
        };
        clear(m_pTable, nullptr, false);
        clear(m_pFloor, nullptr, false);
        clear(nullptr, m_pSelfShadow[0][1], true);
        clear(nullptr, m_pSelfShadow[1][0], true);
        m_selfShadowCount = 2;
        m_nearestPlayer = -1;
    }
    grcState_SetDefaults();
    if (g_bShowsTargets) {
        ShowTargets();
    }
    pongGetGraphicsManager()->SetPixelRegisters(-1);
}

// ── Self shadows ─────────────────────────────────────────────────────────────────────────────────

/** pongShadowMap::DrawCasters @ 0x8214A980 | size: 0x2F4 */
void pongShadowMap::DrawCasters(int set, bool drawsFirst, bool drawsSecond, bool drawsBall) {
    const bool isDrawn[kPlayerCount] = {drawsFirst, drawsSecond};
    for (int player = 0; player < kPlayerCount; ++player) {
        if (set == 2 - player || !isDrawn[player] || GetPlayer(player) == nullptr ||
            !m_bCastsShadow[player][g_phFrameCounter]) {
            continue;
        }
        if (pongShowsFrontEndLevel() && set == 0 && m_shadowmapShadowColorVar != 0) {
            const FXLConstant color = {{0.0f, 0.0f, 0.0f, m_playerAlpha[player]}};
            grcEffect::SetGlobalVar(m_shadowmapShadowColorVar, &color, 1);
        }
        phUpdateObject& creature = *GetPlayer(player)->m_creature;
        creature.DrawShadow(set == 0, 1.0f);
        const pongPaddle* const pPaddle = GetPlayer(player)->m_pPaddle;
        pongGetGraphicsManager()->DrawWithOverrideShader(*pPaddle->m_pDrawable, pPaddle->m_frameMatrices[g_phFrameCounter],
                                                         false);
    }
    if (drawsBall && m_pBall != nullptr && m_bCastsShadow[kPlayerCount][g_phFrameCounter] &&
        pongGetCurrentLevelIndex() != g_pLevelDataManager->m_frontEndLevel) {
        m_pBall->DrawShadow(true, set == 0 ? 1.25f : 1.0f);
    }
}

/** pongShadowMap::DrawSelfShadows @ 0x8214A348 | size: 0x634 */
void pongShadowMap::DrawSelfShadows(int set, int pass, bool clears) {
    static const cmVec4 s_planeUps[3] = {{0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}};
    // @ 0x825CA450
    cameraViewport viewport;
    if (!s_clearsDepth) {
        s_clearsDepth = clears;
    }
    for (int i = 0; i < m_pLevel->m_casterCount; ++i) {
        const pongShadowCaster& description = m_pLevel->m_casters[i];
        if (description.m_set != set || !description.m_bEnabled) {
            continue;
        }
        const int player = i == 3 || i == 5 ? 0 : 1;
        const int light = i >= 5 ? 1 : 0;
        if (m_current[kPlayers + player].IsEmpty()) {
            continue;
        }
        int row;
        if (m_selfShadowCount < 2) {
            row = kOnlyOne;
        } else if (player == m_nearestPlayer) {
            row = kNearest;
        } else if (light != 0) {
            continue;
        } else {
            row = player;
        }
        if (row != pass + 1 && (pass != 0 || row != 0)) {
            continue;
        }
        grcRenderTarget* const pTarget = m_pSelfShadow[row][light];
        if (pTarget == nullptr) {
            continue;
        }

        g_pGrcTextureFactory->LockRenderTarget(0, nullptr, pTarget, 0, true);
        if (s_clearsDepth) {
            s_clearsDepth = false;
            grcClear(false, s_resolveFlags.m_color, true, 1.0f, 0);
        }
        if (!PARAM_noselfshadows.IsSet()) {
            const cmVec4 vertical = {0.0f, 1.0f, 0.0f, 0.0f};
            if (AimCaster(m_pLevel->m_casters[i], set == 0 ? s_planeUps[i] : vertical)) {
                pongShadowCaster& caster = m_pLevel->m_casters[i];
                g_pHudOverlay = &viewport;
                const Matrix34 camera = caster.m_camera;
                grcViewport_Apply();
                viewport.m_isPerspective = true;
                viewport.m_fieldOfView = caster.m_fieldOfView;
                viewport.m_farClip = caster.m_farClip;
                viewport.m_nearClip = caster.m_nearClip;
                viewport.m_aspectRatio = caster.m_aspectRatio;
                viewport.UpdatePerspective();
                viewport.SetCameraMatrix(&camera);
                viewport.SetWorldMatrix(g_identityMatrix, g_identityMatrix);

                const cameraViewport& current = *static_cast<cameraViewport*>(g_pHudOverlay);
                const cameraMatrix44 view = current.m_view;
                const cameraMatrix44 projection = current.m_projection;
                grcMultiply(caster.m_composite, projection, view);
                if (m_shadowmapLightCompositMatrixVar != 0) {
                    SetMatrices(m_shadowmapLightCompositMatrixVar, &caster.m_composite, 1);
                }
                grcState_FlushIfNeeded();
                g_grmForcedVariant = g_selfShadowVariant;
                DrawCasters(set, !m_current[kPlayers].IsEmpty(), !m_current[kPlayers + 1].IsEmpty(), true);
                g_grmForcedVariant = -1;
            }
        }
        grcState_Reset();
        grcSetState(grcsAlphaBlend, 0);
        grcSetState(grcsAlphaTest, 0);
        grcSetState(grcsDepthWrite, 1);
        grcState_FlushIfNeeded();
        g_pGrcTextureFactory->UnlockRenderTarget(0, &s_resolveFlags);
    }
    pongCameraMgr_UseViewport(g_pCameraMgr);
}

// ── Shadows on the floor and the table ───────────────────────────────────────────────────────────

/** Projects from a point on a plane. @ 0x82146328 | size: 0x140 */
static void GetProjectionOnPlane(cameraMatrix44& result, const cmVec4& plane, const cmVec4& light) {
    const float normal[4] = {plane.x, plane.y, plane.z, plane.w};
    const float point[4] = {light.x, light.y, light.z, 1.0f};
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            result.m[row][column] = -(normal[row] * point[column]);
        }
    }
    const float across = rage::RoundedProduct(plane.x, light.x);
    const float distance = std::fma(plane.y, light.y, light.z * plane.z) + plane.w + across;
    result.m[0][0] = distance - across;
    result.m[1][1] = -std::fma(plane.y, light.y, -distance);
    result.m[2][2] = -std::fma(plane.z, light.z, -distance);
    result.m[3][3] = distance - plane.w;
}

/** Begins a rectangle with the shadow shader. */
static void BeginRectangle() {
    grcBegin(grcdmTriangleFan, 4);
    g_grcImmediateColor = kWhite;
}

static void EndRectangle() {
    grcEnd();
    g_pGrmOverrideShader->UnBind();
    g_pGrmOverrideShader->EndDraw();
}

static void AddCorner(float u, float v, float x, float y, float z) {
    g_grcImmediate.m_u = u;
    g_grcImmediate.m_v = v;
    grcVertex3f(x, y, z);
}

/** Rectangle with the texture of the floor. */
static void DrawFloorRectangle() {
    BeginRectangle();
    AddCorner(1.0f, 0.0f, kFloorX, kPlaneDistance, -kFloorZ);
    AddCorner(0.0f, 0.0f, -kFloorX, kPlaneDistance, -kFloorZ);
    AddCorner(0.0f, 1.0f, -kFloorX, kPlaneDistance, kFloorZ);
    AddCorner(1.0f, 1.0f, kFloorX, kPlaneDistance, kFloorZ);
    EndRectangle();
}

/** The top of the table and its edges. @ 0x825CA4F0 */
static FXLConstant s_tablePlanes[5] = {
    {{0.0f, 1.0f, 0.0f, 0.0f}}, {{-1.0f, 0.0f, 0.0f, 0.0f}}, {{1.0f, 0.0f, 0.0f, 0.0f}},
    {{0.0f, 0.0f, -1.0f, 0.0f}}, {{0.0f, 0.0f, 1.0f, 0.0f}},
};

/** pongShadowMap::DrawPlaneShadows @ 0x82146468 | size: 0x920 */
void pongShadowMap::DrawPlaneShadows(bool isTable) {
    pongCameraMgr_UseViewport(g_pCameraMgr);
    g_pGrcTextureFactory->LockRenderTarget(0, isTable ? m_pTable : m_pFloor, nullptr, 0, true);
    if (isTable) {
        grcClear(true, 0, false, 1.0f, 0);
    }
    grcSetState(grcsDepthTest, 0);
    grcSetState(grcsDepthWrite, 0);
    g_pGrmOverrideShader = g_pShadowMapShader;
    SetShaderVars(0);
    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(g_identityMatrix, g_identityMatrix);

    if (isTable) {
        s_tablePlanes[1].f[3] = g_shadowTableLimits.x;
        s_tablePlanes[2].f[3] = g_shadowTableLimits.x;
        s_tablePlanes[3].f[3] = g_shadowTableLimits.z;
        s_tablePlanes[4].f[3] = g_shadowTableLimits.z;
        s_tablePlanes[0].f[3] = -(g_shadowTableLimits.y - kPlaneDistance);
        for (int i = 0; i < 5; ++i) {
            grcDevice_SetClipPlane(i, s_tablePlanes[i]);
        }
        grcDevice_SetClipPlaneEnable(0);    // so the planes have no effect
    } else {
        // The floor starts with the shadows that never change.
        const auto* const pLevelMgr = static_cast<const lvlLevelMgr*>(g_pLevelMgr);
        const lvlLevel* const pLevel = pongShowsFrontEndLevel() ? pLevelMgr->m_pFrontEndLevel : pLevelMgr->m_pLevel;
        if (m_shadowTextureVar != 0 && pLevel != nullptr) {
            grcEffect::SetGlobalVar(m_shadowTextureVar, pLevel->m_pFloorShadows);
        }
        g_grmForcedVariant = g_preShadowVariant;
        g_pShadowMapShader->BeginDraw(0, true, 0);
        g_pShadowMapShader->Bind(0);
        DrawFloorRectangle();
    }
    g_grmForcedVariant = -1;

    const cameraViewport& viewport = *pongCameraMgr_GetViewport(g_pCameraMgr);
    cameraMatrix44 viewProjection = viewport.m_view;
    grcMultiply(viewProjection, viewport.m_projection);
    const cmVec4 plane = {0.0f, 1.0f, 0.0f, isTable ? -g_shadowTableLimits.y : 0.0f};
    for (int i = 0; i < pongShadowLevel::kPlaneCasters; ++i) {
        const pongShadowCaster& caster = m_pLevel->m_casters[i];
        if (!caster.m_bEnabled) {
            continue;
        }
        hostShadows_SetCaster(isTable, i, caster.m_camera.m_aRows[3], -plane.w);
        cameraMatrix44 projection;
        GetProjectionOnPlane(projection, plane, caster.m_camera.m_aRows[3]);
        cameraMatrix44 composite;
        for (int row = 0; row < 4; ++row) {
            grcTransform(composite.m[row], projection.m[row], viewProjection);
        }
        SetMatrices(m_shadowmapLightCompositMatrixVar, &composite, 1);
        if (m_shadowmapMiscVar != 0) {
            s_misc.f[3] = plane.w;
            grcEffect::SetGlobalVar(m_shadowmapMiscVar, s_misc);
        }
        grcSetState(grcsColorWrite, i == 0 ? 1 : i == 1 ? 2 : 4);

        const pongShadowBounds* const pBounds = &m_accumulated[isTable ? kTable : kFloor];
        bool isDrawn[3] = {!pBounds[0].IsEmpty(), !pBounds[1].IsEmpty(), !pBounds[2].IsEmpty()};
        if (isTable) {
            // Only a player on the side of the light has a shadow on the table.
            float side = m_pLevel->m_casters[i].m_camera.m_aRows[3].z;
            if (std::fabs(side) < s_ballEdge) {
                side = 0.0f;
            }
            for (int player = 0; player < kPlayerCount; ++player) {
                isDrawn[player] =
                    isDrawn[player] &&
                    g_pGameData->m_pPlayerMatrices[player]->m_aRows[3].z * side > 0.0f;
            }
            if (isDrawn[2] && m_pBall->GetMatrix().row[3].y < g_shadowTableLimits.y - kPlaneDistance) {
                m_accumulated[kTable + 2].m_center = cmVec4();
                m_accumulated[kTable + 2].m_size = cmVec4();
                isDrawn[2] = false;
            }
            if (!pongShowsFrontEndLevel()) {
                if (void* const pNet = static_cast<const lvlLevelMgr*>(g_pLevelMgr)->m_pTable) {
                    g_pGrmOverrideShader = nullptr;
                    g_grmForcedVariant = g_netShadowVariant;
                    static_cast<pongShadowNet*>(pNet)->Draw();
                    g_grmForcedVariant = -1;
                    g_pGrmOverrideShader = g_pShadowMapShader;
                }
            }
        }
        DrawCasters(0, isDrawn[0], isDrawn[1], isDrawn[2]);
    }
    hostShadows_EndCasters();

    g_pGrmOverrideShader = nullptr;
    grcSetState(grcsColorWrite, 15);
    grcSetState(grcsDepthTest, 1);
    grcSetState(grcsDepthWrite, 1);
    if (isTable) {
        grcDevice_SetClipPlaneEnable(0);
    }
    g_pGrcTextureFactory->UnlockRenderTarget(0, &s_resolveFlags);
}

/** pongShadowMap::BlurTable @ 0x82146D88 | size: 0x278 */
void pongShadowMap::BlurTable() {
    static constexpr float kNetZ = 0.15f;
    g_pGrcTextureFactory->LockRenderTarget(0, m_pTable, nullptr, 0, true);
    g_pGrmOverrideShader = g_pShadowMapShader;
    g_grmForcedVariant = g_blurShadowVariant;
    const float oldBlur = m_pLevel->m_blur;
    m_pLevel->m_blur = s_tableBlur;
    SetShaderVars(0);
    m_pLevel->m_blur = oldBlur;
    if (m_shadowTextureVar != 0) {
        grcEffect::SetGlobalVar(m_shadowTextureVar, m_pTable);
    }
    hostShadows_SetBlur(true);
    for (int i = 0; i < 3; ++i) {
        DrawBounds(m_accumulated[kTable + i], false);
    }

    // The shadow of the net is right below it, and stays sharp.
    g_grmForcedVariant = g_noBlurShadowVariant;
    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(g_identityMatrix, g_identityMatrix);
    g_pShadowMapShader->BeginDraw(0, true, 0);
    g_pShadowMapShader->Bind(0);
    BeginRectangle();
    s_tablePlanes[1].f[3] = g_shadowTableLimits.x;
    s_tablePlanes[2].f[3] = g_shadowTableLimits.x;
    s_tablePlanes[3].f[3] = g_shadowTableLimits.z;
    s_tablePlanes[4].f[3] = g_shadowTableLimits.z;
    AddCorner(1.0f, 0.0f, g_shadowTableLimits.x, g_shadowTableLimits.y, -kNetZ);
    AddCorner(0.0f, 0.0f, -g_shadowTableLimits.x, g_shadowTableLimits.y, -kNetZ);
    AddCorner(0.0f, 1.0f, -g_shadowTableLimits.x, g_shadowTableLimits.y, kNetZ);
    AddCorner(1.0f, 1.0f, g_shadowTableLimits.x, g_shadowTableLimits.y, kNetZ);
    EndRectangle();
    g_grmForcedVariant = -1;
    g_pGrmOverrideShader = nullptr;
    g_pGrcTextureFactory->UnlockRenderTarget(0, &s_resolveFlags);
}

/** pongShadowMap::BlurFloor @ 0x82147000 | size: 0x228 */
void pongShadowMap::BlurFloor() {
    g_pGrcTextureFactory->LockRenderTarget(0, m_pFloor, nullptr, 0, true);
    g_pGrmOverrideShader = g_pShadowMapShader;
    g_grmForcedVariant = g_blurShadowVariant;
    SetShaderVars(0);
    if (m_shadowTextureVar != 0) {
        grcEffect::SetGlobalVar(m_shadowTextureVar, m_pFloor);
    }
    hostShadows_SetBlur(false);
    for (int i = 0; i < 3; ++i) {
        DrawBounds(m_accumulated[kFloor + i], false);
    }
    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(g_identityMatrix, g_identityMatrix);
    g_pShadowMapShader->BeginDraw(0, true, 0);
    g_pShadowMapShader->Bind(0);
    DrawFloorRectangle();
    g_grmForcedVariant = -1;
    g_pGrmOverrideShader = nullptr;
    g_pGrcTextureFactory->UnlockRenderTarget(0, &s_resolveFlags);
}

/** pongShadowMap::SetShaderVars @ 0x82147228 | size: 0x600 */
void pongShadowMap::SetShaderVars(int set) {
    static constexpr int kMaxColors = 3;
    static constexpr int kSampleCount = 8;
    static const float s_samples[kSampleCount][2] = {
        {0.0f, 0.0f},        {0.527837f, -0.085868f}, {-0.040088f, 0.536087f}, {-0.670445f, -0.179949f},
        {-0.419418f, -0.616039f}, {0.440453f, -0.639399f}, {-0.757088f, 0.349334f}, {0.574619f, 0.685879f},
    };    // @ 0x825CA4A8
    static const float s_offset[2] = {0.5f, 0.5f};    // @ 0x825CA430  texels

    FXLConstant colors[kMaxColors];
    cameraMatrix44 composites[2];
    int count = 0;
    for (int i = 0; i < m_pLevel->m_casterCount; ++i) {
        const pongShadowCaster& caster = m_pLevel->m_casters[i];
        if (caster.m_set != set) {
            continue;
        }
        const float intensity = caster.m_color.w;
        colors[count] = {{caster.m_color.x * intensity, caster.m_color.y * intensity, caster.m_color.z * intensity,
                          1.0f}};
        if (set > 0) {
            composites[count] = caster.m_composite;
            const bool hasSecondLight = (i != 5 || m_nearestPlayer == 0) && (i != 6 || m_nearestPlayer == 1);
            if (!hasSecondLight || !caster.m_bEnabled) {
                colors[count].f[0] = 0.0f;
            }
        }
        ++count;
    }
    if (m_shadowmapShadowColorVar != 0) {
        grcEffect::SetGlobalVar(m_shadowmapShadowColorVar, colors, kMaxColors);
    }
    if (m_shadowmapMiscVar != 0) {
        s_misc.f[2] = m_pLevel->m_casters[set].m_depthBias;
        grcEffect::SetGlobalVar(m_shadowmapMiscVar, s_misc);
    }
    if (m_shadowmapLightCompositMatrixVar != 0) {
        SetMatrices(m_shadowmapLightCompositMatrixVar, composites, set > 0 ? 2 : 1);
    }
    if (set > 0) {
        hostShadows_SetPlayerLamps(composites, count);
    }

    // The samples of the blur, in texture coordinates. Not set if a parameter is missing, as in the original.
    float scaleX, scaleY, offsetX, offsetY;
    if (set == 0) {
        const int height = m_pTable->GetHeight();
        const int width = m_pTable->GetWidth();
        const float blur = m_pLevel->m_blur * 0.5f;
        offsetX = offsetY = 0.0f;
        scaleX = blur / static_cast<float>(width);
        scaleY = blur / static_cast<float>(height);
    } else if (m_shadowDepthTextureVar != 0 && m_shadowDepthLinearTextureVar != 0) {
        const int player = set - 1;
        grcRenderTarget* pTarget = GetSelfShadow(player, 0);
        grcEffect::SetGlobalVar(m_shadowDepthTextureVar, pTarget);
        grcEffect::SetGlobalVar(m_shadowDepthLinearTextureVar, pTarget);
        grcRenderTarget* const pSecond = FindSelfShadow(player, 1);
        grcEffect::SetGlobalVar(m_shadowDepth2TextureVar, pSecond);
        grcEffect::SetGlobalVar(m_shadowDepth2LinearTextureVar, pSecond);
        if (static_cast<void*>(pTarget) == static_cast<void*>(g_pNoneTexture)) {
            pTarget = pSecond;
        }
        // The blur is meant for the medium size.
        grcRenderTarget* const pMedium = m_pSelfShadow[kNearest][0];
        int size = pTarget->GetWidth();
        int mediumSize = pMedium->GetWidth();
        const float blurX = m_pLevel->m_selfBlur * static_cast<float>(size) / static_cast<float>(mediumSize);
        size = pTarget->GetHeight();
        mediumSize = pMedium->GetHeight();
        const float blurY = m_pLevel->m_selfBlur * static_cast<float>(size) / static_cast<float>(mediumSize);
        int height = pTarget->GetHeight();
        int width = pTarget->GetWidth();
        scaleX = blurX / static_cast<float>(width);
        scaleY = blurY / static_cast<float>(height);
        height = pTarget->GetHeight();
        width = pTarget->GetWidth();
        offsetX = s_offset[0] / static_cast<float>(width);
        offsetY = s_offset[1] / static_cast<float>(height);
    }
    FXLConstant samples[kSampleCount / 2];
    for (int i = 0; i < kSampleCount; ++i) {
        float* const pSample = &samples[i / 2].f[(i & 1) * 2];
        pSample[0] = s_samples[i][0] * scaleX + offsetX;
        pSample[1] = s_samples[i][1] * scaleY + offsetY;
    }
    if (static_cast<int32_t>(m_shadowPoissonVar) >= 0) {
        grcEffect::SetGlobalVar(m_shadowPoissonVar, samples, kSampleCount / 2);
    }
    if (m_intensityMapScaleVar != 0) {
        grcEffect::SetGlobalVar(m_intensityMapScaleVar, s_intensityMapScale);
    }
}

/** pongShadowMap::DrawBounds @ 0x82147828 | size: 0x260 */
void pongShadowMap::DrawBounds(pongShadowBounds& bounds, bool) {
    static constexpr float kMaxFloorHeight = 0.1f;
    static constexpr float kFloorHeight = 0.01f;
    static const cmVec4 s_margin = {0.1f, 0.0f, 0.1f, 0.0f};
    if (bounds.IsEmpty()) {
        return;
    }
    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(g_identityMatrix, g_identityMatrix);
    g_pShadowMapShader->BeginDraw(0, true, 0);
    g_pShadowMapShader->Bind(0);
    cmVec4 half = bounds.m_size * 0.5f;
    if (bounds.m_center.y < kMaxFloorHeight) {
        bounds.m_center.y = kFloorHeight;
        half = half + s_margin;
    }
    hostShadows_Widen(half);
    BeginRectangle();
    const cmVec4& center = bounds.m_center;
    grcVertex3f(center.x + half.x, center.y, center.z - half.z);
    grcVertex3f(center.x - half.x, center.y, center.z - half.z);
    grcVertex3f(center.x - half.x, center.y, center.z + half.z);
    grcVertex3f(center.x + half.x, center.y, center.z + half.z);
    EndRectangle();
}
