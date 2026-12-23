/**
 * pong_graphics_manager.cpp — Owner of the objects that draw the match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/pong_graphics_manager.hpp"

#include "graphics/d3d_device.hpp"
#include "graphics/grc_effect.hpp"
#include "rage/grmodel/grm_model.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "rage/grmodel/grm_shader_group.hpp"

extern void* g_pLevelDataManager;          // @ 0x8271A310
float game_C418_1(void* pLevelManager);    // @ 0x821DC418

extern "C" {
extern const float g_identityMatrixRef[16];    // @ 0x825CB800
extern uint32_t g_grcDevicePtr;                // @ 0x8260637C  guest address: shadows and motion blur of players
}
extern void* g_pCutScenePlayer;                // @ 0x8271A340
void rage_C668(void* pDrawable, void* pMatrices, int count);    // @ 0x8225C668  -1 takes the bone count
void pongShadowMap_D3B8_g(void* pPlayerGfx, const rage::cmMatrix34& matrix, bool unk);    // @ 0x820FD3B8

int32_t g_defaultPixelRegisters = 80;    // @ 0x825C9340
FXLConstant g_groundFog;                 // @ 0x82606700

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
void pongGraphicsManager::DrawWithOverrideShader(void* pDrawable, const rage::cmMatrix34& matrix, bool usesThirdLod) {
    using Models = atArray<grmModel*>;
    grmShader* const pShader = g_pGrmOverrideShader;
    const auto getLod = [pDrawable](int lod) {
        return reinterpret_cast<const Models* const*>(static_cast<uint8_t*>(pDrawable) + 0x40)[lod];
    };
    const Models* const pModels = getLod(usesThirdLod ? 2 : 0);
    if (pModels == nullptr) {
        return;
    }
    rage_C668(pDrawable, const_cast<rage::cmMatrix34*>(&matrix), -1);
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
    const auto setWorldMatrix = [](const rage::cmMatrix34& matrix, bool unk) {
        static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(matrix, matrix);
        pongShadowMap_D3B8_g(reinterpret_cast<void*>(static_cast<uintptr_t>(g_grcDevicePtr)), matrix, unk);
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
