/**
 * pong_graphics_manager.hpp — Owner of the objects that draw the match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/camera/camera_viewport.hpp"
#include "game/camera/pong_camera.hpp"
#include "graphics/draw_frames.h"
#include "graphics/fxl_effect.hpp"
#include "rage/at_array.hpp"

namespace rage {
class grcRenderTarget;
class grmModel;
class grmShader;
class grmShaderGroup;
}
using rage::grcRenderTarget;
using rage::grmModel;
using rage::grmShader;
using rage::grmShaderGroup;
struct pongDrawBucketManager;
class pongGammaControl;
class pongShadowMap;
namespace rage {
class rmcDrawable;
}
using rage::rmcDrawable;

struct pongGraphicsManager {
    /** Creates everything that draws the match. The shadow map and the light shafts must exist. @ 0x8213E520 */
    pongGraphicsManager();
    /** @ 0x8213E928 */
    ~pongGraphicsManager();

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

    uint32_t               m_reservedAtStart;      // +0x00  purpose unknown
    pongDrawBucketManager* m_pDrawBuckets;         // +0x04
    pongShadowMap*         m_pShadowMap;           // +0x08
    pongGammaControl*      m_pGammaControl;        // +0x0C
    int32_t                m_pixelRegisters;       // +0x10
    FXLHANDLE              m_globalShaderTimeVar;        // +0x14  "globalShaderTime"
    FXLHANDLE              m_groundFogVar;         // +0x18
};

extern "C" int32_t g_defaultPixelRegisters;    // @ 0x825C9340  options -pixelregs and -cpuskin change it
/** Techniques of the shaders, see grmRegisterVariant. */
extern int32_t g_projectedLightVariant;     // @ 0x825C2EAC  "projLightPtx"
extern int32_t g_finsVariant;               // @ 0x825C9D30  "finsPass2"
extern int32_t g_lastShellVariant;          // @ 0x825C9D34  "shellsFinalLayer"
extern int32_t g_longHairDepthVariant;      // @ 0x825C9D38
extern int32_t g_longHairColorVariant;      // @ 0x825C9D3C
extern int32_t g_silhouetteVariant;         // @ 0x825C9D70
extern int32_t g_depthVariant;              // @ 0x825C9D74  "zprepass"
extern int32_t g_refractingSpriteVariant;   // @ 0x825C2E6C  "refract_sprite"

/** Picture of the screen that a level with refraction reads. */
struct pongRefraction {
    grcRenderTarget* m_pTarget;    // +0x00  the texture "refraction_tex"
};
extern pongRefraction* g_pRefraction;       // @ 0x82606690

extern void* g_phShadowState;                  // @ 0x826063C8  the pongGraphicsManager

extern "C" FXLConstant g_groundFog;            // @ 0x82606700

extern void* g_pHudOverlay;                   // @ 0x825EBAA0  the current cameraViewport
extern void* g_pCameraMgr;                    // @ 0x8260641C
void grcViewport_Apply();                     // @ 0x82152E30

/** Viewport of the camera for the frame that is being drawn. */
inline cameraViewport* pongCameraMgr_GetViewport(void* pCameraManager) {
    return &static_cast<pongCameraMgr*>(pCameraManager)->m_pFrameViewports[g_phFrameCounter];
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
