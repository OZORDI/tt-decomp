/**
 * pong_post_effects.hpp — From the picture of the court to the one on the screen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The court is drawn on a surface of its own (Begin, End). Draw then adds bloom and depth of field and
 * puts the result on the screen. What stays on the screen afterwards is drawn directly on it.
 */
#pragma once

#include <cstdint>

#include "graphics/fxl_effect.hpp"
#include "graphics/grc_effect.hpp"
#include "graphics/grc_texture.hpp"
#include "rage/data/dat_base.hpp"

namespace rage {
class grmShader;
class grmShaderGroup;
}
using rage::grmShader;
using rage::grmShaderGroup;

/** [vtable @ 0x820342F0] */
class pongPostEffects : public rage::datBase {
public:
    /** What Draw does. */
    enum Mode : int32_t {
        kColorOnly = 0,        // only the colour filters
        kDepthOfField = 1,
        kDepthOfFieldAndBloom = 2,
        kToneMap = 3,          // the modes from here on do not come with depth of field, except kToneMapDof
        kToneMapDof = 4,
        kToneMapSepia = 5,
        kToneMapRadialBlur = 6,
        kToneMapAntiAlias = 7,
    };

    pongPostEffects();              // @ 0x8213F160
    ~pongPostEffects() override;    // [0] @ 0x82143C68

    /** Loads the effect and creates the surfaces. @ 0x8213F5F0 */
    void Init();

    /** Starts drawing on m_pCourt, with multisampling. isDirect: without it, on m_pCourtNoResolve unless usesCourt.
     *  @ 0x82141E88 */
    void Begin(bool isCleared, bool isDirect, bool usesCourt);
    /** Goes back to the screen, and sets the states for Draw. @ 0x821425A8 */
    void End();
    /** Draws the finished picture. @ 0x82142958 */
    void Draw();
    /** The states for what is drawn on the finished picture. @ 0x82143900 */
    static void SetOverlayStates();

    /** Blends the court into pTarget, sharp or blurred depending on the distance (see m_depthOfField; the
     *  second and the third value are given to the effect as they are). pPicture is what pTarget starts with; null =
     *  what is there. @ 0x82141470 */
    void DrawOnTarget(grcRenderTarget* pTarget, float focus, float dof1, float dof2, float dof3, grcTexture* pPicture);
    /** Copies the surface of the court to its texture. @ 0x82142118 */
    void EndCourt();
    /** Draws these on the current surface: colours, depth values or both. @ 0x82141C80 */
    void Restore(grcTexture* pColor, grcTexture* pDepth);

    /**
     * Draws a texture on the whole target; null = the screen. textureVar 0 = m_renderMapVar. depth is the
     * z coordinate. With usesSourceSize the rectangle has the size of the texture instead of the target.
     * inStrips draws eight rectangles side by side. @ 0x82142278
     */
    void DrawTexture(grcRenderTarget* pTarget, grcTexture* pSource, FXLHANDLE technique, FXLHANDLE textureVar = 0,
                     bool usesSourceSize = false, const uint32_t* pColor = nullptr,
                     grcRenderTarget* pDepthTarget = nullptr, float depth = 1.0f, bool isCentered = false,
                     grcRenderTarget* pSecondTarget = nullptr, bool inStrips = false);

    /** Draws the kept picture on the whole screen, with this colour. @ 0x821403C0 */
    void DrawKeptFrame(const uint32_t& color);
    /**
     * Draws the kept picture as a rectangle. offset is the distance of the centres, the unit of both is the
     * screen. With isLive the kept picture fills the screen and the rectangle shows what was there. The game
     * wants to turn the rectangle, but the rotation is not used. @ 0x82140420
     */
    void DrawMovingFrame(const float (&offset)[2], const float (&size)[2], float rotation, bool isLive,
                         const uint32_t& color);
    /**
     * Draws the kept picture on the whole screen, or these textures, the second one over the first. blur 0 =
     * sharp, 1 = blurred. @ 0x82140F08
     */
    void DrawBlurred(int unused, float blur, float secondAlpha, grcTexture* pFirst, grcTexture* pSecond);

