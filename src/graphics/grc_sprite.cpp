/**
 * grc_sprite.cpp — pictures that always face the camera
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "grc_sprite.hpp"

#include "grc_immediate.hpp"

#include "game/camera/camera_viewport.hpp"
#include "graphics/color.hpp"
#include "rage/math/rounded_product.hpp"

#include <cmath>

extern void* g_pHudOverlay;                 // @ 0x825EBAA0  the current cameraViewport

grcSpriteFrame        g_grcWholeTexture[1] = {{0.0f, 1.0f, 1.0f, 0.0f}};    // @ 0x825C2ADC
const grcSpriteFrame* g_grcSpriteFrames = g_grcWholeTexture;            // @ 0x825C2B10
grcSpriteKey          g_grcSpriteKeys[9];      // @ 0x82719FE0

namespace {

template <int N> struct Grid {
    grcSpriteFrame m_frames[N * N];
};

/**
 * The frames of a texture with n * n of them, each a little smaller than its part of the texture. With 7 or 8
 * columns two frames of the seventh row are, by mistake, those of the row above, as in the original.
 */
template <int N> constexpr Grid<N> MakeGrid() {
    constexpr double kBorder = 1.0 / 128.0;
    Grid<N> grid{};
    for (int i = 0; i < N * N; ++i) {
        const int column = i % N;
        const int row    = N >= 7 && i / N == 6 && (column == 5 || column == 6) ? 5 : i / N;
        grid.m_frames[i] = {static_cast<float>((column + kBorder) / N), static_cast<float>((row + 1 - kBorder) / N),
                            static_cast<float>((column + 1 - kBorder) / N), static_cast<float>((row + kBorder) / N)};
    }
    return grid;
}

constexpr Grid<2> kGrid2 = MakeGrid<2>();    // @ 0x825D2510
constexpr Grid<3> kGrid3 = MakeGrid<3>();    // @ 0x825D1DA0
constexpr Grid<4> kGrid4 = MakeGrid<4>();    // @ 0x825D2550
constexpr Grid<5> kGrid5 = MakeGrid<5>();    // @ 0x825D2380
constexpr Grid<6> kGrid6 = MakeGrid<6>();    // @ 0x825D2140
constexpr Grid<7> kGrid7 = MakeGrid<7>();    // @ 0x825D1E30
constexpr Grid<8> kGrid8 = MakeGrid<8>();    // @ 0x825D2650

}  // namespace

const grcSpriteFrame* const g_grcGridFrames[8] = {
    g_grcWholeTexture, kGrid2.m_frames, kGrid3.m_frames, kGrid4.m_frames,
    kGrid5.m_frames,   kGrid6.m_frames, kGrid7.m_frames, kGrid8.m_frames,
};    // @ 0x825C2AF0

namespace {

constexpr int kAngleCount = 512;

/** Directions of the sides of a picture. */
struct Axes {
    rage::cmVec4 m_right;
    rage::cmVec4 m_up;
};

}  // namespace

rage::cmVec4 g_grcSpriteUp;         // @ 0x82715FB0
rage::cmVec4 g_grcSpriteRight;      // @ 0x82715FC0
Axes g_grcSpriteAxes[512];          // @ 0x82715FD0  turned by a multiple of 1/512 turn
rage::cmVec4 g_grcSpriteForward;    // @ 0x82719FD0

