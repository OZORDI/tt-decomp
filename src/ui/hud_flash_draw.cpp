/**
 * hud_flash_draw.cpp — draws the Flash movie of a screen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "hud_internal.hpp"

#include "../game/camera/camera_viewport.hpp"
#include "../game/match/pong_context.hpp"
#include "../game/match/render_thread.hpp"
#include "../game/pong_post_effects.hpp"
#include "../game/pong_shadow_map.hpp"
#include "../graphics/grc_device.hpp"
#include "../graphics/grc_state.hpp"
#include "../graphics/grc_texture.hpp"
#include "../graphics/grc_tiling.hpp"
#include "rage/game_loop_types.h"

extern void* g_pGrcDeviceAlt;                   // @ 0x825EBA9C  the default cameraViewport
extern void* g_pHudOverlay;                     // @ 0x825EBAA0  the current cameraViewport
extern "C" uint32_t g_phFrameCounter;           // @ 0x825C4898  the frame that is being drawn
extern "C" uint32_t g_grcDevicePtr;             // @ 0x8260637C  guest address: shadows and motion blur of players
extern "C" const float g_identityMatrix[16]; // @ 0x825CB800

bool g_bFlashDrawHasSemaphore = false;          // @ 0x8260660C  g_bNetworkDebugFlag is the one of the game thread

extern void game_2E80(void* viewport);          // @ 0x82152E80  sends the matrices to the shader registers
extern "C" void grcState_SetTexture(int group, int stage, void* texture);   // @ 0x820F76F8 (was hudFlashBase_76F8_g)  selects a texture

namespace {

const int32_t kAllChannels = 15;
const int kInfinite = -1;

void SetViewport(void* viewport) {
    g_pHudOverlay = viewport;
    if (viewport != nullptr) {
        cameraViewport* const camera = static_cast<cameraViewport*>(viewport);
        camera->UpdateScreenMatrix();
        game_2E80(camera);
        grcDevice_SetViewport(camera->m_window);
    }
}

/** The whole screen, with positions in its own space. */
void SetFullScreenViewport() {
    SetViewport(g_pGrcDeviceAlt);
    cameraViewport* const camera = static_cast<cameraViewport*>(g_pHudOverlay);
    camera->m_height = 0;
    camera->m_width = 0;
    camera->UpdateScreenMatrix();
    camera->SetWindow(0, 0, camera->m_width, camera->m_height);

    const rage::cmMatrix34& identity = *reinterpret_cast<const rage::cmMatrix34*>(g_identityMatrix);
    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(identity, identity);
}

void SetPlayerAlpha(float first, float second) {
    pongShadowMap* const shadows = static_cast<pongShadowMap*>(g_pShadowMap);
    shadows->m_playerAlpha[0] = first;
    shadows->m_playerAlpha[1] = second;
}

}  // namespace

/** Draws the scene for the movie. Expanded inline in Draw. */
void hudFlashBase::DrawScene(uint32_t frame) {
    const bool alphaTest = g_grcState[grcsAlphaTest] != 0;
    const int32_t colorWrite = g_grcState[grcsColorWrite];
    const int32_t alphaFunc = g_grcState[grcsAlphaFunc];
    const bool depthWrite = g_grcState[grcsDepthWrite] != 0;
    // The original reads this state here and sets the blend set to it below.
    const int32_t blendSet = g_grcState[grcsBlendSet - 1];

    grcState_Reset();
    grcSetState(grcsDepthTest, 0);
    grcSetState(grcsColorWrite, kAllChannels);
    grcSetState(grcsAlphaBlend, 0);
    grcSetState(grcsAlphaTest, 0);
    grcSetState(grcsBlendSet, grcbsNormal);
    grcState_FlushIfNeeded();

    grcTexture* const picture = *reinterpret_cast<grcTexture**>(static_cast<uintptr_t>(g_grcDevicePtr));
    GetPostEffects()->DrawOnTarget(m_pSceneTarget, m_focus[frame], m_depthOfField[frame], m_playerAlphaA[frame],
                                   m_playerAlphaB[frame], picture);
    SetPlayerAlpha(m_playerAlphaA[frame], m_playerAlphaB[frame]);

    grcSetState(grcsDepthWrite, depthWrite);
    grcSetState(grcsAlphaFunc, alphaFunc);
    grcSetState(grcsColorWrite, colorWrite);
    grcSetState(grcsBlendSet, blendSet);
    grcSetState(grcsAlphaTest, alphaTest);
    grcState_FlushIfNeeded();
}

