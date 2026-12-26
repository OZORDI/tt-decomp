/**
 * pong_motion_blur.hpp — Motion blur of the players, their paddles and the ball
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/camera/camera_viewport.hpp"
#include "graphics/grc_texture.hpp"
#include "rage/grmodel/grm_shader.hpp"

namespace rage {
class rmcDrawable;
}
using rage::rmcDrawable;

/**
 * Draws what moves once more, stretched from where it was in the last frame to where it is now. The shader reads the
 * finished picture along the movement.
 */
class pongMotionBlur {
public:
    static constexpr int kFrameCount = 2;
    static constexpr int kMaxObjects = 16;
    static constexpr int kMaxCharacters = 4;
    static constexpr int kMaxBones = 384;

    /** Creates g_pMotionBlur. @ 0x820FD6F8 */
    static void Create();

    /** Inlined in the destructor of pongGraphicsManager. */
    ~pongMotionBlur();

    /** @ 0x820FD1A8 */
    void Init();

    /** Adds an object for this frame. @ 0x820FD7F8 */
    void AddObject(rmcDrawable* pDrawable, const rage::Matrix34& matrix, const rage::Matrix34& previousMatrix);
    /** Adds a skinned object. pMatrices must stay valid until it is drawn. @ 0x820FD938 */
    void AddCharacter(rmcDrawable* pDrawable, const rage::Matrix34* pMatrices,
                      const rage::Matrix34* pPreviousMatrices, int count);

    /** Before the buckets of what moves. @ 0x820FDA50 */
    void Begin();
    /** After them. @ 0x820FDCA8 */
    void End();

    /** Gives the shaders a world matrix for the last frame. With isPrevious the camera is that of the last frame too.
     *  @ 0x820FD3B8 */
    void SetPreviousWorldMatrix(const rage::Matrix34& matrix, bool isPrevious);

    grcRenderTarget*  m_pFrameCopy;                          // +0x00000
    grcRenderTarget*  m_pDepthCopy;                          // +0x00004
    grcRenderTarget*  m_pReservedTarget;                     // +0x00008  always null
    uint32_t          m_reservedAfterTargets;                // +0x0000C  purpose unknown
    cameraMatrix44    m_previousViewProjection;              // +0x00010
    cameraMatrix44    m_previousView;                        // +0x00050
    bool              m_bEnabled;                            // +0x00090  no option -nomotionblur
    bool              m_isCut[kFrameCount];                  // +0x00091  nothing moves in this frame
    bool              m_isCutNext[kFrameCount];              // +0x00093  the same for the frame after it
    int32_t           m_objectCount;                         // +0x00098
    rmcDrawable*      m_pObjects[kMaxObjects];               // +0x0009C
    uint32_t          m_reservedAfterObjects;                // +0x000DC  purpose unknown
    rage::Matrix34  m_objectMatrices[kMaxObjects];         // +0x000E0
    rage::Matrix34  m_previousObjectMatrices[kMaxObjects]; // +0x004E0
    float             m_objectScales[kMaxObjects];           // +0x008E0  first of the "mbVariables"
    bool              m_reservedObjectFlags[kMaxObjects];    // +0x00920  false
    float             m_objectStrengths[kMaxObjects];        // +0x00930  second of the "mbVariables"
    int32_t           m_characterCount;                      // +0x00970
    rmcDrawable*      m_pCharacters[kMaxCharacters];         // +0x00974
    uint32_t          m_paddingAfterCharacters[3];           // +0x00984
    rage::Matrix34  m_previousBones[kMaxCharacters][kMaxBones];  // +0x00990
    const rage::Matrix34* m_pBones[kMaxCharacters];        // +0x18990
    float             m_characterScales[kMaxCharacters];     // +0x189A0
    grmShader*        m_pShader;                             // +0x189B0  "pong_motionblur"
    uint32_t          m_reservedAfterShader;                 // +0x189B4  purpose unknown
    int32_t           m_testMaskVariant;                     // +0x189B8  see grmRegisterVariant
    int32_t           m_netVariant;                          // +0x189BC
    bool              m_bActive;                             // +0x189C0
    bool              m_bDrawsBall;                          // +0x189C1  here instead of in a bucket
    int32_t           m_prevModelViewVar;                        // +0x189C4  negative = not there; the same for the others
    int32_t           m_prevModelViewProjVar;              // +0x189C8
    int32_t           m_prevFrameSkelMatricesVar;                         // +0x189CC  not used
    int32_t           m_screenSizeVar;                       // +0x189D0
    int32_t           m_mbVariablesVar;                        // +0x189D4
    int32_t           m_blurScaleVar;                        // +0x189D8
    int32_t           m_frameBufferTexVar;                            // +0x189DC

private:
    pongMotionBlur();

    bool IsCut() const;
    void KeepCamera();
    /** @ 0x820FD578 */
    void SetVariables(float scale, float strength) const;
    /** @ 0x820FD610 */
    void SetScreenSize() const;
    /** Draws the objects and forgets them. @ 0x820FDFC0 */
    void DrawObjects();
    void DrawObject(int index);
    /** Draws the parts whose shaders are in the buckets, one bit for each. */
    template <uint32_t kBuckets>
    void DrawCharacter(int index);
    void DrawMovingObjects();
    void DrawMovingCloth(int index);
    /** @ 0x820FE4C0 */
    void DrawNet(bool usesNetVariant) const;
    /** @ 0x820FE580 */
    static void DrawBall(bool isDepthOnly);
    /** The trail and the shadow of the ball or similar. @ 0x820FE688 */
    static void DrawBallEffects();
};

extern pongMotionBlur* g_pMotionBlur;    // @ 0x8260637C
