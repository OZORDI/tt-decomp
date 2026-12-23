/**
 * dcam_polar_cam.cpp — Debug camera that orbits a target
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Not decompiled: LookAt, Update, SetPolar and the matrix update at 0x823F7880.
 */

#include "dcam_polar_cam.hpp"

#include <cmath>
#include <cstring>
#include <string>

using rage::cmVec4;

// Draws text with a shadow and returns the y of the next line. In rage/data/rage_dat.cpp.
int DrawDebugText(int x, int y, const char* text, uint32_t color);  // @ 0x8227DEC0

extern "C" {
// Counts the open 2D passes, and sets the device up for the first.
void rage_0000(void);          // @ 0x82150000
extern int32_t lbl_825EB97C;   // number of open 2D passes
extern void* g_binkVideoPlayer;  // @ 0x825EB988, really the graphics device
}

/** SafeAcos @ 0x8227DD20 | size: 0x78 */
static float SafeAcos(float x) {
    if (x > -1.0f) {
        return x < 1.0f ? std::acos(x) : 0.0f;
    }
    return 3.1415927f;
}

/** dcamPolarCam::dcamPolarCam @ 0x8227DFD8 | size: 0x16C — 10 units from the origin, slightly above */
dcamPolarCam::dcamPolarCam() {
    m_zUp = false;
    m_unk20 = {0.0f, 1.0f, 0.0f, 0.0f};
    m_unk114 = 0;
    m_unk110 = 0;
    std::memset(m_buttons, 0, sizeof m_buttons);
    SetPolar({0.0f, 0.0f, 0.0f, 0.0f}, 10.0f, 0.0f, 0.1f);
}

/**
 * dcamPolarCam::SetMatrix @ 0x8227E1A8 | size: 0x160
 *
 * Puts the camera at a matrix, with the target at the default distance in front of it.
 */
void dcamPolarCam::SetMatrix(const rage::cmMatrix34* pMatrix) {
    const cmVec4& xAxis = pMatrix->m_aRows[0];
    const cmVec4& yAxis = pMatrix->m_aRows[1];
    const cmVec4& zAxis = pMatrix->m_aRows[2];

    m_matrix = *pMatrix;
    m_unk64 = false;
    if (m_pTrackPosition != nullptr) {
        m_matrix.m_aRows[3] = m_matrix.m_aRows[3] - *m_pTrackPosition;
    }

    m_distance = m_defaultDistance;
    m_followAzimuth = 0.0f;
    m_target = zAxis * -m_defaultDistance + pMatrix->m_aRows[3];

    m_azimuth = SafeAcos(xAxis.x);
    if (m_zUp ? xAxis.y < 0.0f : xAxis.z > 0.0f) {
        m_azimuth = -m_azimuth;
    }

    if (m_zUp) {
        m_incline = -SafeAcos(zAxis.z);
    } else {
        m_incline = -SafeAcos(yAxis.y);
        if (zAxis.y > 0.0f) {
            m_incline = -m_incline;
        }
    }
}

/**
 * dcamPolarCam::FrameSphere @ 0x823F77D0 | size: 0xAC
 *
 * Targets a sphere from twice its radius. The distance is measured along the
 * z axis of the matrix, so a negative radius gives a positive distance too.
 */
void dcamPolarCam::FrameSphere(const dcamSphere* pSphere) {
    const cmVec4 center = pSphere->m_center;
    const cmVec4 position = m_matrix.m_aRows[2] * (pSphere->m_radius * 2.0f) + center;
    const cmVec4 offset = position - center;
    m_distance = std::sqrt(cmDot3(offset, offset));
    m_target = center;
}

static uint32_t GetTextColor(float opacity) {
    return static_cast<uint32_t>(static_cast<int32_t>(opacity * 255.0f)) << 24 | 0xFFFFFF;
}

/** dcamPolarCam::DrawHelp @ 0x823F7B08 | size: 0x11C */
void dcamPolarCam::DrawHelp(int x, int y, float opacity) {
    rage_0000();
    const uint32_t color = GetTextColor(opacity);
    y = DrawDebugText(x, y, "L1 & R1: zoom in/out", color);
    y = DrawDebugText(x, y, "L2 & R2: up/down", color);
    y = DrawDebugText(x, y, "lLeft & lRight: azimuth left/right", color);
    DrawDebugText(x, y, "lUp & lDown: incline left/right", color);

    if (--lbl_825EB97C == 0) {
        // The device starts with a table of functions that set its render states.
        using SetRenderStateFn = void (*)(void* pDevice, int32_t value);
        reinterpret_cast<SetRenderStateFn>(static_cast<void**>(g_binkVideoPlayer)[101])(g_binkVideoPlayer, 1);
    }
}

/** dcamPolarCam::DrawTitle @ 0x8227DD98 | size: 0x124 — the name, underlined with dashes. */
void dcamPolarCam::DrawTitle(int x, int y, float opacity) {
    const uint32_t color = GetTextColor(opacity);
    y = DrawDebugText(x, y, GetName(), color);
    const char* const pName = GetName();
    const std::string underline(pName != nullptr ? std::char_traits<char>::length(pName) : 0, '-');
    DrawDebugText(x, y, underline.c_str(), color);
}
