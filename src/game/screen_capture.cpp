/**
 * screen_capture.cpp — still picture of the last frame behind the pause menu
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "screen_capture.hpp"

#include "camera/camera_viewport.hpp"
#include "game/pong_post_effects.hpp"
#include "graphics/grc_device.hpp"
#include "screen_transition.hpp"

extern void* g_pGrcDeviceAlt;               // @ 0x825EBA9C  the default cameraViewport
extern void* g_pHudOverlay;                 // @ 0x825EBAA0  the current cameraViewport
extern uint32_t g_phFrameIndex;             // @ 0x826065DC  the frame that is being filled
extern "C" uint32_t g_phFrameCounter;       // @ 0x825C4898  the frame that is being drawn

extern float ph_ClampAndSin(float t);       // @ 0x820CB6A0  sin(t * pi/2), clamped outside [0, 1]
extern void game_2E80(void* viewport);      // @ 0x82152E80  sends the matrices to the shader registers

/** The Xbox SDK's XVIDEO_MODE. */
struct XVideoMode {
    uint32_t m_width;           // +0x00
    uint32_t m_height;          // +0x04
    uint32_t m_isInterlaced;    // +0x08
    uint32_t m_isWideScreen;    // +0x0C
    uint32_t m_isHiDef;         // +0x10
    float m_refreshRate;        // +0x14
    uint32_t m_reserved[6];     // +0x18
};
extern "C" void XGetVideoMode(XVideoMode* mode);    // @ 0x82585F0C

namespace {

float GetFrameSeconds(float direction) {
    XVideoMode mode;
    XGetVideoMode(&mode);
    return direction / mode.m_refreshRate;
}

void SetViewport(void* viewport) {
    g_pHudOverlay = viewport;
    if (viewport != nullptr) {
        cameraViewport* const camera = static_cast<cameraViewport*>(viewport);
        camera->UpdateScreenMatrix();
        game_2E80(camera);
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

/** pongScreenCapture::Draw @ 0x822ED968 | size: 0xA0 */
void pongScreenCapture::Draw(int) {
    void* const oldViewport = g_pHudOverlay;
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
    g_pScreenCaptureMgr = new pongScreenCaptureMgr;
}
