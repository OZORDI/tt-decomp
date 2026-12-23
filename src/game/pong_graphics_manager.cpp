/**
 * pong_graphics_manager.cpp — Owner of the objects that draw the match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/pong_graphics_manager.hpp"

#include "graphics/d3d_device.hpp"
#include "graphics/grc_effect.hpp"

extern void* g_pLevelDataManager;          // @ 0x8271A310
float game_C418_1(void* pLevelManager);    // @ 0x821DC418

int32_t g_defaultPixelRegisters = 80;    // @ 0x825C9340
FXLConstant g_groundFog;                 // @ 0x82606700

/** pongGraphicsManager::SetPixelRegisters @ 0x8213EB68 | size: 0x5C */
void pongGraphicsManager::SetPixelRegisters(int count) {
    static constexpr int kTotal = 128;
    if (count < 0) {
        count = g_defaultPixelRegisters;
    }
    if (count == kTotal / 2) {
        count = 0;
    }
    if (count == m_pixelRegisters) {
        return;
    }
    m_pixelRegisters = count;
    D3DDevice_SetShaderGPRAllocation(g_pD3DDevice, 0, count != 0 ? kTotal - count : 0, count);
}

/** pongGraphicsManager::UpdateGroundFog @ 0x8213EBC8 | size: 0xA4 */
void pongGraphicsManager::UpdateGroundFog() const {
    if (m_groundFogVar != 0) {
        g_groundFog.f[2] = game_C418_1(g_pLevelDataManager);
        grcEffect::SetGlobalVar(m_groundFogVar, g_groundFog);
    }
}
