/**
 * pong_graphics_manager.cpp — Owner of the objects that draw the match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/pong_graphics_manager.hpp"

#include <cstring>

#include "game/pong_draw_bucket.hpp"
#include "game/pong_motion_blur.hpp"
#include "game/pong_post_effects.hpp"
#include "game/pong_reflections.hpp"
#include "game/pong_shadow_map.hpp"
#include "graphics/d3d_device.hpp"
#include "graphics/fx_ball_trail_shader.hpp"
#include "graphics/fx_light_shaft.hpp"
#include "graphics/gamma_control.hpp"
#include "graphics/grc_effect.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/grmodel/grm_model.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "rage/grmodel/grm_shader_group.hpp"
#include "rage/rmcore/rmc_drawable.hpp"
#include "rage/sys_param.hpp"

extern void* g_pLevelDataManager;          // @ 0x8271A310
float game_C418_1(void* pLevelManager);    // @ 0x821DC418

extern "C" {
extern const float g_identityMatrixRef[16];    // @ 0x825CB800
}
extern void* g_pCutScenePlayer;                // @ 0x8271A340
extern void* g_pDrawBucketManager;             // @ 0x826064F4
extern void* g_pLightShaftMgr;                 // @ 0x82606684  the fxLightShaftMgr
extern void* lbl_82606688;                     // @ 0x82606688  an effect that is drawn after the match

int32_t g_defaultPixelRegisters = 80;    // @ 0x825C9340
FXLConstant g_groundFog;                 // @ 0x82606700

int32_t g_projectedLightVariant = -1;      // @ 0x825C2EAC
int32_t g_finsVariant = -1;                // @ 0x825C9D30
int32_t g_lastShellVariant = -1;           // @ 0x825C9D34
int32_t g_longHairDepthVariant = -1;       // @ 0x825C9D38
int32_t g_longHairColorVariant = -1;       // @ 0x825C9D3C
int32_t g_silhouetteVariant = -1;          // @ 0x825C9D70
int32_t g_depthVariant = -1;               // @ 0x825C9D74
int32_t g_refractingSpriteVariant = -1;    // @ 0x825C2E6C
pongRefraction* g_pRefraction = nullptr;   // @ 0x82606690

sysParam PARAM_cpuskin("cpuskin");        // @ 0x825C9F64
sysParam PARAM_pixelregs("pixelregs");    // @ 0x825CA330

/** pongGraphicsManager::pongGraphicsManager @ 0x8213E520 | size: 0x408 */
pongGraphicsManager::pongGraphicsManager() {
    g_phShadowState = this;
    m_pixelRegisters = -1;
    grmModel::s_createsSpheres = true;
    m_pDrawBuckets = new pongDrawBucketManager;
    m_pDrawBuckets->Load();
    g_pDrawBucketManager = m_pDrawBuckets;
    g_pRefraction = new pongRefraction;
    g_pRefraction->m_pTarget = nullptr;
    pongMotionBlur::Create();
    pongReflections::Create();

    // The shaders only have the variants that are known when they are loaded.
    g_projectedLightVariant = grmRegisterVariant("projLightPtx");
    g_finsVariant = grmRegisterVariant("finsPass2");
    g_lastShellVariant = grmRegisterVariant("shellsFinalLayer");
    g_longHairDepthVariant = grmRegisterVariant("longHairDepth");
    g_longHairColorVariant = grmRegisterVariant("longHairColor");
    g_silhouetteVariant = grmRegisterVariant("silhouette");
    g_depthVariant = grmRegisterVariant("zprepass");
    g_selfShadowVariant = grmRegisterVariant("selfshadow");
    g_preShadowVariant = grmRegisterVariant("preshadow");
    g_netShadowVariant = grmRegisterVariant("netshadow");
    g_blurShadowVariant = grmRegisterVariant("blur");
    g_noBlurShadowVariant = grmRegisterVariant("noblur");
    pongMotionBlur* const pMotionBlur = g_pMotionBlur;
    pMotionBlur->m_testMaskVariant = grmRegisterVariant("testMask");
    pMotionBlur->m_netVariant = grmRegisterVariant("netmotionblur");
    static_cast<pongReflections*>(g_animState)->Init();
    g_refractingSpriteVariant = grmRegisterVariant("refract_sprite");

    g_pGrmShaderFactory->PreloadShaders("$/tune/shaders/lib", true);
    static const char* const kPresetFolder = "$/tune/shaders/db";
    char path[256];
    fiAssetManager_BuildPath(&g_assetManager, path, sizeof(path), kPresetFolder, "", 0);
    const int pathLength = static_cast<int>(strlen(path));
    g_shaderPresetFolder = rage_strDuplicate(kPresetFolder);
    grmShaderPreset::LoadFolder(path, pathLength + 1);

    m_pShadowMap = static_cast<pongShadowMap*>(g_pShadowMap);
    static_cast<pongPostEffects*>(g_renderContext)->Init();
    m_pGammaControl = new pongGammaControl;
    static_cast<fxLightShaftMgr*>(g_pLightShaftMgr)->Init();
    g_pMotionBlur->Init();
    static_cast<pongShadowMap*>(g_pShadowMap)->Init();
    g_ballTrailShader.Init();
    m_shaderTimeVar = grcEffect::LookupGlobalVar("globalShaderTime", true);
    m_groundFogVar = grcEffect::LookupGlobalVar("GroundFog", true);

    if (PARAM_cpuskin.IsSet()) {
        g_defaultPixelRegisters = 96;
    }
    if (PARAM_pixelregs.IsSet()) {
        PARAM_pixelregs.Get(g_defaultPixelRegisters);
    }
}

