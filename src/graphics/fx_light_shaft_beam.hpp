/**
 * fx_light_shaft_beam.hpp — A shaft of light in the air
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The light shines through a picture (the "cookie") like the lamp of a slide
 * projector. What shows it is a model of parallel planes that is turned to the
 * camera and cut off at the six sides of the beam.
 */
#pragma once

#include <cstdint>

#include "game/camera/camera_viewport.hpp"
#include "rage/misc/rage_cm_types.hpp"

class fxLightShaftTune;
namespace rage {
class grcTexture;
class rmcDrawable;
}
using rage::grcTexture;
using rage::rmcDrawable;

/** What a lamp sees, like a camera. The name of the class is not known. */
struct fxLightProjection {
    /** width and height are the tangents of half the angles, or half the size of a parallel beam.
     *  @ 0x8237A510 */
    void Set(const rage::cmVec4& position, const rage::cmVec4& target, const rage::cmVec4& up, float width,
             float height, float nearClip, float farClip, bool isOrtho);

    rage::cmVec4   m_position;          // +0x00
    rage::cmVec4   m_target;            // +0x10
    rage::cmVec4   m_up;                // +0x20  not used: up is always the z axis
    float          m_fieldOfView;       // +0x30  vertical, radians
    float          m_reservedAfterFieldOfView[15];  // +0x34  not used, purpose unknown
    cameraMatrix44 m_lightToWorld;      // +0x70
    cameraMatrix44 m_projection;        // +0xB0
};

/** fxLightShaft — vtable 0x8206A60C, 0x350 bytes */
class fxLightShaft {
public:
    fxLightShaft();                     //     @ 0x8237A768
    fxLightShaft(const fxLightShaft&) = delete;
    fxLightShaft& operator=(const fxLightShaft&) = delete;
    virtual ~fxLightShaft();            // [0] @ 0x8237A418, body @ 0x8237ACD0

    void Draw();                        //     @ 0x8237BE78

    enum { kCornerCount = 4, kSideCount = 6 };

    uint32_t          m_reservedAtStart[3]; // +0x004  not used, purpose unknown
    rmcDrawable*      m_pPlanes;            // +0x010  "props/light_shaft"
    rmcDrawable*      m_pSinglePlane;       // +0x014  "props/light_shaft_single"
    fxLightProjection m_projection;         // +0x020
    float             m_reservedAfterProjection[4];  // +0x110  not used, purpose unknown
    float             m_reservedBeforeWorld[4];  // +0x120  0.75, 0.75, 1, 0.3; not read, purpose unknown
    rage::cmMatrix34  m_world;              // +0x130  of the lamp; it shines along the third axis
    rage::cmVec4      m_boundsMin;          // +0x170  of the beam, in the space of the camera
    rage::cmVec4      m_boundsMax;          // +0x180
    rage::cmVec4      m_sides[kSideCount];  // +0x190  planes: normal and distance
    float             m_reservedAfterSides[24];  // +0x1F0  not used, purpose unknown
    rage::cmVec4      m_corners[2][kCornerCount];   // +0x250  the ends of the beam: at the lamp and far away
    rage::cmVec4*     m_pNearCorners;       // +0x2D0  m_corners[0]
    rage::cmVec4*     m_pFarCorners;        // +0x2D4  m_corners[1]
    rage::cmVec4      m_center;             // +0x2E0
    rage::cmMatrix34  m_camera;             // +0x2F0
    bool              m_isVisible;          // +0x330
    bool              m_isCameraFrozen;     // +0x331
    bool              m_drawsEdges;         // +0x332
    bool              m_isClipped;          // +0x333  only what is in the beam is drawn
    bool              m_isMono;             // +0x334  one colour channel after the other, each a bit further away
    bool              m_reservedFlag;       // +0x335  only set to true, purpose unknown
    fxLightShaftTune* m_pTune;              // +0x338  of the level, see fxLightShaftMgr::SetLevel
    grcTexture*       m_pDustSpeck;         // +0x33C  "fx/tex/fx_dustspeck"
    grcTexture*       m_pCookies[2];        // +0x340  "fx/tex/fx_dot", "fx/tex/fx_square"
    grcTexture*       m_pNoise;             // +0x348  "fx/tex/fx_noiseoctaves"

private:
    void SetClipPlanes();                   // @ 0x8237AD68
    void UpdateCorners();                   // @ 0x8237AEC0
    /** For testing. @ 0x8237B220 */
    void DrawEdges() const;
    void UpdateBounds();                    // @ 0x8237B438
    /** Tells the shader where the light is, for a plane of the model. @ 0x8237B7E0 */
    void SetMatrices(const rage::cmMatrix34& plane);
};
