/**
 * host_surroundings.cpp — the surroundings of the table as pictures in five directions, for the reflections
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The levels have pieces for the reflection of the floor that stand on their heads below it, so
 * the camera is below the floor too, and nothing has to be mirrored here. One direction is drawn in each picture. The
 * players and the ball are not in it: they are near the floor, where the mirrored scene of the game is better.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "game/camera/camera_viewport.hpp"
#include "game/level/lvl_level.hpp"
#include "game/level/lvl_level_mgr.hpp"
#include "game/pong_draw_bucket.hpp"
#include "game/pong_drawable.hpp"
#include "game/pong_graphics_manager.hpp"
#include "game/pong_level_view.hpp"
#include "game/pong_reflections.hpp"
#include "graphics/grc_device.hpp"
#include "graphics/grc_state.hpp"
#include "graphics/grc_texture.hpp"
#include "graphics/pong_light_glow.hpp"
#include "platform/apple/graphics_settings.hpp"
#include "platform/apple/metal_effects.hpp"
#include "platform/host_scene.hpp"
#include "rage/grmodel/grm_shader.hpp"

namespace {

using metal::effects::Face;
using metal::effects::kFaces;

constexpr int kSize = 512;    // pixels
constexpr float kPosition[3] = {0.0f, -1.5f, 0.0f};
constexpr float kNearClip = 0.05f;

/** Down in the mirrored world is up in the real one. Right, up and the way back are the axes of a camera. */
constexpr Face kFaceSides[kFaces] = {
    {{-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, -1.0f, 0.0f}},
    {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, -1.0f}},
    {{-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}},
    {{0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}},
    {{0.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}},
};

grcRenderTarget* s_pColor = nullptr;
grcRenderTarget* s_pDepth = nullptr;
int              s_next = 0;
const lvlLevel*  s_pLevel = nullptr;    // that the pictures show

void CreateTargets() {
    grcRenderTargetParams params{};
    params.m_multiSample = 1;
    params.m_bHasSurface = true;
    params.m_bHierarchicalZ = true;
    params.m_bPlaceAfter = true;
    s_pDepth = g_pGrcTextureFactory->CreateRenderTarget("Surroundings zbuffer", grcRenderTarget::kDepthBuffer, kSize, kSize,
                                                        32, &params);
    params.m_bHasTexture = true;
    params.m_pPrevious = reinterpret_cast<rage::grcRenderTargetXenon*>(s_pDepth);
    s_pColor = g_pGrcTextureFactory->CreateRenderTarget("Surroundings", grcRenderTarget::kPermanent, kSize, kSize, 32, &params);
}

void DrawPiece(const lvlLevel& level, int number, bool isAlways, int bucket) {
    lvlLevelPiece* const pPiece = level.m_pieceCount > number ? level.m_pPieces[number] : nullptr;
    if (pPiece != nullptr && (isAlways || pPiece->IsVisible())) {
        pongDrawBucket_SetDefaultStates(bucket < 4 ? bucket : 0);
        grcSetState(grcsColorWrite, 15);
        static_cast<pongRenderable*>(pPiece)->Render(bucket);
    }
}

void DrawFace(const lvlLevel& level, int number, int32_t variant) {
    const Face& face = kFaceSides[number];
    cameraViewport viewport(*pongCameraMgr_GetViewport(g_pCameraMgr));
    rage::Matrix34 camera;
    camera.m_aRows[0] = {face.m_right[0], face.m_right[1], face.m_right[2], 0.0f};
    camera.m_aRows[1] = {face.m_up[0], face.m_up[1], face.m_up[2], 0.0f};
    camera.m_aRows[2] = {-face.m_forward[0], -face.m_forward[1], -face.m_forward[2], 0.0f};
    camera.m_aRows[3] = {kPosition[0], kPosition[1], kPosition[2], 0.0f};
    viewport.m_fieldOfView = 90.0f;
    viewport.m_aspectRatio = 1.0f;
    viewport.m_nearClip = kNearClip;
    viewport.m_isPerspective = true;
    viewport.UpdatePerspective();
    viewport.SetCameraMatrix(&camera);
    g_pHudOverlay = &viewport;
    grcViewport_Apply();
    viewport.SetWorldMatrix(g_identityMatrix, g_identityMatrix);

    pongDrawBucket_SetDefaultStates(-1);
    g_pGrcTextureFactory->LockRenderTarget(0, s_pColor, s_pDepth, 0, true);
    grcClear(true, 0, true, 1.0f, 0);
    grcLightGroup lights;
    lights.Reset(-1);
    lights.m_ambient = {{1.0f, 1.0f, 1.0f, 1.0f}};
    grcState_SetLightingGroup(lights);
    g_grmForcedVariant = variant;
    for (int bucket = 0; bucket < 4; ++bucket) {
        DrawPiece(level, lvlLevel::PIECE_REFLECTION_ONLY, true, bucket);
    }
    for (const int bucket : {0, 18}) {
        DrawPiece(level, lvlLevel::PIECE_FLOOR_IN_REFLECTION, true, bucket);
        DrawPiece(level, lvlLevel::LAST_DRAWN_PIECE, true, bucket);
    }
    g_grmForcedVariant = -1;
    if (!pongShowsFrontEndLevel()) {
        pongDrawBucket_SetDefaultStates(1);
        g_pLightGlowMgr->Draw(true);
    }
    metal::effects::KeepFace(number, face, kPosition, -viewport.m_projection.m[2][2], -viewport.m_projection.m[3][2]);
    g_pGrcTextureFactory->UnlockRenderTarget(0, nullptr);
    pongCameraMgr_UseViewport(g_pCameraMgr);
    pongDrawBucket_SetDefaultStates(-1);
}

}  // namespace

void hostScene_DrawSurroundings(const pongReflections& reflections) {
    if (graphics::Get(graphics::kReflections) != graphics::kReflectionsCube) {
        s_pLevel = nullptr;
        return;
    }
    const auto* const pManager = g_pLevelMgr;
    const lvlLevel* const pLevel = pongShowsFrontEndLevel() ? pManager->m_pFrontEndLevel : pManager->m_pLevel;
    if (pLevel == nullptr) {
        return;
    }
    if (s_pColor == nullptr) {
        CreateTargets();
        if (s_pColor == nullptr || s_pDepth == nullptr) {
            return;
        }
    }
    const int count = s_pLevel == pLevel ? 1 : kFaces;    // a new level needs all of them at once
    s_pLevel = pLevel;
    for (int i = 0; i < count; ++i) {
        DrawFace(*pLevel, s_next, reflections.m_variant);
        s_next = (s_next + 1) % kFaces;
    }
}

#endif  // TT_PLATFORM_APPLE
