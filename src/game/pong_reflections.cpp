/**
 * pong_reflections.cpp — Reflections of the players in the floor and in the table
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/pong_reflections.hpp"

#include "game/creature/pong_creature.hpp"
#include "game/data/gd_unlock_mgr.hpp"
#include "game/level/lvl_level.hpp"
#include "game/level/lvl_level_mgr.hpp"
#include "game/pong_draw_bucket.hpp"
#include "game/pong_drawable.hpp"
#include "game/pong_graphics_manager.hpp"
#include "game/pong_level_view.hpp"
#include "game/pong_post_effects.hpp"
#include "game/pong_shadow_map.hpp"
#include "graphics/grc_device.hpp"
#include "graphics/grc_texture.hpp"
#include "graphics/pong_light_glow.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/grmodel/grm_shader.hpp"

extern "C" const float g_identityMatrix[16];                       // @ 0x825CB800
extern void* g_pGameData;                                          // @ 0x825EAB28
extern void* g_pPlayerMgr;                                         // @ 0x82606430
struct pongPlayer;
const grcLightGroup& pongPlayer_GetLights(pongPlayer* player);     // @ 0x8218E640

extern "C" void grcState_SetTexture(int group, int stage, void* pTexture);    // @ 0x820F76F8 (was hudFlashBase_76F8_g)  selects a texture

static float s_floorFogHeight = 1.5f;     // @ 0x825C9C8C
static float s_tableFogHeight = 10.0f;    // @ 0x825C8A50

/** The sides of the table: what is behind them is not in its reflection. A point is behind a plane if the sum of
 *  normal * position and distance is negative. @ 0x825CA2E0 */
static const FXLConstant s_tableSides[] = {
    {{0.0f, -1.0f, 0.0f, 0.763f}},
    {{0.0f, 0.0f, -1.0f, 1.3719535f}},
    {{0.0f, 0.0f, 1.0f, 1.3719535f}},
    {{-1.0f, 0.0f, 0.0f, 0.7612055f}},
    {{1.0f, 0.0f, 0.0f, 0.7612055f}},
};
static constexpr float kTableHeight = 0.763f;           // @ 0x8202D9C8
static constexpr float kTwiceTableHeight = 1.52f;       // @ 0x8207A3A8
static constexpr float kBallBrightness = 2.0f;          // @ 0x8202D184
static constexpr int kLightGroup = 2;                   // of the level
static constexpr int kCheatSilhouettes = 5;             // the players are only shapes, see pongCreature
static constexpr int kPlayerCount = 2;

template <class T> static T& Field(void* pObject, size_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(pObject) + offset);
}

static void* GetPlayer(int player) {
    const uint32_t slot = Field<uint32_t>(g_pPlayerMgr, 0x84 + 4 * player);
    return Field<void*>(g_pPlayerMgr, 0x74 + 4 * slot);
}

static bool IsBehind(const FXLConstant& plane, const rage::cmVec4& point) {
    return plane.f[0] * point.x + plane.f[1] * point.y + plane.f[2] * point.z + plane.f[3] * point.w < 0.0f;
}

/** The y axis is turned round. */
static void Mirror(grcLightGroup& lights) {
    for (int i = 0; i < lights.m_count; ++i) {
        lights.m_lights[i].m_direction.f[1] *= -1.0f;
        lights.m_lights[i].m_position.f[1] *= -1.0f;
    }
}

/** Writes all four channels, now and by default. Inlined in the original. */
static void EnableColorWrite() {
    grcState_SetDefault(grcsColorWrite, 15);
    grcSetState(grcsColorWrite, 15);
    grcDevice_SetRenderState(19, 15);
}

/** Draws a part of the level if it is visible. Inlined in the original. */
static void DrawVisiblePiece(const lvlLevel& level, int piece, int bucket) {
    if (level.m_pieceCount > piece && level.m_pPieces[piece] != nullptr &&
        phGuestVCall<34, bool>(level.m_pPieces[piece])) {
        phGuestVCall<0>(&level.m_pPieces[piece]->m_pRenderableVtable, bucket);
    }
}

/** pongReflections::Create @ 0x8213E420 | size: 0x100. The brightness of both pictures is not set. */
void pongReflections::Create() {
    pongReflections* const pReflections = new pongReflections;
    pReflections->m_floorFogHeight = s_floorFogHeight;
    pReflections->m_tableFogHeight = s_tableFogHeight;
    pReflections->m_bIsDrawing = false;
    for (int row = 0; row < 4; ++row) {
        rage::cmVec4& vector = pReflections->m_mirror.m_aRows[row];
        vector.x = row == 0 ? 1.0f : 0.0f;
        vector.y = row == 1 ? 1.0f : 0.0f;
        vector.z = row == 2 ? 1.0f : 0.0f;
    }
    pReflections->m_mirror.m_aRows[3].w = 0.0f;
    pReflections->m_pFloor = nullptr;
    pReflections->m_pTable = nullptr;
    pReflections->m_pDepth = nullptr;
    pReflections->m_pQuarter = nullptr;
    pReflections->m_pSixteenth = nullptr;
    pReflections->m_variant = -1;
    g_animState = pReflections;
}

