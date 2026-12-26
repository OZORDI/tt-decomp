/**
 * pong_draw_callbacks.cpp — What happens before and after the buckets that need it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include <cstddef>
#include <cstdint>

#include "game/camera/camera_viewport.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_level_data.hpp"
#include "game/data/player_slots.hpp"
#include "game/player/plyr_intensity_mgr.hpp"
#include "game/player/pong_player.hpp"
#include "game/pong_draw_bucket.hpp"
#include "game/pong_graphics_manager.hpp"
#include "game/pong_motion_blur.hpp"
#include "game/pong_post_effects.hpp"
#include "game/pong_reflections.hpp"
#include "game/pong_shadow_map.hpp"
#include "graphics/fx_ball_trail.hpp"
#include "graphics/fx_light_shaft.hpp"
#include "graphics/gamma_control.hpp"
#include "graphics/grc_device.hpp"
#include "graphics/grc_state.hpp"
#include "graphics/pong_light_glow.hpp"
#include "platform/host_scene.hpp"
#include "rage/time_manager.hpp"
#include "rage/misc/rage_cm_types.hpp"

extern "C" {
}
extern void* g_pDrawBucketManager;              // @ 0x826064F4  pongDrawBucketManager
extern void* g_pIntensityMgr;                   // @ 0x8271A308
extern void* g_pPlayerMgr;                      // @ 0x82606430
bool Float_Approach(float* pValue, float target, float rate, float timeStep);       // @ 0x820C99B0  approaches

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
    grcState_SetTexture(0, 0, pPicture);
    const int width = effects.m_width;
    const int height = effects.m_height;
    grcSetState(grcsAlphaTest, 0);
    grcSetState(grcsAlphaBlend, 0);
    grcSetState(grcsColorWrite, 15);
    grcSetState(grcsDepthTest, 0);
    grcSetState(grcsDepthWrite, 1);
    const int pictureHeight = pPicture->GetHeight();
    grcBlit(0, 0, width, height, 1.0f, 0, 0, pPicture->GetWidth(), pictureHeight, {0x00FFFFFF});
    grcState_SetTexture(0, 0, g_pNoneTexture);
}

/** pongPostEffects_BeginCallback @ 0x82226428 | size: 0x458 */
void pongPostEffects_BeginCallback() {
    const bool hasReflections =
        HasPostEffect(pongDrawBucketManager::kPostEffect1) || HasPostEffect(pongDrawBucketManager::kPostEffect4);
    pongDrawBucket_SetDefaultStates(0);
    pongCameraMgr_UseViewport(g_pCameraMgr);
    pongCameraMgr_GetViewport(g_pCameraMgr)->SetWorldMatrix(g_identityMatrix, g_identityMatrix);
    if (HasPostEffect(pongDrawBucketManager::kPostEffect2) || HasPostEffect(pongDrawBucketManager::kPostEffect1)) {
        pongGetGraphicsManager()->m_pShadowMap->GenerateShadowMaps();
    }

    // The level follows the intensity of the match at once, and goes back slowly.
    const float intensity = Clamp01(static_cast<const plyrIntensityMgr*>(g_pIntensityMgr)->m_deepFocus);
    float& levelIntensity = g_pLevelDataManager->m_onFireAmount;
    if (intensity > 0.0f) {
        levelIntensity = Clamp01(intensity / (0.4f / 3.0f));
    } else {
        Float_Approach(&levelIntensity, 0.0f, 5.0f, g_timeManager.m_realFrameTime);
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
    hostScene_Begin(*pongCameraMgr_GetViewport(g_pCameraMgr));
    hostScene_DrawReflections(*pReflections, hasReflections);
    pEffects->Begin(true, false, false);
    pongCameraMgr_UseViewport(g_pCameraMgr);
    if (!hasReflections) {
        bool& usesKeptFrame = g_pGameData->m_bUseKeptFrame;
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
    if (hasEffects && !hostScene_ReplacesLights()) {
        g_pLightGlowMgr->Draw(false);
    }
    pongPostEffects* const pEffects = static_cast<pongPostEffects*>(g_renderContext);
    pEffects->End();
    hostScene_End(pEffects->m_pCourt, hasEffects);
    pEffects->Draw();
    pEffects->SetOverlayStates();
    pongGammaControl* const pGammaControl = pongGetGraphicsManager()->m_pGammaControl;
    pGammaControl->Update();
    if (pGammaControl->m_drawsCurves) {
        pGammaControl->DrawCurves();
    }

    if (hasEffects) {
        // What is drawn on the finished picture has a camera that fits the size of the screen.
        cameraViewport viewport(*pongCameraMgr_GetViewport(g_pCameraMgr));
        const float scale = static_cast<float>(g_screenHeight) / static_cast<float>(pEffects->m_height);
        const float aspectRatio = viewport.GetAspectRatio();
        viewport.m_fieldOfView *= scale;
        viewport.m_aspectRatio = aspectRatio / scale;
        viewport.m_isPerspective = true;
        viewport.UpdatePerspective();
        g_pHudOverlay = &viewport;
        grcViewport_Apply();
        grcState_Reset();
        if (!hostScene_ReplacesLights()) {
            g_pLightShaftMgr->Render(0);
        }
        static constexpr int kPlayerCount = 2;
        for (int i = 0; i < kPlayerCount; ++i) {
            const pongPlayer* const pPlayer = plrPlayerMgr::GetPlayer(i);
            if (pPlayer != nullptr && pPlayer->m_pTrails[0] != nullptr) {
                pPlayer->m_pTrails[0]->Render(0);
            }
        }
        pongCameraMgr_UseViewport(g_pCameraMgr);
    }
    hostScene_KeepPicture();

    // The shadows of this frame are used up.
    for (bool(&castsShadow)[pongShadowMap::kFrameCount] : static_cast<pongShadowMap*>(g_pShadowMap)->m_bCastsShadow) {
        castsShadow[g_phFrameCounter] = false;
    }
    grcClear(false, 0xFF000000, true, 1.0f, 0);
}

/** pongMotionBlur_BeginCallback @ 0x82226EC0 | size: 0x30 */
void pongMotionBlur_BeginCallback() {
    pongDrawBucket_ResetDevice();
    g_pMotionBlur->Begin();
}

/** pongMotionBlur_EndCallback @ 0x82226EF0 | size: 0x10 */
void pongMotionBlur_EndCallback() {
    g_pMotionBlur->End();
}