/** hudFlashBase::Draw @ 0x822EB380 | size: 0x890 */
void hudFlashBase::Draw(int) {
    const uint32_t frame = g_phFrameCounter;
    if (GetRenderThread() != nullptr && !g_bFlashDrawHasSemaphore) {
        sysThread_WaitTimeout(GetRenderThread()->m_hFlashSemaphore, kInfinite);
        g_bFlashDrawHasSemaphore = true;
    }

    // Without multisampling the movie goes on top of what the game drew.
    const bool isAntialiased =
        m_bAntialiased || m_backgroundBrightness < 1.0f || g_pShell->m_currentState != GAME_STATE_GAME;
    const bool keepsBackground =
        !m_bNoBackground[frame] && (g_pShell->m_currentState == GAME_STATE_LOADING ||
                                    (GetRenderThread() != nullptr && !GetRenderThread()->m_bFree));
    m_bNoBackground[frame] = false;

    grcState_Reset();
    if (m_bDrawsScene[frame] && m_pSceneTarget != nullptr) {
        DrawScene(frame);
    } else {
        SetPlayerAlpha(1.0f, 1.0f);
    }

    const bool alphaBlend = g_grcState[grcsAlphaBlend] != 0;
    const bool alphaTest = g_grcState[grcsAlphaTest] != 0;
    const bool depthTest = g_grcState[grcsDepthTest] != 0;
    const bool depthWrite = g_grcState[grcsDepthWrite] != 0;
    const int32_t depthFunc = g_grcState[grcsDepthFunc];
    const int32_t lighting = g_grcState[grcsLighting];
    const int32_t cullMode = g_grcState[grcsCullMode];

    const grcTexture* background = nullptr;
    if (isAntialiased) {
        if (keepsBackground) {
            background = g_pGrcTextureFactory->GetBackBuffer(true);
        }
        const grcResolveFlags clearFlags = {true, true, 0xFF000000, 1.0f, 0};
        grcDevice_BeginTiledRendering(nullptr, nullptr, &clearFlags, 4, 0, 0);
    }

    void* const oldViewport = g_pHudOverlay;
    SetFullScreenViewport();
    grcState_Reset();
    grcSetState(grcsColorWrite, kAllChannels);
    grcSetState(grcsAlphaBlend, 0);
    grcSetState(grcsAlphaTest, 0);
    grcSetState(grcsDepthTest, 1);
    grcSetState(grcsDepthWrite, 1);
    grcSetState(grcsDepthFunc, grccfAlways);
    grcSetLighting(grclmNone);
    grcSetState(grcsCullMode, 0);
    grcState_FlushIfNeeded();

    if (isAntialiased && background != nullptr) {
        grcState_SetTexture(0, 0, const_cast<grcTexture*>(background));
        const uint32_t level = static_cast<uint8_t>(static_cast<int32_t>(m_backgroundBrightness * 255.0f));
        const grcColor32 color = {0xFF000000 | level << 16 | level << 8 | level};
        const int height = background->GetHeight();
        grcBlit(0, 0, g_screenWidth, g_screenHeight, 1.0f, 0, 0, background->GetWidth(), height, color);
        grcState_SetTexture(0, 0, g_pNoneTexture);
    }

    grcSetState(grcsDepthFunc, grccfLessEqual);
    grcSetState(grcsAlphaBlend, 1);
    g_pD3DDevice->SetRenderState(D3DRS_HALFPIXELOFFSET, 1);
    m_pFlashContext->Draw();
    g_pD3DDevice->SetRenderState(D3DRS_HALFPIXELOFFSET, 0);
    if (isAntialiased) {
        grcDevice_EndTiledRendering();
    }

    grcSetState(grcsAlphaBlend, alphaBlend);
    grcSetState(grcsAlphaTest, alphaTest);
    grcSetState(grcsDepthTest, depthTest);
    grcSetState(grcsDepthWrite, depthWrite);
    grcSetState(grcsDepthFunc, depthFunc);
    grcSetLighting(lighting);
    grcSetState(grcsCullMode, cullMode);
    SetViewport(oldViewport);

    if (GetRenderThread() != nullptr && g_bFlashDrawHasSemaphore) {
        sysIpcReleaseSema(GetRenderThread()->m_hFlashSemaphore, 1, nullptr);
        g_bFlashDrawHasSemaphore = false;
    }
}
