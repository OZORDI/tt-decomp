/**
 * gamma_control.cpp — Brightness of the picture
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "graphics/gamma_control.hpp"

#include <cmath>

#include "game/camera/camera_viewport.hpp"
#include "graphics/d3d_device.hpp"
#include "graphics/grc_draw.hpp"
#include "graphics/grc_immediate.hpp"
#include "graphics/grc_state.hpp"
#include "graphics/grc_texture.hpp"
#include "rage/sys_param.hpp"
#include "xam/video.h"

extern "C" void* g_pOptionsData;    // @ 0x8271A364  +0x38 is the brightness, 0 to 10
extern void* g_pHudOverlay;         // @ 0x825EBAA0  the current cameraViewport

struct D3DGAMMARAMP {
    uint16_t m_red[256];
    uint16_t m_green[256];
    uint16_t m_blue[256];
};
extern "C" void D3DDevice_SetGammaRamp(D3DDevice* pDevice, uint32_t flags, const D3DGAMMARAMP* pRamp);  // @ 0x823567C8

sysParam PARAM_nogamma("nogamma");    // @ 0x825CA540

static D3DGAMMARAMP s_gammaRamp;      // @ 0x825EB300

/** pongGammaControl::pongGammaControl @ 0x8214AD18 | size: 0xE4 */
pongGammaControl::pongGammaControl() {
    if (PARAM_nogamma.IsSet()) {
        m_bIsLinear = false;    // so the option has no effect
    }
    VIDEO_MODE mode;
    XGetVideoMode(&mode);
    if (mode.fIsHiDef != 0) {
        m_gammaBright = 1.6f;
        m_gammaNormal = 1.36f;
    } else {
        m_gammaNormal = 1.2f;
    }
}

static uint16_t ToRampEntry(double value) {
    value = value >= 0.0 ? value : 0.0;
    value = value >= 1.0 ? 1.0 : value;
    return static_cast<uint16_t>(static_cast<int64_t>(static_cast<float>(value) * 65535.0f));
}

static void SetRampEntry(int index, double value) {
    const uint16_t entry = ToRampEntry(value);
    s_gammaRamp.m_red[index] = entry;
    s_gammaRamp.m_green[index] = entry;
    s_gammaRamp.m_blue[index] = entry;
}

/** pongGammaControl::Update @ 0x8214AE00 | size: 0x228 */
void pongGammaControl::Update() {
    const float kInverse255 = 0.003921569f;
    if (m_bIsLinear) {
        for (int i = 0; i < 256; ++i) {
            SetRampEntry(i, static_cast<float>(i) * kInverse255);
        }
        D3DDevice_SetGammaRamp(g_pD3DDevice, 0, &s_gammaRamp);
        return;
    }

    const int32_t brightness = *reinterpret_cast<const int32_t*>(static_cast<const uint8_t*>(g_pOptionsData) + 0x38);
    if (brightness == m_brightness) {
        return;
    }
    const float position = static_cast<float>(brightness) * 0.1f;
    float gamma;
    if (position < 0.5f) {
        gamma = (m_gammaNormal - m_gammaDark) * position * 2.0f + m_gammaDark;
    } else {
        gamma = (m_gammaBright - m_gammaNormal) * (position - 0.5f) * 2.0f + m_gammaNormal;
    }
    if (m_bUsesFixedGamma) {
        gamma = m_fixedGamma;
    }
    const float exponent = 1.0f / gamma;
    for (int i = 0; i < 256; ++i) {
        SetRampEntry(i, static_cast<float>(pow(static_cast<float>(i) * kInverse255, exponent)));
    }
    D3DDevice_SetGammaRamp(g_pD3DDevice, 0, &s_gammaRamp);
    m_brightness = brightness;
}

/** x goes from 0 to 1, y from -0.5 to 0. */
static void DrawCurve(const uint16_t (&curve)[256], uint32_t color, float z) {
    grcBegin(grcdmLineStrip, 256);
    g_grcImmediateColor = color;
    for (int i = 0; i < 256; ++i) {
        grcVertex3f(static_cast<float>(i) * 0.003921569f,
                    static_cast<float>(curve[i]) * 1.5259022e-05f * 0.5f - 0.5f, z);
    }
    grcEnd();
}

/** pongGammaControl::DrawCurves @ 0x8214B028 | size: 0x344 */
void pongGammaControl::DrawCurves() const {
    rage::cmMatrix34 identity;
    identity.m_aRows[0] = {1.0f, 0.0f, 0.0f, 0.0f};
    identity.m_aRows[1] = {0.0f, 1.0f, 0.0f, 0.0f};
    identity.m_aRows[2] = {0.0f, 0.0f, 1.0f, 0.0f};
    identity.m_aRows[3] = {0.0f, 0.0f, 0.0f, 0.0f};
    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(identity, identity);

    grcSetState(grcsBlendSet, grcbsAddOpaque);
    grcSetTexture(g_pNoneTexture);
    grcSetState(grcsDepthWrite, 0);
    grcSetState(grcsDepthTest, 0);
    grcState_FlushIfNeeded();

    DrawCurve(s_gammaRamp.m_red, 0xFFFF0000, 0.0f);
    DrawCurve(s_gammaRamp.m_green, 0xFF00FF00, 0.1f);
    DrawCurve(s_gammaRamp.m_blue, 0xFF0000FF, 0.2f);
}
