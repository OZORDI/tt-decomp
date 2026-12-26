/**
 * pong_reflections.hpp — Reflections of the players in the floor and in the table
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/misc/rage_cm_types.hpp"

namespace rage {
class grcRenderTarget;
}
using rage::grcRenderTarget;

struct pongReflections {
    /** Creates g_animState. @ 0x8213E420 */
    static void Create();
    /** Creates the surfaces, which have a quarter of the size of the screen. @ 0x8213CCA8 */
    void Init();
    /** Draws both reflections with the settings of the level. @ 0x8213CEE8 */
    void Draw();

    int32_t          m_tableBlurCount = 2; // +0x00  negative = not drawn, 0 = not blurred
    int32_t          m_floorBlurCount = 2; // +0x04
    float            m_floorFogHeight;     // +0x08  first value of the ground fog
    float            m_tableFogHeight;     // +0x0C
    float            m_floorBrightness;    // +0x10  of the blurred picture
    float            m_tableBrightness;    // +0x14
    bool             m_bIsDrawing;         // +0x18
    rage::Matrix34 m_mirror;             // +0x20
    grcRenderTarget* m_pRefraction;        // +0x60  texture "__refractiontexture"
    grcRenderTarget* m_pFloor;             // +0x64  "__floorreflection"
    grcRenderTarget* m_pTable;             // +0x68  "__tablereflection"
    grcRenderTarget* m_pDepth;             // +0x6C
    grcRenderTarget* m_pQuarter;           // +0x70
    grcRenderTarget* m_pSixteenth;         // +0x74
    int32_t          m_variant;            // +0x78  techniques "reflection"

private:
    /**
     * Draws the mirrored scene on pTarget and gives pResult the blurred picture.
     * @ 0x8213D050 | size: 0x1058
     */
    void DrawReflection(grcRenderTarget* pTarget, grcRenderTarget* pResult, int blurCount, float brightness,
                        bool isFloor);
};

extern pongReflections* g_animState;  // @ 0x826063C4  the pongReflections
