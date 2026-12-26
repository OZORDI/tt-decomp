/**
 * pong_post_effects_screen.cpp — the kept picture and the blurred screen, for screen
 * transitions, the pause menu and the movies
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/pong_post_effects.hpp"
#include "graphics/grc_device.hpp"
#include "graphics/grc_state.hpp"
#include "graphics/grc_texture.hpp"
#include "platform/host_scene.hpp"
#include "rage/grmodel/grm_shader.hpp"

/** pongPostEffects::DrawKeptFrame @ 0x821403C0 | size: 0x5C */
void pongPostEffects::DrawKeptFrame(const uint32_t& color) {
    if (m_pKeptFrame != nullptr) {
        DrawTexture(nullptr, m_pKeptFrame, m_crossFade, 0, false, &color);
        hostScene_FadePicture(m_pKeptFrame, color);
    }
}

/** pongPostEffects::DrawMovingFrame @ 0x82140420 | size: 0x1D8 */
void pongPostEffects::DrawMovingFrame(const float (&offset)[2], const float (&size)[2], float /*rotation*/,
                                      bool isLive, const uint32_t& color) {
    if (m_pKeptFrame == nullptr) {
        return;
    }
    const grcTexture* pPicture = m_pKeptFrame;
    if (isLive) {
        pPicture = g_pGrcTextureFactory->GetBackBuffer(true);
        DrawTexture(nullptr, m_pKeptFrame, m_crossFade);
    }
    const float screenWidth = static_cast<float>(g_screenWidth);
    const float screenHeight = static_cast<float>(g_screenHeight);
    const int left = static_cast<int>(screenWidth * (offset[0] + size[0] * -0.5f + 0.5f));
    const int top = static_cast<int>(screenHeight * (offset[1] + size[1] * -0.5f + 0.5f));
    const int width = static_cast<int>(screenWidth * size[0]);
    const int height = static_cast<int>(screenHeight * size[1]);
    SetVar(m_renderMapVar, const_cast<grcTexture*>(pPicture));
    m_pShader->Blit(left, top, left + width, top + height, 0.1f, 0.0f, 0.0f, 1.0f, 1.0f, color, m_crossFade);
    if (!isLive && left == 0 && top == 0 && width == g_screenWidth && height == g_screenHeight) {
        hostScene_FadePicture(m_pKeptFrame, color);
    } else {
        hostScene_CoverPicture();
    }
}

/** pongPostEffects::DrawBlurred @ 0x82140F08 | size: 0x568 */
void pongPostEffects::DrawBlurred(int /*unused*/, float blur, float secondAlpha, grcTexture* pFirst,
                                  grcTexture* pSecond) {
    grcState_Reset();
    g_pGrcTextureFactory->LockRenderTarget(0, m_pCourt, nullptr, 0, true);
    const int32_t depthFunc = g_grcState[grcsDepthFunc];
    grcSetState(grcsDepthFunc, grccfNever);
    if (pFirst == nullptr && pSecond == nullptr) {
        DrawKeptFrame(kWhite);
    } else {
        grcSetState(grcsColorWrite, kAllChannels);
        if (pFirst != nullptr) {
            grcSetState(grcsAlphaBlend, 0);
            grcState_SetTexture(0, 0, pFirst);
            const int pictureHeight = pFirst->GetHeight();
            const int pictureWidth = pFirst->GetWidth();
            const int height = m_pCourt->GetHeight();
            grcBlit(0, 0, m_pCourt->GetWidth(), height, 1.0f, 0, 0, pictureWidth, pictureHeight, {kWhite});
        }
        grcSetState(grcsAlphaBlend, 1);
        grcSetState(grcsBlendSet, grcbsNormal);
        grcSetState(grcsColorWrite, kColorChannels);
        if (pSecond != nullptr) {
            grcState_SetTexture(0, 0, pSecond);
            const uint32_t color = static_cast<uint32_t>(static_cast<int32_t>(secondAlpha * 255.0f)) << 24 | 0x00FFFFFF;
            const int pictureHeight = pSecond->GetHeight();
            const int pictureWidth = pSecond->GetWidth();
            const int height = m_pCourt->GetHeight();
            grcBlit(0, 0, m_pCourt->GetWidth(), height, 1.0f, 0, 0, pictureWidth, pictureHeight, {color});
        }
        grcState_SetTexture(0, 0, g_pNoneTexture);
        grcSetState(grcsColorWrite, kAllChannels);
    }
    g_pGrcTextureFactory->UnlockRenderTarget(0, nullptr);

    DrawTexture(m_pQuarter, m_pCourt, m_downSampleRT);
    DrawTexture(m_pQuarter, m_pQuarter, m_gaussianBlur, m_renderMapLinearVar);
    DrawTexture(m_pSixteenth, m_pQuarter, m_downSampleRT);
    DrawTexture(m_pSixteenth, m_pSixteenth, m_gaussianBlur, m_renderMapLinearVar);
    DrawTexture(m_pQuarter, m_pSixteenth, m_scaledCopyRT, m_renderMapLinearVar);
    DrawTexture(m_pQuarter, m_pQuarter, m_gaussianBlur, m_renderMapLinearVar);
    DrawTexture(m_pQuarter, m_pQuarter, m_gaussianBlur, m_renderMapLinearVar);

    SetVar(m_dofParamsVar, FXLConstant{{blur, blur, 1.0f, 1.0f}});
    SetVar(m_fullResMapVar, m_pCourt);
    DrawTexture(nullptr, m_pQuarter, m_crossBlend, m_renderMapLinearVar);
    hostScene_CoverPicture();
    grcSetState(grcsDepthFunc, depthFunc);
}
