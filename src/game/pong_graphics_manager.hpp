/**
 * pong_graphics_manager.hpp — Owner of the objects that draw the match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/camera/camera_viewport.hpp"
#include "graphics/fxl_effect.hpp"
#include "rage/at_array.hpp"

class grmModel;
class grmShader;
class grmShaderGroup;
struct pongDrawBucketManager;
class pongGammaControl;
class pongShadowMap;
class rmcDrawable;

struct pongGraphicsManager {
    /** Shares the registers of the shader processor: count for pixels, the others for vertices. 0 or 64 = the
     *  setting of the device; negative = g_defaultPixelRegisters. @ 0x8213EB68 */
    void SetPixelRegisters(int count);
    /** Gives g_groundFog to the shaders, with a strength that depends on the level. @ 0x8213EBC8 */
    void UpdateGroundFog() const;
    /** Draws all parts of a drawable with g_pGrmOverrideShader. @ 0x8213F010 */
    void DrawWithOverrideShader(rmcDrawable& drawable, const rage::cmMatrix34& matrix, bool usesThirdLod);
    /** Draws the parts of a skinned object whose own shaders are in one of the buckets, but with another shader: first
     *  the models that one bone moves, then the skinned ones. @ 0x8213EC70 */
    static void DrawModels(const atArray<grmModel*>& models, grmShader& shader, const grmShaderGroup& group,
                           const rage::cmMatrix34* pMatrices, uint32_t bucketMask);

    uint32_t               m_unk00;                // +0x00
    pongDrawBucketManager* m_pDrawBuckets;         // +0x04
    pongShadowMap*         m_pShadowMap;           // +0x08
    pongGammaControl*      m_pGammaControl;        // +0x0C
    int32_t                m_pixelRegisters;       // +0x10
    FXLHANDLE              m_shaderTimeVar;        // +0x14  "globalShaderTime"
    FXLHANDLE              m_groundFogVar;         // +0x18
};

extern "C" int32_t g_defaultPixelRegisters;    // @ 0x825C9340  options -pixelregs and -cpuskin change it
extern void* g_phShadowState;                  // @ 0x826063C8  the pongGraphicsManager

extern "C" FXLConstant g_groundFog;            // @ 0x82606700

extern "C" uint32_t g_phFrameCounter;         // @ 0x825C4898  the frame that is being drawn
extern void* g_pHudOverlay;                   // @ 0x825EBAA0  the current cameraViewport
extern void* g_pCameraMgr;                    // @ 0x8260641C
void grcViewport_Apply();                     // @ 0x82152E30

/** Viewport of the camera for the frame that is being drawn. */
inline cameraViewport* pongCameraMgr_GetViewport(void* pCameraManager) {
    cameraViewport* const pViewports =
        *reinterpret_cast<cameraViewport**>(static_cast<uint8_t*>(pCameraManager) + 0x18);
    return &pViewports[g_phFrameCounter];
}

/** Makes it the current one. Some callers have a call of 0x82166310 for this, in others it is inlined. */
inline void pongCameraMgr_UseViewport(void* pCameraManager) {
    g_pHudOverlay = pongCameraMgr_GetViewport(pCameraManager);
    if (g_pHudOverlay != nullptr) {
        grcViewport_Apply();
    }
}

inline pongGraphicsManager* pongGetGraphicsManager() {
    return static_cast<pongGraphicsManager*>(g_phShadowState);
}