/** pongReflections::Init @ 0x8213CCA8 | size: 0x240 */
void pongReflections::Init() {
    grcRenderTargetParams params;
    params.m_bFloat = false;
    params.m_multiSample = 4;
    params.m_bHasTexture = false;
    params.m_bHasSurface = true;
    params.m_bHierarchicalZ = true;
    params.m_bPlaceAfter = true;
    params.m_pPrevious = nullptr;
    params.m_format = 0;
    const int width = g_screenWidth / 4;
    const int height = g_screenHeight / 4;
    m_pDepth = g_pGrcTextureFactory->CreateRenderTarget("Reflections zbuffer", grcRenderTarget::kDepthBuffer, width,
                                                        height, 32, &params);
    params.m_bHasTexture = true;
    params.m_bPlaceAfter = true;
    params.m_pPrevious = reinterpret_cast<grcRenderTargetXenon*>(m_pDepth);
    const auto create = [&params](const char* pName, int targetWidth, int targetHeight) {
        return g_pGrcTextureFactory->CreateRenderTarget(pName, grcRenderTarget::kPermanent, targetWidth, targetHeight,
                                                        32, &params);
    };
    m_pFloor = create("Floor Reflection Target", width, height);
    m_pRefraction = create("Refraction Target", width, height);
    m_pTable = create("Table Reflection Target", width, height);
    params.m_multiSample = 1;
    m_pQuarter = create("1/4 Reflection Target", width, height);
    m_pSixteenth = create("1/16 Reflection Target", width / 2, height / 2);
    m_bIsDrawing = false;

    g_textureRegistry.Insert("__refractiontexture", m_pRefraction);
    g_textureRegistry.Insert("__floorreflection", m_pFloor);
    g_textureRegistry.Insert("__tablereflection", m_pTable);
    m_variant = grmRegisterVariant("reflection");
}

/** pongReflections::Draw @ 0x8213CEE8 | size: 0x164 */
void pongReflections::Draw() {
    if (m_tableBlurCount < 0 && m_floorBlurCount < 0) {
        return;
    }
    if (pongGetCurrentLevelIndex() < 0) {
        return;
    }
    if (const pongLevelView* const pLevel = pongGetCurrentLevel()) {
        m_floorBlurCount = pLevel->m_floorBlurCount;
        m_floorFogHeight = pLevel->m_floorFogHeight;
        m_floorBrightness = pLevel->m_floorBrightness;
        m_tableBlurCount = pLevel->m_tableBlurCount;
        m_tableFogHeight = pLevel->m_tableFogHeight;
        m_tableBrightness = pLevel->m_tableBrightness;
    }
    pongDrawBucket_SetDefaultStates(-1);
    pongCameraMgr_UseViewport(g_pCameraMgr);
    // A blurred reflection is drawn on the refraction target first.
    DrawReflection(m_floorBlurCount > 0 ? m_pRefraction : m_pFloor, m_pFloor, m_floorBlurCount, m_floorBrightness,
                   true);
    DrawReflection(m_pTable, m_pTable, m_tableBlurCount, m_tableBrightness, false);
    grcState_SetTexture(0, 0, g_pNoneTexture);
    g_groundFog.f[0] = 1000.0f;
    g_groundFog.f[1] = -1000.0f;
    pongGetGraphicsManager()->UpdateGroundFog();
}

/** Draws a texture on the whole target. The size of both is asked for in this order. Inlined in the original. */
static void CopyTexture(const grcRenderTarget& target, const grcRenderTarget& source, uint32_t color) {
    const int sourceHeight = source.GetHeight();
    const int sourceWidth = source.GetWidth();
    const int height = target.GetHeight();
    const int width = target.GetWidth();
    grcBlit(0, 0, width, height, 0.0f, 0, 0, sourceWidth, sourceHeight, {color});
}