/** pongGraphicsManager::~pongGraphicsManager @ 0x8213E928 | size: 0x240 */
pongGraphicsManager::~pongGraphicsManager() {
    delete g_pMotionBlur;
    if (g_pRefraction != nullptr) {
        if (g_pRefraction->m_pTarget != nullptr) {
            g_pRefraction->m_pTarget->Release();
        }
        delete g_pRefraction;
    }
    delete static_cast<fxLightShaftMgr*>(g_pLightShaftMgr);
    g_pLightShaftMgr = nullptr;
    if (lbl_82606688 != nullptr) {
        // Virtual function 0 is the destructor, which also frees the memory.
        typedef void (*Destructor)(void*, int);
        (**static_cast<Destructor**>(lbl_82606688))(lbl_82606688, 1);
    }
    lbl_82606688 = nullptr;
    delete m_pGammaControl;
    m_pGammaControl = nullptr;
    delete g_pShadowDepthShader;
    delete g_pShadowMapShader;
    delete g_pShadowShaderGroup;
    g_ballTrailShader.Shutdown();
    delete m_pDrawBuckets;
    m_pDrawBuckets = nullptr;
    delete static_cast<pongPostEffects*>(g_renderContext);
}

/** pongGraphicsManager::SetPixelRegisters @ 0x8213EB68 | size: 0x5C */
void pongGraphicsManager::SetPixelRegisters(int count) {
    static constexpr int kTotal = 128;
    if (count < 0) {
        count = g_defaultPixelRegisters;
    }
    if (count == kTotal / 2) {
        count = 0;
    }
    if (count == m_pixelRegisters) {
        return;
    }
    m_pixelRegisters = count;
    D3DDevice_SetShaderGPRAllocation(g_pD3DDevice, 0, count != 0 ? kTotal - count : 0, count);
}

/** pongGraphicsManager::UpdateGroundFog @ 0x8213EBC8 | size: 0xA4 */
void pongGraphicsManager::UpdateGroundFog() const {
    if (m_groundFogVar != 0) {
        g_groundFog.f[2] = game_C418_1(g_pLevelDataManager);
        grcEffect::SetGlobalVar(m_groundFogVar, g_groundFog);
    }
}