    int32_t          m_width;                     // +0x004  of the surface of the court
    int32_t          m_height;                    // +0x008
    grcRenderTarget* m_pCourt;                    // +0x00C  "FullScreenCopy"
    grcRenderTarget* m_pCourtNoResolve;           // +0x010  "FullScreenCopy NR", size of the screen
    grcRenderTarget* m_pReservedAfterCourt;       // +0x014  never created
    grcRenderTarget* m_pReservedBeforeDrawingCourt;  // +0x018  never created
    bool             m_bIsDrawingCourt;           // +0x01C  between Begin and End
    grcRenderTarget* m_pExposed;                  // +0x020
    grcRenderTarget* m_pHalf;                     // +0x024
    grcRenderTarget* m_pHalf2;                    // +0x028
    grcRenderTarget* m_pQuarter;                  // +0x02C
    grcRenderTarget* m_pSixteenth;                // +0x030
    grcRenderTarget* m_pLuminance64;              // +0x034
    grcRenderTarget* m_pLuminance16;              // +0x038
    grcRenderTarget* m_pLuminance4;               // +0x03C
    grcRenderTarget* m_pLuminance1;               // +0x040
    grcRenderTarget* m_pAdaptedLuminance;         // +0x044
    grcRenderTarget* m_pReservedAfterLuminance;   // +0x048  never created
    grcRenderTarget* m_pBrightPass;               // +0x04C
    grcRenderTarget* m_pScratch;                  // +0x050
    grcRenderTarget* m_pGauss;                    // +0x054
    grcRenderTarget* m_pCourtDepth;               // +0x058
    grcRenderTarget* m_pCourtNoResolveDepth;      // +0x05C
    uint32_t         m_reservedAfterDepths;       // +0x060  not initialised
    grcRenderTarget* m_pSource;                   // +0x064  what Draw works on
    bool             m_bKeepsFrame[2];            // +0x068  for each frame: copy the picture to m_pKeptFrame
    grcRenderTarget* m_pKeptFrame;                // +0x06C  "crossfade screenshot"
    grmShaderGroup*  m_pShaderGroup;              // +0x070  not used
    grmShader*       m_pShader;                   // +0x074  "pong_postfx"

    // Textures of the effect.
    FXLHANDLE m_fullResMapVar;                    // +0x078
    FXLHANDLE m_renderMapVar;                     // +0x07C
    FXLHANDLE m_renderMapLinearVar;               // +0x080
    FXLHANDLE m_depthMapVar;                      // +0x084
    FXLHANDLE m_toneMapVar;                       // +0x088
    FXLHANDLE m_adaptedLuminanceMapVar;           // +0x08C

    // Settings, most of them from the level.
    float       m_exposure;                       // +0x090
    float       m_brightPassThreshold;            // +0x094
    float       m_brightPassOffset;               // +0x098
    float       m_middleGray;                     // +0x09C
    float       m_adaptationTime;                 // +0x0A0
    float       m_bloomIntensity;                 // +0x0A4
    uint32_t    m_paddingAfterBloomIntensity[2];  // +0x0A8
    FXLConstant m_colorCorrect;                   // +0x0B0
    FXLConstant m_constAdd;                       // +0x0C0
    float       m_saturation;                     // +0x0D0
    uint32_t    m_paddingAfterSaturation[3];      // +0x0D4
    FXLConstant m_radialBlurScale;                // +0x0E0
    float       m_gaussDeviation;                 // +0x0F0
    float       m_contrast;                       // +0x0F4
    int32_t     m_mode;                           // +0x0F8  Mode
    bool        m_bHasDepthOfField;               // +0x0FC  false with the option -nodof
    FXLConstant m_depthOfField;                   // +0x100  distance of the focus and three more values; see
                                                  //         UpdateSettings
    bool        m_bAdaptsLuminance;               // +0x110
    bool        m_reservedFlag;                   // +0x111  purpose unknown
    float       m_focusDepth;                     // +0x114  the distance as a depth value

    // Parameters of the effect.
    FXLHANDLE m_exposureVar;                      // +0x118
    FXLHANDLE m_texelSizeVar;                     // +0x11C
    FXLHANDLE m_elapsedTimeVar;                   // +0x120
    FXLHANDLE m_fpsVar;                           // +0x124
    FXLHANDLE m_brightPassThresholdVar;           // +0x128
    FXLHANDLE m_brightPassOffsetVar;              // +0x12C
    FXLHANDLE m_middleGrayVar;                    // +0x130
    FXLHANDLE m_colorCorrectVar;                  // +0x134
    FXLHANDLE m_constAddVar;                      // +0x138
    FXLHANDLE m_saturationVar;                    // +0x13C  "deSat"
    FXLHANDLE m_contrastVar;                      // +0x140
    FXLHANDLE m_halfContrastVar;                  // +0x144
    FXLHANDLE m_scaleVar;                         // +0x148
    FXLHANDLE m_dofProjectionVar;                 // +0x14C
    FXLHANDLE m_dofParamsVar;                     // +0x150
    FXLHANDLE m_horizontalOffsetsVar;             // +0x154
    FXLHANDLE m_verticalOffsetsVar;               // +0x158
    FXLHANDLE m_texelWeightVar;                   // +0x15C
    FXLHANDLE m_iterationVar;                     // +0x160
    FXLHANDLE m_fogParamsVar;                     // +0x164
    FXLHANDLE m_fogColorVar;                      // +0x168

