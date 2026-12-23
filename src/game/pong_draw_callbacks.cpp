/**
 * pong_draw_callbacks.cpp — What happens before and after the buckets that need it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include <cstddef>
#include <cstdint>

#include "game/camera/camera_viewport.hpp"
#include "game/pong_draw_bucket.hpp"
#include "game/pong_graphics_manager.hpp"
#include "game/pong_post_effects.hpp"
#include "game/pong_reflections.hpp"
#include "graphics/gamma_control.hpp"
#include "graphics/grc_device.hpp"
#include "graphics/grc_state.hpp"

extern "C" {
extern float g_audRealFrameTime;                // @ 0x825CAF0C  seconds
extern const float g_identityMatrixRef[16];     // @ 0x825CB800
extern uint32_t g_grcDevicePtr;                 // @ 0x8260637C  guest address: shadows and motion blur of players
void pongShadowMap_GenerateShadowMaps(void* pShadowMap);    // @ 0x82145458
}
extern void* g_pDrawBucketManager;              // @ 0x826064F4  pongDrawBucketManager
extern void* g_pGameData;                       // @ 0x825EAB28
extern void* g_pIntensityMgr;                   // @ 0x8271A308
extern void* g_pLevelDataManager;               // @ 0x8271A310
extern void* g_pLightShaftMgr;                  // @ 0x82606684
extern void* g_pPlayerMgr;                      // @ 0x82606430
extern void* lbl_82606688;                      // @ 0x82606688
extern "C" void* g_pShadowMap;                  // @ 0x825EB2FC
bool pongPlayer_99B0_g(float* pValue, float target, float rate, float timeStep);    // @ 0x820C99B0  approaches
void hudFlashBase_76F8_g(int group, int stage, void* pTexture);    // @ 0x820F76F8  selects a texture
void hudFlashBase_D528_g(void* pObject, int unused);    // @ 0x8237D528
void hudFlashBase_DA50_g(void* pObject);        // @ 0x820FDA50
void grc_DCA8(void* pObject);                   // @ 0x820FDCA8

template <class T> static T& Field(void* pObject, size_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(pObject) + offset);
}

static bool HasPostEffect(uint32_t effect) {
    return (static_cast<pongDrawBucketManager*>(g_pDrawBucketManager)->m_postEffects[g_phFrameCounter] & effect) != 0;
}

static float Clamp01(float value) {
    const float notNegative = value >= 0.0f ? value : 0.0f;
    return notNegative >= 1.0f ? 1.0f : notNegative;
}

/** Fills the surface of the court with the picture that was kept from before a change of the scene. */
static void DrawKeptFrame(pongPostEffects& effects) {
    grcRenderTarget* const pPicture = effects.m_pKeptFrame;
    hudFlashBase_76F8_g(0, 0, pPicture);
    const int width = effects.m_width;
    const int height = effects.m_height;
    grcSetState(grcsAlphaTest, 0);
    grcSetState(grcsAlphaBlend, 0);
    grcSetState(grcsColorWrite, 15);
    grcSetState(grcsDepthTest, 0);
    grcSetState(grcsDepthWrite, 1);
    const int pictureHeight = pPicture->GetHeight();
    grcBlit(0, 0, width, height, 1.0f, 0, 0, pPicture->GetWidth(), pictureHeight, {0x00FFFFFF});
    hudFlashBase_76F8_g(0, 0, g_pNoneTexture);
}

