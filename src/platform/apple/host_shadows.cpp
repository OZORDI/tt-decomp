/**
 * host_shadows.cpp — include/platform/host_shadows.hpp for macOS and iOS
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Works out the constants of tools/assets/liberty_shadows.metal, which does the rest.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "game/camera/camera_viewport.hpp"
#include "platform/apple/graphics_settings.hpp"
#include "platform/apple/soft_shadows.hpp"
#include "platform/host_shadows.hpp"

#include <cmath>

using metal::SoftShadowPlane;

namespace {

constexpr float kLampRadii[] = {0.08f, 0.16f, 0.3f};         // metres, by the softness
constexpr float kLargestRadii[] = {0.08f, 0.15f, 0.25f};

metal::SoftShadows s_shadows{};
SoftShadowPlane    s_planes[2]{};    // floor, table
float              s_viewProjection[4][4]{};

float GetLength(const cameraMatrix44& matrix, int column) {
    return std::hypot(matrix.m[0][column], matrix.m[1][column], matrix.m[2][column]);
}

bool IsSoft() {
    return graphics::Get(graphics::kShadows) != graphics::kShadowsOriginal;
}

/** An index of the lists above. */
int GetSoftness() {
    return IsSoft() ? graphics::Get(graphics::kShadows) - graphics::kShadowsSoftLow : 0;
}

}  // namespace

const metal::SoftShadows& metal::GetSoftShadows() {
    const int softness = GetSoftness();
    s_shadows.m_lampRadius = IsSoft() ? kLampRadii[softness] : 0.0f;
    s_shadows.m_largestRadius = kLargestRadii[softness];
    return s_shadows;
}

void hostShadows_SetPlayerLamps(const cameraMatrix44* pComposites, int count) {
    for (int i = 0; i < 2; ++i) {
        metal::SoftShadowLamp& lamp = s_shadows.m_lamps[i];
        lamp = {};
        if (i >= count) {
            continue;
        }
        // The view only turns and moves, so the lengths of the columns are the numbers of the projection.
        const cameraMatrix44& composite = pComposites[i];
        lamp.m_depthScale = GetLength(composite, 2);
        lamp.m_depthOffset = lamp.m_depthScale * composite.m[3][3] - composite.m[3][2];
        lamp.m_mapWidth = GetLength(composite, 0) * 0.5f;
        lamp.m_mapHeight = GetLength(composite, 1) * 0.5f;
    }
}

void hostShadows_BeginPlanes(const cameraViewport& camera) {
    s_shadows.m_planeMode = metal::kPlaneUnchanged;
    s_shadows.m_hasPlanes = IsSoft();
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            float sum = 0.0f;
            for (int i = 0; i < 4; ++i) {
                sum += camera.m_view.m[row][i] * camera.m_projection.m[i][column];
            }
            s_viewProjection[row][column] = sum;
        }
    }
}

void hostShadows_EndPlanes() {
    s_shadows.m_planeMode = metal::kPlaneUnchanged;
    s_shadows.m_hasPlanes = false;
}

void hostShadows_SetCaster(bool isTable, int lamp, const rage::cmVec4& position, float planeHeight) {
    if (!s_shadows.m_hasPlanes) {
        return;
    }
    SoftShadowPlane& plane = s_planes[isTable ? 1 : 0];
    const float (&m)[4][4] = s_viewProjection;
    constexpr int kColumns[3] = {0, 1, 3};    // x, y and w of the screen
    for (int i = 0; i < 3; ++i) {
        const int column = kColumns[i];
        plane.m_toScreen.columns[0][i] = m[0][column];
        plane.m_toScreen.columns[1][i] = m[2][column];
        plane.m_toScreen.columns[2][i] = m[1][column] * planeHeight + m[3][column];
    }
    plane.m_toPlane = simd_inverse(plane.m_toScreen);
    plane.m_lampHeights[lamp] = position.y - planeHeight;
    s_shadows.m_plane = plane;
    s_shadows.m_planeLamp = static_cast<uint32_t>(lamp);
    s_shadows.m_planeMode = metal::kPlaneCasters;
}

void hostShadows_EndCasters() {
    s_shadows.m_planeMode = metal::kPlaneUnchanged;
}

void hostShadows_SetBlur(bool isTable) {
    if (s_shadows.m_hasPlanes) {
        s_shadows.m_plane = s_planes[isTable ? 1 : 0];
        s_shadows.m_planeMode = metal::kPlaneBlur;
    }
}

void hostShadows_Widen(rage::cmVec4& half) {
    if (s_shadows.m_hasPlanes) {
        const float largest = kLargestRadii[GetSoftness()];
        half.x += largest;
        half.z += largest;
    }
}

#endif  // TT_PLATFORM_APPLE