    // Techniques of the effect. The names are those in the file.
    FXLHANDLE m_crossFade;                        // +0x16C
    FXLHANDLE m_gaussianBlur;                     // +0x170
    FXLHANDLE m_exposureTechnique;                // +0x174
    FXLHANDLE m_copyRT;                           // +0x178
    FXLHANDLE m_scaledCopyRT;                     // +0x17C
    FXLHANDLE m_sampleAverageLuminance;           // +0x180
    FXLHANDLE m_reSampleAverageLuminance;         // +0x184
    FXLHANDLE m_reSampleAverageLuminanceExp;      // +0x188
    FXLHANDLE m_calculateAdaptedLuminance;        // +0x18C
    FXLHANDLE m_gaussX;                           // +0x190
    FXLHANDLE m_gaussY;                           // +0x194
    FXLHANDLE m_brightPass;                       // +0x198
    FXLHANDLE m_toneMap;                          // +0x19C
    FXLHANDLE m_toneMapSepia;                     // +0x1A0
    FXLHANDLE m_toneMapAntiAlias;                 // +0x1A4
    FXLHANDLE m_toneMapRadialBlur;                // +0x1A8
    FXLHANDLE m_dofGaussianBlur;                  // +0x1AC
    FXLHANDLE m_depthCopy;                        // +0x1B0
    FXLHANDLE m_depthMask;                        // +0x1B4
    FXLHANDLE m_crossBlend;                       // +0x1B8
    FXLHANDLE m_fbRestore;                        // +0x1BC
    FXLHANDLE m_toneMapDof;                       // +0x1C0
    FXLHANDLE m_onlyColorFilters;                 // +0x1C4
    FXLHANDLE m_dofAlone;                         // +0x1C8
    FXLHANDLE m_dofAndBloom;                      // +0x1CC
    FXLHANDLE m_debugDofAndBloom;                 // +0x1D0
    FXLHANDLE m_stencilSet;                       // +0x1D4
    FXLHANDLE m_downSampleRT;                     // +0x1D8
    FXLHANDLE m_downSampleDepth4RT;               // +0x1DC
    FXLHANDLE m_downSampleDepth2RT;               // +0x1E0
    FXLHANDLE m_downSampleDepthAndBloom2RT;       // +0x1E4
    FXLHANDLE m_kawaseScaleBuffer;                // +0x1E8
    FXLHANDLE m_kawaseBloom;                      // +0x1EC
    FXLHANDLE m_kawaseBloomFinal;                 // +0x1F0
    FXLHANDLE m_kawaseScreenBlit;                 // +0x1F4

private:
    static constexpr uint32_t kWhite = 0xFFFFFFFF;
    static constexpr int kColorChannels = 7;    // of the state grcsColorWrite
    static constexpr int kAllChannels = 15;

    /** Fills a texture with a colour. @ 0x8213F500 */
    void Fill(grcRenderTarget* pTarget, const uint32_t& color);
    /** The picture may be smaller than the screen; tells the cameras. @ 0x82142198 */
    void UpdateAspectScale() const;
    /** Gives the effect the settings of the level and of the camera. @ 0x821435E0 */
    void UpdateSettings();
    /** Modes kDepthOfField and kDepthOfFieldAndBloom. @ 0x82140770 */
    void DrawDepthOfField(grcRenderTarget* pSource, grcRenderTarget* pTarget);
    /** Blurs the bright pass in both directions. Inlined in the original. */
    void DrawBloom();
    void SetGaussVars(FXLHANDLE offsetsVar, int size, int component);
    /** Combines m_pExposed with its bloom. */
    void DrawToneMap(FXLHANDLE technique);
    void UpdateAdaptedLuminance();
    /** Shows the textures in between, for debugging. @ 0x82143B28 */
    void DrawTargets();
    void DrawTarget(grcTexture* pTexture, int x1, int y1, int x2, int y2);    // @ 0x821439F8
    void SetVar(FXLHANDLE var, grcTexture* pTexture);
    void SetVar(FXLHANDLE var, float value);
    void SetVar(FXLHANDLE var, const FXLConstant& vector);
};

extern "C" void* g_renderContext;    // @ 0x826063D4  the pongPostEffects
inline pongPostEffects* GetPostEffects() {
    return static_cast<pongPostEffects*>(g_renderContext);
}