/** pongPostEffects_BeginCallback @ 0x82226428 | size: 0x458 */
void pongPostEffects_BeginCallback() {
    const bool hasReflections =
        HasPostEffect(pongDrawBucketManager::kPostEffect1) || HasPostEffect(pongDrawBucketManager::kPostEffect4);
    pongDrawBucket_SetDefaultStates(0);
    pongCameraMgr_UseViewport(g_pCameraMgr);
    const auto& identity = *reinterpret_cast<const rage::cmMatrix34*>(g_identityMatrixRef);
    pongCameraMgr_GetViewport(g_pCameraMgr)->SetWorldMatrix(identity, identity);
    if (HasPostEffect(pongDrawBucketManager::kPostEffect2) || HasPostEffect(pongDrawBucketManager::kPostEffect1)) {
        pongShadowMap_GenerateShadowMaps(pongGetGraphicsManager()->m_pShadowMap);
    }

    // The level follows the intensity of the match at once, and goes back slowly.
    const float intensity = Clamp01(Field<float>(g_pIntensityMgr, 0x90));
    float& levelIntensity = Field<float>(g_pLevelDataManager, 0x24);
    if (intensity > 0.0f) {
        levelIntensity = Clamp01(intensity / (0.4f / 3.0f));
    } else {
        pongPlayer_99B0_g(&levelIntensity, 0.0f, 5.0f, g_audRealFrameTime);
    }

    pongReflections* const pReflections = static_cast<pongReflections*>(g_animState);
    if (hasReflections) {
        pReflections->Draw();
    } else {
        g_pGrcTextureFactory->LockRenderTarget(0, pReflections->m_pFloor, nullptr, 0, true);
        grcClear(true, 0, false, 1.0f, 0);
        g_pGrcTextureFactory->UnlockRenderTarget(0, nullptr);
    }

    pongPostEffects* const pEffects = static_cast<pongPostEffects*>(g_renderContext);
    pEffects->Begin(true, false, false);
    pongCameraMgr_UseViewport(g_pCameraMgr);
    if (!hasReflections) {
        bool& usesKeptFrame = Field<bool>(g_pGameData, 0x158);
        if (usesKeptFrame) {
            usesKeptFrame = false;
            DrawKeptFrame(*pEffects);
        }
    }
    pongDrawBucket_SetDefaultStates(0);
}

/** pongPostEffects_EndCallback @ 0x82226880 | size: 0x268 */
void pongPostEffects_EndCallback() {
    const bool hasEffects = HasPostEffect(pongDrawBucketManager::kPostEffect1);
    grcState_Reset();
    if (hasEffects) {
        hudFlashBase_D528_g(lbl_82606688, 0);
    }
    pongPostEffects* const pEffects = static_cast<pongPostEffects*>(g_renderContext);
    pEffects->End();
    pEffects->Draw();
    pEffects->SetOverlayStates();
    pongGammaControl* const pGammaControl = pongGetGraphicsManager()->m_pGammaControl;
    pGammaControl->Update();
    if (pGammaControl->m_unk08) {
        pGammaControl->DrawCurves();
    }

    if (hasEffects) {
        // What is drawn on the finished picture has a camera that fits the size of the screen.
        cameraViewport viewport(*pongCameraMgr_GetViewport(g_pCameraMgr));
        const float scale = static_cast<float>(g_screenHeight) / static_cast<float>(pEffects->m_height);
        const float aspectRatio = viewport.GetAspectRatio();
        viewport.m_fieldOfView *= scale;
        viewport.m_aspectRatio = aspectRatio / scale;
        viewport.m_unk360 = true;
        viewport.UpdatePerspective();
        g_pHudOverlay = &viewport;
        grcViewport_Apply();
        grcState_Reset();
        reinterpret_cast<pongRenderable*>(&Field<void*>(g_pLightShaftMgr, 4))->Draw(0);
        static constexpr int kPlayerCount = 2;
        for (int i = 0; i < kPlayerCount; ++i) {
            const uint32_t slot = Field<uint32_t>(g_pPlayerMgr, 0x84 + 4 * i);
            void* const pPlayer = Field<void*>(g_pPlayerMgr, 0x74 + 4 * slot);
            if (pPlayer != nullptr) {
                if (pongRenderable* const pRenderable = Field<pongRenderable*>(pPlayer, 0x1804)) {
                    pRenderable->Draw(0);
                }
            }
        }
        pongCameraMgr_UseViewport(g_pCameraMgr);
    }

    // The shadows of this frame are used up.
    uint8_t* const pFrame = static_cast<uint8_t*>(g_pShadowMap) + g_phFrameCounter;
    pFrame[0x43C] = false;
    pFrame[0x43E] = false;
    pFrame[0x440] = false;
    grcClear(false, 0xFF000000, true, 1.0f, 0);
}

/** pongMotionBlur_BeginCallback @ 0x82226EC0 | size: 0x30 */
void pongMotionBlur_BeginCallback() {
    pongDrawBucket_ResetDevice();
    hudFlashBase_DA50_g(reinterpret_cast<void*>(static_cast<uintptr_t>(g_grcDevicePtr)));
}

/** pongMotionBlur_EndCallback @ 0x82226EF0 | size: 0x10 */
void pongMotionBlur_EndCallback() {
    grc_DCA8(reinterpret_cast<void*>(static_cast<uintptr_t>(g_grcDevicePtr)));
}
