/**
 * screen_capture.cpp — still picture of the last frame behind the pause menu
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "screen_capture.hpp"

#include "camera/camera_viewport.hpp"
#include "game/pong_graphics_manager.hpp"
#include "game/pong_post_effects.hpp"
#include "graphics/draw_frames.h"
#include "graphics/grc_device.hpp"
#include "physics/ph_math.hpp"
#include "platform/host_frame_time.hpp"
#include "rage/at_singleton.hpp"
#include "screen_transition.hpp"

pongScreenCaptureMgr* g_pScreenCaptureMgr = nullptr;  // @ 0x8271A344


namespace {

float GetFrameSeconds(float direction) {
    XVideoMode mode;
    XGetVideoMode(&mode);
    return hostFrameTime_PerPicture(direction / mode.m_refreshRate);
}

void SetViewport(cameraViewport* viewport) {
    g_pHudOverlay = viewport;
    if (viewport != nullptr) {
        cameraViewport* const camera = static_cast<cameraViewport*>(viewport);
        camera->UpdateScreenMatrix();
        grcViewport_SetShaderConstants(camera);
        grcDevice_SetViewport(camera->m_window);
    }
}

}  // namespace

void RequestFrameCapture() {
    pongPostEffects* const effects = GetPostEffects();
    if (effects->m_pKeptFrame != nullptr) {
        effects->m_bKeepsFrame[g_phFrameIndex] = true;
    }
}

/** pongScreenCapture::Render @ 0x822ED968 | size: 0xA0 */
void pongScreenCapture::Render(int) {
    cameraViewport* const oldViewport = g_pHudOverlay;
    SetViewport(g_pGrcDeviceAlt);
    GetPostEffects()->DrawBlurred(0, m_amount[g_phFrameCounter], 0.0f, nullptr, nullptr);
    SetViewport(oldViewport);
}

/** pongScreenCapture::Update @ 0x822ED7B8 | size: 0x1B0 */
void pongScreenCapture::Update() {
    if (m_bWanted && !m_bActive) {
        RequestFrameCapture();
        m_bActive = true;
        m_bVisible = false;
        m_time = 0.0f;
        return;
    }

    if (m_bActive) {
        m_time += GetFrameSeconds(m_bWanted ? 1.0f : -1.0f);
        if (!(m_time >= 0.0f)) {
            m_time = 0.0f;
        }
        if (m_time >= m_duration) {
            m_time = m_duration;
        }
        m_amount[g_phFrameIndex] = ph_ClampAndSin(m_time / m_duration);
        if (m_time == 0.0f) {
            m_bActive = false;
        } else {
            m_bVisible = true;
            if (m_bCrossFade && !m_bWanted) {
                m_bCut = true;
                g_pScreenTransitions->Start(pongScrnTransitionMgr::TRANSITION_FREEZE_AND_CROSS_FADE, true,
                                            netCallback(), netCallback(), true);
            }
        }
    } else {
        m_bVisible = false;
    }

    if (m_bCut) {
        m_time = 0.0f;
        m_bCut = false;
    }
}

/** pongScreenCaptureMgr::Create @ 0x822BFAC8 | size: 0xFC */
void pongScreenCaptureMgr::Create() {
    g_pScreenCaptureMgr = new atSingleton<pongScreenCaptureMgr>;
}