/** pongReflections::DrawReflection @ 0x8213D050 | size: 0x1058 */
void pongReflections::DrawReflection(grcRenderTarget* pTarget, grcRenderTarget* pResult, int blurCount,
                                     float brightness, bool isFloor) {
    if (blurCount < 0) {
        return;
    }
    grcLightGroup lights;
    g_groundFog.f[0] = isFloor ? m_floorFogHeight : m_tableFogHeight;
    g_groundFog.f[1] = isFloor ? 0.0f : kTableHeight;
    pongGetGraphicsManager()->UpdateGroundFog();

    const int32_t levelIndex = pongGetCurrentLevelIndex();
    if (levelIndex > -1) {
        if (const auto* const pLevel =
                static_cast<const pongLevelView*>(xmlNodeStruct_GetChild(g_pLevelDataManager, levelIndex))) {
            lights = pLevel->GetLights(kLightGroup);
            Mirror(lights);
        }
    }

    pongDrawBucket_SetDefaultStates(-1);
    g_pGrcTextureFactory->LockRenderTarget(0, pTarget, m_pDepth, 0, true);
    if (isFloor) {
        grcClear(true, 0, true, 1.0f, 0);
    }

    // The level is not lit again: it only has ambient light.
    grcLightGroup levelLights;
    EntryBlock_Reset(&levelLights, -1);
    levelLights.m_ambient = {{1.0f, 1.0f, 1.0f, 1.0f}};
    grcState_SetLightingGroup(levelLights);
    g_grmForcedVariant = m_variant;

    if (isFloor) {
        const auto* const pLevelMgr = static_cast<const lvlLevelMgr*>(g_pLevelMgr);
        const lvlLevel* const pLevel = Field<bool>(g_pShell, 0x240) ? pLevelMgr->m_pFrontEndLevel : pLevelMgr->m_pLevel;
        if (pLevel != nullptr && pLevel->m_pieceCount > lvlLevel::PIECE_11) {
            if (lvlLevelPiece* const pPiece = pLevel->m_pPieces[lvlLevel::PIECE_11]) {
                for (int bucket = 0; bucket < 4; ++bucket) {
                    pongDrawBucket_SetDefaultStates(bucket);
                    EnableColorWrite();
                    phGuestVCall<0>(&pPiece->m_pRenderableVtable, bucket);
                }
            }
        }
        pongDrawBucket_SetDefaultStates(0);
        EnableColorWrite();
        // As in the original, the level must exist from here on.
        DrawVisiblePiece(*pLevel, lvlLevel::PIECE_9, 0);
        DrawVisiblePiece(*pLevel, lvlLevel::LAST_DRAWN_PIECE, 0);
        DrawVisiblePiece(*pLevel, lvlLevel::PIECE_9, 18);
        DrawVisiblePiece(*pLevel, lvlLevel::LAST_DRAWN_PIECE, 18);
    }

    for (int row = 0; row < 3; ++row) {
        rage::cmVec4& axis = m_mirror.m_aRows[row];
        axis.x = row == 0 ? 1.0f : 0.0f;
        axis.y = row == 1 ? -1.0f : -0.0f;
        axis.z = row == 2 ? 1.0f : 0.0f;
    }
    m_mirror.m_aRows[3] = {0.0f, isFloor ? 0.0f : kTwiceTableHeight, 0.0f, 0.0f};

    pongDrawBucket_SetDefaultStates(-1);
    const auto& identity = *reinterpret_cast<const rage::cmMatrix34*>(g_identityMatrix);
    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(identity, identity);

    rage::cmVec4 cameraPosition = pongCameraMgr_GetViewport(g_pCameraMgr)->m_camera.m_aRows[3];
    cameraPosition.w = 1.0f;
    if (!isFloor) {
        int planeCount = 0;
        uint32_t planes = 0;
        for (const FXLConstant& plane : s_tableSides) {
            if (IsBehind(plane, cameraPosition)) {
                grcDevice_SetClipPlane(planeCount++, plane);
                planes = planes << 1 | 1;
            }
        }
        grcDevice_SetClipPlaneEnable(planes);
    }

    m_bIsDrawing = true;
    uint8_t lod = 0;
    pongShadowMap* const pShadowMap = static_cast<pongShadowMap*>(g_pShadowMap);
    if (!lbl_825C5EC8[kCheatSilhouettes].m_bEntered) {
        for (int i = 0; i < kPlayerCount; ++i) {
            void* pPlayer = GetPlayer(i);
            if (pPlayer == nullptr || !pShadowMap->m_bCastsShadow[i][g_phFrameCounter]) {
                continue;
            }
            rage::cmMatrix34 matrix = *Field<const rage::cmMatrix34*>(g_pGameData, 0x44 + 4 * i);
            pongCreature* const pCreature = Field<pongCreature*>(pPlayer, 0x1C4);
            Matrix_PostMultiply(&matrix, &m_mirror);
            if (!isFloor) {
                // A player behind the far end of the table is not in the reflection if the camera is there too.
                rage::cmVec4 position = matrix.m_aRows[3];
                position.w = 1.0f;
                if (IsBehind(s_tableSides[1], cameraPosition) && IsBehind(s_tableSides[1], position)) {
                    continue;
                }
            }
            const rmcDrawableBase* const pDrawable = pCreature->m_type->m_drawable;
            if (pDrawable->IsVisible(matrix, *pongCameraMgr_GetViewport(g_pCameraMgr), lod, nullptr) == 0) {
                continue;
            }
            grcLightGroup playerLights;
            playerLights = pongPlayer_GetLights(static_cast<pongPlayer*>(GetPlayer(i)));
            Mirror(playerLights);
            grcState_SetLightingGroup(playerLights);
            auto* const pRenderable = reinterpret_cast<pongRenderable*>(&pCreature->m_update);
            pRenderable->Draw(0);
            pRenderable->Draw(4);
            pRenderable->Draw(5);
            grcState_SetLightingGroup(lights);
            Field<pongRenderable*>(GetPlayer(i), 0x30)->Draw(4);    // the paddle
        }
    }
    grcState_SetLightingGroup(lights);

    // The level behind the menus has no ball.
    const auto isFrontEndLevel = [levelIndex] { return levelIndex == Field<int32_t>(g_pLevelDataManager, 0x20); };
    if (!isFrontEndLevel()) {
        lights.m_lights[0].m_intensity *= kBallBrightness;
        for (int i = 0; i < 3; ++i) {
            lights.m_ambient.f[i] *= kBallBrightness;
        }
        grcState_SetLightingGroup(lights);
        void* const pBall = pongGetGraphicsManager()->m_pShadowMap->m_pBall;
        if (pBall != nullptr && pShadowMap->m_bCastsShadow[kPlayerCount][g_phFrameCounter]) {
            reinterpret_cast<pongRenderable*>(&Field<uint8_t>(pBall, 0x60))->Draw(0);
        }
    }
    g_grmForcedVariant = -1;
    if (isFloor) {
        if (!isFrontEndLevel()) {
            pongDrawBucket_SetDefaultStates(1);
            pongCameraMgr_UseViewport(g_pCameraMgr);
            g_pLightGlowMgr->Draw(true);
        }
    } else {
        grcDevice_SetClipPlaneEnable(0);
    }

    static grcResolveFlags s_resolveFlags = {false, false, 0, 1.0f, 0};    // @ 0x82732EF4
    s_resolveFlags.m_bClearColor = true;
    s_resolveFlags.m_bClearDepth = false;
    s_resolveFlags.m_color = 0;
    g_pGrcTextureFactory->UnlockRenderTarget(0, &s_resolveFlags);
    m_bIsDrawing = false;
    pongCameraMgr_UseViewport(g_pCameraMgr);
    pongDrawBucket_SetDefaultStates(-1);
    if (blurCount == 0) {
        return;
    }

    grcSetState(grcsCullMode, 0);
    grcSetState(grcsDepthTest, 0);
    grcSetState(grcsAlphaTest, 0);
    grcState_SetDefault(grcsAlphaBlend, 0);
    grcSetState(grcsColorWrite, 15);
    grcSetTexture(pTarget);
    grcRenderTarget* pBlurred = m_pQuarter;
    g_pGrcTextureFactory->LockRenderTarget(0, pBlurred, nullptr, 0, true);
    CopyTexture(*pBlurred, *pTarget, 0xFFFFFFFF);
    g_pGrcTextureFactory->UnlockRenderTarget(0, &s_resolveFlags);

    pongPostEffects* const pEffects = static_cast<pongPostEffects*>(g_renderContext);
    if (blurCount > 1) {
        pBlurred = m_pSixteenth;
        g_pGrcTextureFactory->LockRenderTarget(0, pBlurred, nullptr, 0, true);
        pEffects->DrawTexture(nullptr, m_pQuarter, pEffects->m_gaussianBlur, pEffects->m_renderMapLinearVar);
        g_pGrcTextureFactory->UnlockRenderTarget(0, &s_resolveFlags);
    }
    g_pGrcTextureFactory->LockRenderTarget(0, pBlurred, nullptr, 0, true);
    pEffects->DrawTexture(nullptr, pBlurred, pEffects->m_gaussianBlur, pEffects->m_renderMapLinearVar);
    g_pGrcTextureFactory->UnlockRenderTarget(0, &s_resolveFlags);

    grcSetState(grcsDepthTest, 0);
    grcSetState(grcsAlphaTest, 0);
    grcSetState(grcsAlphaBlend, 0);
    grcSetTexture(pBlurred);
    g_pGrcTextureFactory->LockRenderTarget(0, pResult, nullptr, 0, true);
    const uint32_t gray = static_cast<uint32_t>(static_cast<int32_t>(brightness * 255.0f)) & 0xFF;
    CopyTexture(*pResult, *pBlurred, 0xFF000000 | gray << 16 | gray << 8 | gray);
    g_pGrcTextureFactory->UnlockRenderTarget(0, &s_resolveFlags);
}