/** grcSprite_SetCamera @ 0x8240FE58 | size: 0x200 */
void grcSprite_SetCamera() {
    const rage::Matrix34& camera = static_cast<const cameraViewport*>(g_pHudOverlay)->m_camera;
    g_grcSpriteRight   = camera.m_aRows[0];
    g_grcSpriteUp      = camera.m_aRows[1];
    g_grcSpriteForward = camera.m_aRows[2];
    const rage::cmVec4& axis = g_grcSpriteForward;
    for (int i = 0; i < kAngleCount; ++i) {
        const float angle  = static_cast<float>(i) * (1.0f / kAngleCount) * 6.2831855f;
        const float cosine = static_cast<float>(cos(angle));
        const float sine   = static_cast<float>(sin(angle));
        const float rest   = 1.0f - cosine;
        const auto turn = [&](const rage::cmVec4& v) {
            const float xy = rage::RoundedProduct(axis.y * axis.x, rest);
            const float xz = rage::RoundedProduct(axis.z * axis.x, rest);
            const float yz = rage::RoundedProduct(axis.z * axis.y, rest);
            const float xSine = rage::RoundedProduct(axis.x, sine);
            const float ySine = rage::RoundedProduct(axis.y, sine);
            const float zSine = rage::RoundedProduct(axis.z, sine);
            const float x = v.x * __builtin_fmaf(axis.x * axis.x, rest, cosine) + v.y * (xy - zSine) +
                            v.z * (ySine + xz);
            const float y = v.x * (zSine + xy) + v.y * __builtin_fmaf(axis.y * axis.y, rest, cosine) +
                            v.z * (yz - xSine);
            const float z = v.x * (xz - ySine) + v.y * (xSine + yz) +
                            v.z * __builtin_fmaf(axis.z * axis.z, rest, cosine);
            return rage::cmVec4{x, y, z, x};    // the original leaves a copy of x in w
        };
        g_grcSpriteAxes[i].m_right = turn(g_grcSpriteRight);
        g_grcSpriteAxes[i].m_up    = turn(g_grcSpriteUp);
    }
}

/** grcSprite_Draw @ 0x82410058 | size: 0x2CC */
void grcSprite_Draw(int frame, float angle, float x, float y, float z, float halfWidth, float halfHeight, uint32_t color) {
    const grcSpriteFrame& part = g_grcSpriteFrames[frame];
    const rage::cmVec4* pRight = &g_grcSpriteRight;
    const rage::cmVec4* pUp    = &g_grcSpriteUp;
    if (angle != 0.0f) {
        const Axes& axes = g_grcSpriteAxes[static_cast<int32_t>(angle * 0.15915494f * kAngleCount) & (kAngleCount - 1)];
        pRight = &axes.m_right;
        pUp    = &axes.m_up;
    }
    const float rightX = rage::RoundedProduct(pRight->x, halfWidth);
    const float rightY = rage::RoundedProduct(pRight->y, halfWidth);
    const float rightZ = rage::RoundedProduct(pRight->z, halfWidth);
    const float upX = rage::RoundedProduct(pUp->x, halfHeight);
    const float upY = rage::RoundedProduct(pUp->y, halfHeight);
    const float upZ = rage::RoundedProduct(pUp->z, halfHeight);
    grcVertex(x - rightX - upX, y - rightY - upY, z - rightZ - upZ, 0.0f, 0.0f, 0.0f, color, part.m_left, part.m_top);
    grcVertex(rightX + x - upX, rightY + y - upY, rightZ + z - upZ, 0.0f, 0.0f, 0.0f, color, part.m_right, part.m_top);
    grcVertex(upX + rightX + x, upY + rightY + y, upZ + rightZ + z, 0.0f, 0.0f, 0.0f, color, part.m_right, part.m_bottom);
    grcVertex(x - rightX + upX, y - rightY + upY, z - rightZ + upZ, 0.0f, 0.0f, 0.0f, color, part.m_left, part.m_bottom);
}

/** grcSprite_DrawKey @ 0x82410328 | size: 0xF4 */
void grcSprite_DrawKey(int frame, int key, float time, float x, float y, float z) {
    const grcSpriteKey& state = g_grcSpriteKeys[key];
    const float age = time - state.m_time;
    float color[4];
    for (int i = 0; i < 4; ++i)
        color[i] = __builtin_fmaf(age, state.m_colorRate[i], state.m_color[i]);
    uint32_t packedColor;
    util_PackColorRGBA(&packedColor, color);
    grcSprite_Draw(frame, __builtin_fmaf(state.m_angleRate, age, state.m_angle), x, y, z,
                   __builtin_fmaf(state.m_halfWidthRate, age, state.m_halfWidth),
                   __builtin_fmaf(state.m_halfHeightRate, age, state.m_halfHeight), packedColor);
}