/** pongGraphicsManager::DrawWithOverrideShader @ 0x8213F010 | size: 0x150 */
void pongGraphicsManager::DrawWithOverrideShader(rmcDrawable& drawable, const rage::cmMatrix34& matrix,
                                                 bool usesThirdLod) {
    grmShader* const pShader = g_pGrmOverrideShader;
    const rmcLod* const pModels = drawable.m_lodGroup.m_pLods[usesThirdLod ? 2 : 0];
    if (pModels == nullptr) {
        return;
    }
    drawable.SetBoneMatrices(&matrix, -1);
    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(matrix, matrix);
    pShader->BeginDraw(0, true, 0);
    pShader->Bind(0);
    for (int i = 0; i < pModels->GetCount(); ++i) {
        const grmModel* const pModel = (*pModels)[i];
        if (pModel == nullptr) {
            continue;
        }
        for (int geometry = 0; geometry < pModel->m_geometryCount; ++geometry) {
            pModel->Draw(geometry);
        }
    }
    pShader->UnBind();
    pShader->EndDraw();
}

/** pongGraphicsManager::DrawModels @ 0x8213EC70 | size: 0x3A0 */
void pongGraphicsManager::DrawModels(const atArray<grmModel*>& models, grmShader& shader, const grmShaderGroup& group,
                                     const rage::cmMatrix34* pMatrices, uint32_t bucketMask) {
    const auto setWorldMatrix = [](const rage::cmMatrix34& matrix, bool isPrevious) {
        static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(matrix, matrix);
        g_pMotionBlur->SetPreviousWorldMatrix(matrix, isPrevious);
    };
    const auto isInBuckets = [&](const grmModel& model, int geometry) {
        const uint16_t flags = group.GetShader(model.m_pShaderIndices[geometry])->m_flags;
        return (1u << (flags >> grmShader::kBucketShift & grmShader::kBucketMask) & bucketMask) != 0;
    };

    setWorldMatrix(*pMatrices, static_cast<uint8_t*>(g_pCutScenePlayer)[8] == 0);
    bool mustBegin = true;
    bool mustBind = true;
    int passCount = 1;
    for (int i = 0; i < models.GetCount(); ++i) {
        const grmModel* const pModel = models[i];
        if (pModel == nullptr || pModel->m_bSkinned) {
            continue;
        }
        for (int geometry = 0; geometry < pModel->m_geometryCount; ++geometry) {
            if (!isInBuckets(*pModel, geometry)) {
                continue;
            }
            if (mustBegin) {
                passCount = shader.BeginDraw(0, true, 0);
                mustBegin = false;
            }
            if (mustBind) {
                shader.Bind(0);
                mustBind = false;
            }
            pModel->Draw(geometry);
            if (passCount > 1) {
                shader.UnBind();
                shader.Bind(1);
                pModel->Draw(geometry);
                shader.UnBind();
                mustBind = true;
            }
        }
    }
    if (!mustBind) {
        shader.UnBind();
    }
    if (!mustBegin) {
        shader.EndDraw();
    }

    const auto& identity = *reinterpret_cast<const rage::cmMatrix34*>(g_identityMatrixRef);
    setWorldMatrix(identity, true);
    mustBegin = true;
    for (int i = 0; i < models.GetCount(); ++i) {
        const grmModel* const pModel = models[i];
        if (pModel == nullptr || !pModel->m_bSkinned) {
            continue;
        }
        for (int geometry = 0; geometry < pModel->m_geometryCount; ++geometry) {
            if (!isInBuckets(*pModel, geometry)) {
                continue;
            }
            if (mustBegin) {
                shader.BeginDraw(1, true, 0);
                shader.Bind(0);
                mustBegin = false;
            }
            pModel->Draw(geometry);
        }
    }
    if (!mustBegin) {
        shader.UnBind();
        shader.EndDraw();
    }
}
