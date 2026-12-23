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

void hudFlashBase_76F8_g(int group, int stage, void* pTexture);    // @ 0x820F76F8  selects a texture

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
    hudFlashBase_76F8_g(0, 0, g_pNoneTexture);
    g_groundFog.f[0] = 1000.0f;
    g_groundFog.f[1] = -1000.0f;
    pongGetGraphicsManager()->UpdateGroundFog();
}
