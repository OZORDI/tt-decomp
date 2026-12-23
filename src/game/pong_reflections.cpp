/**
 * pong_reflections.cpp — Reflections of the players in the floor and in the table
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/pong_reflections.hpp"

#include "game/pong_draw_bucket.hpp"
#include "game/pong_graphics_manager.hpp"
#include "game/pong_level_view.hpp"
#include "graphics/grc_device.hpp"
#include "graphics/grc_texture.hpp"
#include "rage/grmodel/grm_shader.hpp"

extern "C" void grcState_SetTexture(int group, int stage, void* pTexture);    // @ 0x820F76F8 (was hudFlashBase_76F8_g)  selects a texture

static float s_floorFogHeight = 1.5f;     // @ 0x825C9C8C
static float s_tableFogHeight = 10.0f;    // @ 0x825C8A50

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
