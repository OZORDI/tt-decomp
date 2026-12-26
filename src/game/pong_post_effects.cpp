/**
 * pong_post_effects.cpp — From the picture of the court to the one on the screen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/pong_post_effects.hpp"

#include <algorithm>
#include <cmath>

#include "game/camera/camera_viewport.hpp"
#include "game/pong_graphics_manager.hpp"
#include "game/pong_level_view.hpp"
#include "game/pong_shell.hpp"
#include "graphics/grc_device.hpp"
#include "graphics/grc_state.hpp"
#include "graphics/grc_texture.hpp"
#include "graphics/grc_tiling.hpp"
#include "platform/host_frame_time.hpp"
#include "platform/host_scene.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "rage/grmodel/grm_shader_group.hpp"
#include "rage/sys_param.hpp"
#include "rage/time_manager.hpp"
#include "xam/video.h"
#include "rage/math/rounded_product.hpp"

pongPostEffects* g_renderContext = nullptr;  // @ 0x826063D4


sysParam PARAM_nodof("nodof");          // @ 0x825CA360
sysParam PARAM_fastdof("fastdof");      // @ 0x825CA374  not used
sysParam PARAM_noaa("noaa");            // @ 0x825CA388
sysParam PARAM_shave("shave");          // @ 0x825CA39C  makes the surface of the court smaller
sysParam PARAM_fastaa("fastaa");        // @ 0x825CA3B0
sysParam PARAM_overdraw("overdraw");    // @ 0x825CA3C4  lines that the strips of the court have in common

static bool g_bShowsTargets = false;    // @ 0x826063C2
static bool g_bIsPlain = false;         // @ 0x826063C3  no effects but the colour filters
static bool g_bIsTiled = true;          // @ 0x825C9328  Begin has started tiled rendering
static bool g_bStretchesEdges = true;   // @ 0x825C932A  the court has less lines than the screen, see DrawDepthOfField

// Switches for debugging. Nothing sets them.
static bool g_bDisablesDof = false;               // @ 0x826063CC
static bool g_bDisablesBloom = false;             // @ 0x826063CD
static bool g_bDrawsOnTexture = false;            // @ 0x826063CE  the result goes to m_pCourt or m_pCourtNoResolve
static bool g_bUsesFixedDof = false;              // @ 0x826063CF
static bool g_bChangesPixelRegisters = false;     // @ 0x826063D0
static bool g_bUsesFixedBloom = false;            // @ 0x826063D1
static bool g_bUsesDebugTechnique = false;        // @ 0x826063D2
static FXLConstant s_fixedDepthOfField;           // @ 0x82617DE0
static float s_fixedBrightPassThreshold = 0.3f;   // @ 0x825CA350
static float s_fixedBrightPassOffset = 3.0f;      // @ 0x825CA354
static float s_fixedMiddleGray = 1.0f;            // @ 0x825CA358
static float s_fixedExposure = 2.0f;              // @ 0x825CA35C

static constexpr uint32_t kBlack = 0xFF000000;
static constexpr uint32_t kTransparentWhite = 0x00FFFFFF;
static constexpr int kPixelRegisters = 96;
static constexpr int kOverdrawBorder = 8;    // lines

static float& AspectScale() {
    return g_pShell->m_aspectScale;
}

static int GetOverdraw() {
    int lines = 0;
    PARAM_overdraw.Get(lines);
    return lines;
}

// ── Life cycle ───────────────────────────────────────────────────────────────────────────────────

/** pongPostEffects::pongPostEffects @ 0x8213F160 | size: 0x350 */
pongPostEffects::pongPostEffects()
    : m_pCourt(nullptr), m_pCourtNoResolve(nullptr), m_pReservedAfterCourt(nullptr),
      m_pReservedBeforeDrawingCourt(nullptr), m_bIsDrawingCourt(false), m_pExposed(nullptr), m_pHalf(nullptr),
      m_pHalf2(nullptr), m_pQuarter(nullptr), m_pSixteenth(nullptr),
      m_pLuminance64(nullptr), m_pLuminance16(nullptr), m_pLuminance4(nullptr), m_pLuminance1(nullptr),
      m_pAdaptedLuminance(nullptr), m_pReservedAfterLuminance(nullptr), m_pBrightPass(nullptr), m_pScratch(nullptr),
      m_pGauss(nullptr),
      m_pCourtDepth(nullptr), m_pCourtNoResolveDepth(nullptr), m_bKeepsFrame{false, false}, m_pKeptFrame(nullptr),
      m_pShader(nullptr), m_exposure(1.0f), m_brightPassThreshold(0.3f), m_brightPassOffset(2.0f), m_middleGray(0.26f),
      m_adaptationTime(40.0f), m_bloomIntensity(0.1f), m_colorCorrect{{0.5f, 0.5f, 0.5f, 1.0f}},
      m_constAdd{{0.0f, 0.0f, 0.0f, 0.0f}}, m_saturation(1.0f), m_radialBlurScale{{1.0f, 0.0f, 0.0f, 0.0f}},
      m_gaussDeviation(3.0f), m_contrast(1.0f), m_mode(kDepthOfFieldAndBloom), m_bHasDepthOfField(!PARAM_nodof.IsSet()),
      m_depthOfField{{5.0f, 5.0f, 5.0f, 1.0f}}, m_reservedFlag(false), m_exposureVar(0), m_texelSizeVar(0),
      m_elapsedTimeVar(0), m_fpsVar(0), m_brightPassThresholdVar(0), m_brightPassOffsetVar(0), m_middleGrayVar(0),
      m_colorCorrectVar(0), m_constAddVar(0), m_deSatVar(0), m_contrastVar(0), m_halfContrastVar(0), m_scaleVar(0),
      m_horzTapOffsVar(0), m_vertTapOffsVar(0), m_texelWeightVar(0), m_fIterationVar(0) {
    s_fixedDepthOfField = m_depthOfField;

    // Option -shave: 1 = the default without a value, 2 or more = smaller.
    int shave = 0;
    bool isHighDefinition = false;
    if (PARAM_shave.IsSet()) {
        shave = 1;
        PARAM_shave.Get(shave);
        if (shave == 1) {
            VIDEO_MODE mode[2];    // the console writes more than the structure
            XGetVideoMode(mode);
            isHighDefinition = mode[0].fIsHiDef != 0;
        }
    }
    if (!isHighDefinition) {
        g_bStretchesEdges = false;
    }
    m_width = g_screenWidth;
    m_height = g_screenHeight;
    if (shave != 0) {
        m_width = std::min(m_width, shave > 1 ? 960 : 1280);
        m_height = std::min(m_height, shave > 1 ? 608 : 704);
    }
}

static void ReleaseTarget(grcRenderTarget*& pTarget) {
    if (pTarget != nullptr) {
        pTarget->Release();
        pTarget = nullptr;
    }
}

/** pongPostEffects::~pongPostEffects @ 0x82143C68 | size: 0x230 (deleting: 0x8213F4B0) */
pongPostEffects::~pongPostEffects() {
    ReleaseTarget(m_pCourt);
    ReleaseTarget(m_pCourtNoResolve);
    ReleaseTarget(m_pReservedAfterCourt);
    ReleaseTarget(m_pReservedBeforeDrawingCourt);
    ReleaseTarget(m_pCourtDepth);
    ReleaseTarget(m_pCourtNoResolveDepth);
    ReleaseTarget(m_pExposed);
    ReleaseTarget(m_pHalf);
    ReleaseTarget(m_pHalf2);
    ReleaseTarget(m_pQuarter);
    ReleaseTarget(m_pSixteenth);
    ReleaseTarget(m_pLuminance64);
    ReleaseTarget(m_pLuminance16);
    ReleaseTarget(m_pLuminance4);
    ReleaseTarget(m_pLuminance1);
    ReleaseTarget(m_pAdaptedLuminance);
    ReleaseTarget(m_pReservedAfterLuminance);
    ReleaseTarget(m_pBrightPass);
    ReleaseTarget(m_pScratch);
    ReleaseTarget(m_pGauss);
    ReleaseTarget(m_pKeptFrame);
    delete m_pShader;
    delete m_pShaderGroup;
}

/** pongPostEffects::Init @ 0x8213F5F0 | size: 0xDD0 */
void pongPostEffects::Init() {
    m_pShaderGroup = g_pGrmShaderFactory->CreateGroup();
    fiAssetManager_PushFolder(&g_assetManager, "tune/shaders/lib");
    m_pShader = g_pGrmShaderFactory->Create("pong_postfx", 0, nullptr);
    m_pShader->Load("pong_postfx", 0, nullptr, nullptr);

    const auto technique = [this](const char* pName) { return m_pShader->m_effect.LookupTechnique(pName, true); };
    m_crossFade = technique("CrossFade");
    m_gaussianBlur = technique("GaussianBlur");
    m_onlyColorFilters = technique("OnlyColorFilters");
    m_copyRT = technique("CopyRT");
    m_scaledCopyRT = technique("ScaledCopyRT");
    m_exposureTechnique = technique("Exposure");
    m_downSampleRT = technique("DownSampleRT");
    m_sampleAverageLuminance = technique("SampleAverageLuminance");
    m_reSampleAverageLuminance = technique("ReSampleAverageLuminance");
    m_reSampleAverageLuminanceExp = technique("ReSampleAverageLuminanceExp");
    m_calculateAdaptedLuminance = technique("CalculateAdaptedLuminance");
    m_gaussX = technique("GaussX");
    m_gaussY = technique("GaussY");
    m_brightPass = technique("BrightPass");
    m_toneMap = technique("ToneMap");
    m_toneMapSepia = technique("ToneMapSepia");
    m_toneMapAntiAlias = technique("ToneMapAntiAlias");
    m_toneMapRadialBlur = technique("ToneMapRadialBlur");
    m_downSampleDepth4RT = technique("DownSampleDepth4RT");
    m_downSampleDepth2RT = technique("DownSampleDepth2RT");
    m_downSampleDepthAndBloom2RT = technique("DownSampleDepthAndBloom2RT");
    m_dofGaussianBlur = technique("DOFGaussianBlur");
    m_depthCopy = technique("DepthCopy");
    m_depthMask = technique("DepthMask");
    m_crossBlend = technique("CrossBlend");
    m_fbRestore = technique("FBRestore");
    m_toneMapDof = technique("ToneMapDOF");
    m_dofAlone = technique("DOFAlone");
    m_dofAndBloom = technique("DOFAndBloom");
    m_debugDofAndBloom = technique("DebugDOFAndBloom");
    m_stencilSet = technique("StencilSet");
    m_kawaseScaleBuffer = technique("KawaseScaleBuffer");
    m_kawaseBloom = technique("KawaseBloom");
    m_kawaseBloomFinal = technique("KawaseBloomFinal");
    m_kawaseScreenBlit = technique("KawaseScreenblit");

    const auto var = [this](const char* pName) { return m_pShader->m_effect.LookupVar(pName, true); };
    m_fullResMapVar = var("FullResMap");
    m_renderMapVar = var("RenderMap");
    m_renderMapLinearVar = var("RenderMapLinear");
    m_depthMapVar = var("DepthMap");
    m_toneMapVar = var("ToneMap");
    m_adaptedLuminanceMapVar = var("AdaptedLuminanceMap");
    m_exposureVar = var("Exposure");
    m_texelSizeVar = var("TexelSize");
    m_elapsedTimeVar = var("ElapsedTime");
    m_fpsVar = var("FPS");
    m_brightPassThresholdVar = var("BrightPassThreshold");
    m_brightPassOffsetVar = var("BrightPassOffset");
    m_middleGrayVar = var("MiddleGray");
    m_colorCorrectVar = var("ColorCorrect");
    m_constAddVar = var("ConstAdd");
    m_deSatVar = var("deSat");
    m_contrastVar = var("Contrast");
    m_halfContrastVar = var("HalfContrast");
    m_scaleVar = var("Scale");
    m_horzTapOffsVar = var("horzTapOffs");
    m_vertTapOffsVar = var("vertTapOffs");
    m_texelWeightVar = var("TexelWeight");
    m_dofParamsVar = var("DOF_PARAMS");
    m_dofProjVar = var("DOF_PROJ");
    m_fogParamsVar = var("FOG_PARAMS");
    m_fogColorVar = var("FOG_COLOR");
    m_fIterationVar = var("fIteration");
    --g_assetManager.m_folderDepth;

    grcRenderTargetParams params;
    params.m_bFloat = false;
    params.m_multiSample = 0;
    params.m_bHasTexture = true;
    params.m_bHasSurface = true;
    params.m_bHierarchicalZ = true;
    params.m_bPlaceAfter = true;
    params.m_pPrevious = nullptr;
    params.m_format = 0;
    const auto create = [&params](const char* pName, int width, int height,
                                  grcRenderTarget::Type type = grcRenderTarget::kPermanent) {
        return g_pGrcTextureFactory->CreateRenderTarget(pName, type, width, height, 32, &params);
    };
    const auto placeAfter = [&params](grcRenderTarget* pTarget) {
        params.m_pPrevious = reinterpret_cast<grcRenderTargetXenon*>(pTarget);
    };

    const int width = m_width;
    const int height = m_height;
    m_pCourtDepth = create("FullScreen zbuffer", width, height, grcRenderTarget::kDepthBuffer);
    params.m_bHasTexture = false;
    m_pCourtNoResolveDepth =
        create("FullScreen zbuffer NR", g_screenWidth, g_screenHeight, grcRenderTarget::kDepthBuffer);
    params.m_bHasTexture = true;
    placeAfter(m_pCourtNoResolveDepth);
    m_pCourt = create("FullScreenCopy", width, height);
    params.m_bHasTexture = false;
    m_pCourtNoResolve = create("FullScreenCopy NR", g_screenWidth, g_screenHeight);
    params.m_bHasTexture = true;
    params.m_multiSample = 0;
    m_pExposed = create("Exposed FS", width, height);

    const int halfWidth = width / 2;
    const int halfHeight = height / 2;
    placeAfter(nullptr);
    m_pHalf = create("1/2 Screen", halfWidth, halfHeight);
    placeAfter(m_pHalf);
    m_pHalf2 = create("1/2 Screen 2", halfWidth, halfHeight);
    placeAfter(nullptr);
    const bool isWide = width > 800;
    const int quarterWidth = isWide ? width / 4 : halfWidth;
    const int quarterHeight = isWide ? height / 4 : halfHeight;
    m_pQuarter = create("1/4 Screen", quarterWidth, quarterHeight);
    m_pSixteenth = create("1/16 Screen", quarterWidth / 4, quarterHeight / 4);
    params.m_format = 2;
    m_pBrightPass = create("Bright Pass", quarterWidth, quarterHeight);
    params.m_format = 6;
    m_pScratch = create("Scratch pad RT", quarterWidth, quarterHeight);
    m_pGauss = create("Gauss RT", quarterWidth, quarterHeight);
    params.m_format = 4;
    m_pLuminance64 = create("64x64 RT", 64, 64);
    m_pLuminance16 = create("16x16 RT", 16, 16);
    m_pLuminance4 = create("4x4 RT", 4, 4);
    m_pLuminance1 = create("1x1 RT", 1, 1);
    m_pAdaptedLuminance = create("Current Adapted Lum 1x1 RT", 1, 1);
    const uint32_t white = kWhite;
    Fill(m_pAdaptedLuminance, white);

    params.m_bFloat = false;
    params.m_format = 0;
    placeAfter(m_pCourtNoResolveDepth);
    m_pKeptFrame = create("crossfade screenshot", g_screenWidth, g_screenHeight);
    UpdateAspectScale();
}

/** pongPostEffects::UpdateAspectScale @ 0x82142198 | size: 0xE0 */
void pongPostEffects::UpdateAspectScale() const {
    AspectScale() = 1.0f;
    if (g_bStretchesEdges) {
        const float width = static_cast<float>(m_pCourt->GetWidth());
        const float height = static_cast<float>(m_pCourt->GetHeight());
        const float screenAspect = static_cast<float>(g_screenWidth) / static_cast<float>(g_screenHeight);
        AspectScale() = width / height / screenAspect;
    }
}

// ── Parameters ───────────────────────────────────────────────────────────────────────────────────

void pongPostEffects::SetVar(FXLHANDLE var, grcTexture* pTexture) {
    m_pShader->m_effect.SetVar(var, pTexture);
}

void pongPostEffects::SetVar(FXLHANDLE var, float value) {
    if (var != 0) {
        m_pShader->m_effect.SetVar(var, value);
    }
}

void pongPostEffects::SetVar(FXLHANDLE var, const FXLConstant& vector) {
    m_pShader->m_effect.SetVar(var, vector);
}

static FXLConstant GetTexelSize(grcTexture& texture) {
    const float height = static_cast<float>(texture.GetHeight());
    const float width = static_cast<float>(texture.GetWidth());
    return {{1.0f / width, 1.0f / height, 0.0f, 0.0f}};
}

/** pongPostEffects::UpdateSettings @ 0x821435E0 | size: 0x320 */
void pongPostEffects::UpdateSettings() {
    // Distance of the focus, two values that the effect gets negated and inverted, and one from 0 to 1.
    FXLConstant dofParams = g_bUsesFixedDof ? s_fixedDepthOfField : m_depthOfField;
    dofParams.f[1] = -dofParams.f[1];
    if (g_pHudOverlay != nullptr) {
        const cameraMatrix44& projection = g_pHudOverlay->m_projection;
        const float scale = -projection.m[2][2];
        const float offset = -projection.m[3][2];
        SetVar(m_dofProjVar, FXLConstant{{scale, offset, 0.0f, 0.0f}});
        const float distance = dofParams.f[0];
        m_focusDepth = (scale * distance - offset) / distance;
    }

    dofParams.f[2] = 1.0f / dofParams.f[2];
    const float notNegative = dofParams.f[3] >= 0.0f ? dofParams.f[3] : 0.0f;
    dofParams.f[3] = notNegative >= 1.0f ? 1.0f : notNegative;
    dofParams.f[3] = hostScene_TakeDepthOfField(dofParams.f[0], dofParams.f[2], dofParams.f[3]);
    SetVar(m_dofParamsVar, dofParams);

    if (const gdLevelData* const pLevel = pongGetCurrentLevel()) {
        m_contrast = pLevel->m_postContrast;
        m_saturation = pLevel->m_postdeSat;
        m_exposure = pLevel->m_postExposure;
        m_brightPassThreshold = pLevel->m_postBrightPassThreshold;
        m_brightPassOffset = pLevel->m_postBrightPassOffset;
        m_middleGray = pLevel->m_postMiddleGray;
        m_adaptationTime = pLevel->m_postAdapt;
        m_bloomIntensity = pLevel->m_postBloomIntensity;
        m_colorCorrect = pLevel->m_postColorCorrect;
        m_constAdd = pLevel->m_postConstAdd;
        m_radialBlurScale = {{pLevel->m_postScale.x, pLevel->m_postScale.y, pLevel->m_postScale.z, pLevel->m_postScale.w}};
        m_mode = pLevel->m_postChooseTechnique;
        m_gaussDeviation = pLevel->m_postRHO;
        g_bShowsTargets = pLevel->m_bPostShowRenderTargets;
        m_bAdaptsLuminance = pLevel->m_bAdaptsLuminance;
        const float fogStart = pLevel->m_fogStartPos;
        SetVar(m_fogParamsVar,
               FXLConstant{{fogStart, 1.0f / (pLevel->m_fogEndPos - fogStart), 0.0f, pLevel->m_fogMaxDesatDensity}});
        SetVar(m_fogColorVar, FXLConstant{{pLevel->m_fogColor.x, pLevel->m_fogColor.y, pLevel->m_fogColor.z,
                                           pLevel->m_fogMaxColorDensity}});
    }

    if (m_colorCorrectVar != 0) {
        FXLConstant colorCorrect;
        for (int i = 0; i < 4; ++i) {
            colorCorrect.f[i] = m_colorCorrect.f[i] * 2.0f;
        }
        SetVar(m_colorCorrectVar, colorCorrect);
    }
    if (m_constAddVar != 0) {
        SetVar(m_constAddVar, m_constAdd);
    }
    SetVar(m_deSatVar, m_saturation);
    SetVar(m_contrastVar, m_contrast);
    SetVar(m_halfContrastVar, 0.5f - m_contrast * 0.5f);
    if (hostScene_ReplacesGrading(m_mode == kDepthOfField || m_mode == kDepthOfFieldAndBloom)) {
        // The shaders of the game leave the colours as they are.
        SetVar(m_fogParamsVar, FXLConstant{});
        SetVar(m_fogColorVar, FXLConstant{});
        SetVar(m_colorCorrectVar, FXLConstant{{1.0f, 1.0f, 1.0f, 1.0f}});
        SetVar(m_constAddVar, FXLConstant{});
        SetVar(m_deSatVar, 1.0f);
        SetVar(m_contrastVar, 1.0f);
        SetVar(m_halfContrastVar, 0.0f);
    }
}

// ── Drawing on textures ──────────────────────────────────────────────────────────────────────────

/** pongPostEffects_DrawStrips @ 0x821405F8 | size: 0x174
 *  A rectangle as several ones side by side. Their texture coordinates go from 0 to 1, whatever u1 and u2 are. */
static void DrawStrips(grmShader* pShader, int x1, int y1, int x2, int y2, float z, float /*u1*/, float v1,
                       float /*u2*/, float v2, uint32_t color, FXLHANDLE technique) {
    static constexpr int kColumns = 8;
    const int width = x2 - x1;
    const int height = y2 - y1;
    const int columnWidth = width / kColumns;
    const float vRange = v2 - v1;
    for (int y = y1; y < y2; y += height) {
        const float top = static_cast<float>(y - y1) * vRange / static_cast<float>(height) + v1;
        const float bottom = static_cast<float>(y - y1 + height) * vRange / static_cast<float>(height) + v1;
        for (int x = x1; x < x2; x += columnWidth) {
            pShader->Blit(x, y, x + columnWidth, y + height, z, static_cast<float>(x - x1) / static_cast<float>(width),
                          top, static_cast<float>(x - x1 + columnWidth) / static_cast<float>(width), bottom, color,
                          technique);
        }
    }
}

/** pongPostEffects::Fill @ 0x8213F500 | size: 0xEC */
void pongPostEffects::Fill(grcRenderTarget* pTarget, const uint32_t& color) {
    g_pGrcTextureFactory->LockRenderTarget(0, pTarget, nullptr, 0, true);
    const int height = pTarget->GetHeight();
    const int width = pTarget->GetWidth();
    m_pShader->Blit(0, 0, width, height, 0.1f, 0.0f, 0.0f, 1.0f, 1.0f, color, 0);
    g_pGrcTextureFactory->UnlockRenderTarget(0, nullptr);
}

/** pongPostEffects::DrawTexture @ 0x82142278 | size: 0x32C */
void pongPostEffects::DrawTexture(grcRenderTarget* pTarget, grcTexture* pSource, FXLHANDLE technique,
                                  FXLHANDLE textureVar, bool usesSourceSize, const uint32_t* pColor,
                                  grcRenderTarget* pDepthTarget, float depth, bool isCentered,
                                  grcRenderTarget* pSecondTarget, bool inStrips) {
    const uint32_t white = kWhite;
    if (pColor == nullptr) {
        pColor = &white;
    }
    if (textureVar == 0) {
        textureVar = m_renderMapVar;
    }

    int right;
    int bottom;
    if (usesSourceSize) {
        right = pSource->GetWidth();
        bottom = pSource->GetHeight();
    } else if (pTarget != nullptr) {
        right = pTarget->GetWidth();
        bottom = pTarget->GetHeight();
    } else if (m_bIsDrawingCourt) {
        right = m_width;
        bottom = m_height;
    } else {
        right = g_screenWidth;
        bottom = g_screenHeight;
    }
    int left = 0;
    int top = 0;
    if (isCentered) {
        left = (right - pSource->GetWidth()) / 2;
        top = (bottom - pSource->GetHeight()) / 2;
        right -= left;
        bottom -= top;
    }

    if (pTarget != nullptr) {
        g_pGrcTextureFactory->LockRenderTarget(0, pTarget, pDepthTarget, 0, true);
    }
    if (pSecondTarget != nullptr) {
        g_pGrcTextureFactory->LockRenderTarget(1, pSecondTarget, nullptr, 0, true);
    }
    SetVar(textureVar, pSource);
    SetVar(m_texelSizeVar, GetTexelSize(*pSource));
    if (inStrips) {
        DrawStrips(m_pShader, left, top, right, bottom, depth, 0.0f, 0.0f, 1.0f, 1.0f, *pColor, technique);
    } else {
        m_pShader->Blit(left, top, right, bottom, depth, 0.0f, 0.0f, 1.0f, 1.0f, *pColor, technique);
    }
    SetVar(textureVar, g_pNoneTexture);
    if (pSecondTarget != nullptr) {
        g_pGrcTextureFactory->UnlockRenderTarget(1, nullptr);
    }
    if (pTarget != nullptr) {
        g_pGrcTextureFactory->UnlockRenderTarget(0, nullptr);
    }
}

// ── The court ────────────────────────────────────────────────────────────────────────────────────

/** pongPostEffects::Begin @ 0x82141E88 | size: 0x290 */
void pongPostEffects::Begin(bool isCleared, bool isDirect, bool usesCourt) {
    if (PARAM_nodof.IsSet()) {
        m_bHasDepthOfField = false;
    }
    g_bIsPlain = !g_pShell->m_bInMatch;
    g_bIsTiled = !isDirect;

    if (g_bIsTiled) {
        grcResolveFlags clearFlags;
        clearFlags.m_bClearColor = true;
        clearFlags.m_bClearDepth = true;
        clearFlags.m_color = 0;
        clearFlags.m_depth = 1.0f;
        clearFlags.m_stencil = 0;
        const int overlap = GetOverdraw();
        const int multiSample = PARAM_noaa.IsSet() ? 1 : PARAM_fastaa.IsSet() ? 2 : 4;
        grcDevice_BeginTiledRendering(m_pCourt, m_pCourtDepth, isCleared ? &clearFlags : nullptr, multiSample, 0,
                                      overlap);
    } else {
        grcRenderTarget* const pColor = g_bDrawsOnTexture || usesCourt ? m_pCourt : m_pCourtNoResolve;
        g_pGrcTextureFactory->LockRenderTarget(0, pColor, m_pCourtNoResolveDepth, 0, true);
        if (isCleared) {
            grcState_Reset();
            grcSetState(grcsDepthTest, 1);
            grcSetState(grcsDepthWrite, 1);
            const int32_t depthFunc = g_grcState[grcsDepthFunc];
            grcSetState(grcsDepthFunc, grccfAlways);
            grcClear(true, kBlack, true, 1.0f, 0);
            grcSetState(grcsDepthFunc, depthFunc);
        }
    }
    m_bIsDrawingCourt = true;
}

/** pongPostEffects::EndCourt @ 0x82142118 | size: 0x80 */
void pongPostEffects::EndCourt() {
    if (g_bIsTiled) {
        grcDevice_EndTiledRendering();
    } else {
        g_pGrcTextureFactory->UnlockRenderTarget(0, nullptr);
    }
    m_bIsDrawingCourt = false;
}

/** pongPostEffects::End @ 0x821425A8 | size: 0x10C */
void pongPostEffects::End() {
    if (m_bIsDrawingCourt) {
        EndCourt();
    }
    grcState_Reset();
    grcSetState(grcsDepthTest, 0);
    grcSetState(grcsDepthWrite, 0);
    grcSetState(grcsAlphaBlend, 0);
    grcSetState(grcsAlphaTest, 0);
    grcSetState(grcsBlendSet, grcbsOverwrite);
    grcState_FlushIfNeeded();
}

/** pongPostEffects::SetOverlayStates @ 0x82143900 | size: 0xF8 */
void pongPostEffects::SetOverlayStates() {
    grcSetState(grcsColorWrite, kColorChannels);
    grcSetState(grcsDepthTest, 1);
    grcSetState(grcsDepthWrite, 1);
    grcSetState(grcsAlphaBlend, 1);
    grcSetState(grcsAlphaTest, 1);
    grcSetState(grcsBlendSet, grcbsNormal);
    grcState_FlushIfNeeded();
}

/** pongPostEffects::Restore @ 0x82141C80 | size: 0x208 */
void pongPostEffects::Restore(grcTexture* pColor, grcTexture* pDepth) {
    const int32_t depthFunc = g_grcState[grcsDepthFunc];
    const int32_t colorWrite = g_grcState[grcsColorWrite];
    const bool depthWrite = g_grcState[grcsDepthWrite] != 0;
    const bool depthTest = g_grcState[grcsDepthTest] != 0;
    grcSetState(grcsColorWrite, pColor != nullptr ? kAllChannels : 0);
    grcSetState(grcsDepthWrite, pDepth != nullptr);
    grcSetState(grcsDepthTest, 1);
    grcSetState(grcsDepthFunc, grccfAlways);
    if (pDepth != nullptr) {
        SetVar(m_renderMapVar, pColor);
        DrawTexture(nullptr, pDepth, m_fbRestore, m_depthMapVar);
    } else {
        DrawTexture(nullptr, pColor, m_copyRT);
    }
    grcSetState(grcsColorWrite, colorWrite);
    grcSetState(grcsDepthWrite, depthWrite);
    grcSetState(grcsDepthTest, depthTest);
    grcSetState(grcsDepthFunc, depthFunc);
}

/** pongPostEffects::DrawOnTarget @ 0x82141470 | size: 0x810 */
void pongPostEffects::DrawOnTarget(grcRenderTarget* pTarget, float focus, float dof1, float dof2, float dof3,
                                   grcTexture* pPicture) {
    grcState_Reset();
    const int32_t depthFunc = g_grcState[grcsDepthFunc];
    grcSetState(grcsDepthFunc, grccfAlways);
    grcSetState(grcsDepthWrite, 0);
    grcSetState(grcsColorWrite, kAllChannels);
    grcSetState(grcsAlphaBlend, 0);
    SetVar(m_dofParamsVar, FXLConstant{{1.0f, 1.0f, 1.0f, 1.0f}});
    DrawTexture(m_pCourt, m_pCourt, m_depthMask, m_renderMapLinearVar, true);
    DrawTexture(m_pQuarter, m_pCourt, m_downSampleRT);
    DrawTexture(m_pQuarter, m_pQuarter, m_downSampleRT);
    DrawTexture(m_pQuarter, m_pQuarter, m_gaussianBlur, m_renderMapLinearVar);
    DrawTexture(m_pQuarter, m_pQuarter, m_gaussianBlur, m_renderMapLinearVar);
    grcState_Reset();

    if (pPicture != nullptr) {
        g_pGrcTextureFactory->LockRenderTarget(0, pTarget, nullptr, 0, true);
        grcSetState(grcsColorWrite, kAllChannels);
        grcSetState(grcsAlphaBlend, 0);
        const int border = GetOverdraw() > 0 ? kOverdrawBorder : 0;
        grcClear(true, kBlack, false, 1.0f, 0);
        if (border > 0) {
            // The first and the last lines become transparent.
            grcState_SetTexture(0, 0, g_pNoneTexture);
            grcBlit(0, 0, pTarget->GetWidth(), border, 1.0f, 0, 0, 1, 1, {kTransparentWhite});
            const int bottom = pTarget->GetHeight();
            const int right = pTarget->GetWidth();
            grcBlit(0, pTarget->GetHeight() - border, right, bottom, 1.0f, 0, 0, 1, 1, {kTransparentWhite});
        }
        grcState_SetTexture(0, 0, pPicture);
        grcSetState(grcsColorWrite, kColorChannels);
        const int pictureHeight = pPicture->GetHeight();
        const int pictureWidth = pPicture->GetWidth();
        const int height = pTarget->GetHeight();
        grcBlit(0, border, pTarget->GetWidth(), height - border, 1.0f, 0, 0, pictureWidth, pictureHeight, {kWhite});
        g_pGrcTextureFactory->UnlockRenderTarget(0, nullptr);
        grcSetState(grcsColorWrite, kAllChannels);
        grcSetState(grcsAlphaBlend, 1);
        grcSetState(grcsBlendSet, grcbsNormal);
        grcState_SetTexture(0, 0, g_pNoneTexture);
    }

    grcSetState(grcsAlphaBlend, 1);
    grcSetState(grcsColorWrite, kColorChannels);
    SetVar(m_dofParamsVar, FXLConstant{{focus, dof1, dof2, dof3}});
    SetVar(m_fullResMapVar, m_pCourt);
    SetVar(m_renderMapLinearVar, m_pQuarter);
    hostScene_BeginMenuBlur(m_pCourt, m_pQuarter);
    g_pGrcTextureFactory->LockRenderTarget(0, pTarget, nullptr, 0, true);
    const int border = GetOverdraw() > 0 ? kOverdrawBorder : 0;
    const int height = pTarget->GetHeight();
    m_pShader->Blit(0, border, pTarget->GetWidth(), height - border, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, kWhite,
                    m_crossBlend);
    g_pGrcTextureFactory->UnlockRenderTarget(0, nullptr);
    hostScene_EndMenuBlur(m_pQuarter);
    grcSetState(grcsDepthFunc, depthFunc);
    grcSetState(grcsDepthWrite, 1);
}

// ── The finished picture ─────────────────────────────────────────────────────────────────────────

/** pongPostEffects::DrawTarget @ 0x821439F8 | size: 0x130 */
void pongPostEffects::DrawTarget(grcTexture* pTexture, int x1, int y1, int x2, int y2) {
    SetVar(m_renderMapVar, pTexture);
    SetVar(m_texelSizeVar, GetTexelSize(*pTexture));
    m_pShader->Blit(x1, y1, x2, y2, 0.1f, 0.0f, 0.0f, 1.0f, 1.0f, kWhite, m_copyRT);
    SetVar(m_renderMapVar, g_pNoneTexture);
}

/** pongPostEffects::DrawTargets @ 0x82143B28 | size: 0x13C */
void pongPostEffects::DrawTargets() {
    DrawTarget(m_pSource, 16, 16, 80, 80);
    DrawTarget(m_pExposed, 16, 80, 80, 144);
    DrawTarget(m_pQuarter, 16, 144, 80, 208);
    DrawTarget(m_pLuminance64, 16, 208, 80, 272);
    DrawTarget(m_pLuminance16, 16, 272, 80, 336);
    DrawTarget(m_pLuminance4, 16, 336, 80, 400);
    DrawTarget(m_pLuminance1, 16, 400, 80, 464);
    DrawTarget(m_pAdaptedLuminance, 16, 464, 80, 528);
    DrawTarget(m_pBrightPass, 80, 144, 144, 208);
    DrawTarget(m_pGauss, 80, 208, 144, 272);
}

/** pongPostEffects::DrawDepthOfField @ 0x82140770 | size: 0x794 */
void pongPostEffects::DrawDepthOfField(grcRenderTarget* pSource, grcRenderTarget* pTarget) {
    SetVar(m_depthMapVar, m_pCourtDepth);
    bool hasBloom = (m_mode == kDepthOfFieldAndBloom || g_bUsesFixedBloom) && !g_bDisablesBloom;
    hostScene_DrawLens(m_pCourt, m_pCourtDepth, hasBloom);
    if (hostScene_ReplacesBloom()) {
        hasBloom = false;
    }
    if (hostScene_ReplacesFinish() && !hasBloom && !g_bDrawsOnTexture && pTarget->GetHeight() == pSource->GetHeight()) {
        hostScene_BeginFinished(pSource);
        grcState_Reset();
        grcSetState(grcsDepthWrite, 1);
        grcSetState(grcsDepthTest, 0);
        DrawTexture(nullptr, pSource, m_copyRT);
        hostScene_EndFinished(pSource, m_pCourtDepth);
        return;
    }
    if (hasBloom) {
        grcRenderTarget* const pBloom = m_pQuarter;
        SetVar(m_renderMapLinearVar, pSource);
        DrawTexture(m_pHalf, pSource, m_downSampleDepthAndBloom2RT, m_renderMapVar, false, nullptr, nullptr, 1.0f,
                    false, m_pHalf2);
        DrawTexture(m_pHalf, m_pHalf, m_gaussianBlur, m_renderMapLinearVar);
        DrawTexture(pBloom, m_pHalf2, m_scaledCopyRT, m_renderMapLinearVar);
        SetVar(m_renderMapVar, m_pHalf2);
        static constexpr int kIterationCount = 4;
        for (int i = 1; i <= kIterationCount; ++i) {
            SetVar(m_fIterationVar, static_cast<float>(i) * 0.5f);
            DrawTexture(pBloom, pBloom, i == kIterationCount ? m_kawaseBloomFinal : m_kawaseBloom,
                        m_renderMapLinearVar);
        }
        SetVar(m_adaptedLuminanceMapVar, pBloom);
    } else {
        DrawTexture(m_pHalf, pSource, m_downSampleDepth2RT);
    }

    grcState_Reset();
    SetVar(m_depthMapVar, m_pCourtDepth);
    SetVar(m_renderMapVar, m_pHalf);
    SetVar(m_renderMapLinearVar, m_pHalf);
    FXLHANDLE technique = hasBloom ? m_dofAndBloom : m_dofAlone;
    if (g_bUsesDebugTechnique && hasBloom) {
        technique = m_debugDofAndBloom;
    }

    const int targetHeight = pTarget->GetHeight();
    const int border = (targetHeight - pSource->GetHeight()) / 2;    // above and below the picture
    if (g_bDrawsOnTexture) {
        if (border > 0) {
            grcSetState(grcsDepthWrite, 1);
            grcSetState(grcsDepthFunc, grccfAlways);
            grcState_SetTexture(0, 0, g_pNoneTexture);
            grcBlit(0, 0, pTarget->GetWidth(), border, 1.0f, 0, 0, 0, 0, {kBlack});
            const int bottom = pTarget->GetHeight();
            const int right = pTarget->GetWidth();
            grcBlit(0, pTarget->GetHeight() - border, right, bottom, 1.0f, 0, 0, 0, 0, {kBlack});
        }
        DrawTexture(pTarget, pSource, technique, m_fullResMapVar, false, nullptr, m_pCourtNoResolveDepth, m_focusDepth,
                    true, nullptr, true);
    } else {
        const float borderPart = static_cast<float>(border) / static_cast<float>(pSource->GetHeight());
        grcSetState(grcsDepthWrite, 1);
        grcSetState(grcsDepthTest, 0);
        SetVar(m_fullResMapVar, pSource);
        SetVar(m_texelSizeVar, GetTexelSize(*pSource));
        if (g_bStretchesEdges) {
            // The picture covers the borders: at each edge, 7 parts of it take the place of 8.
            const int edge = border * 8;
            const float edgePart = rage::RoundedProduct(borderPart, 7.0f);
            if (border > 0) {
                DrawStrips(m_pShader, 0, 0, pTarget->GetWidth(), edge, m_focusDepth, 0.0f, 0.0f, 1.0f, edgePart, kWhite,
                           technique);
                const int bottom = pTarget->GetHeight();
                const int right = pTarget->GetWidth();
                DrawStrips(m_pShader, 0, pTarget->GetHeight() - edge, right, bottom, m_focusDepth, 0.0f,
                           1.0f - edgePart, 1.0f, 1.0f, kWhite, technique);
            }
            const int height = pTarget->GetHeight();
            DrawStrips(m_pShader, 0, edge, pTarget->GetWidth(), height - edge, m_focusDepth, 0.0f, edgePart, 1.0f,
                       1.0f - edgePart, kWhite, technique);
        } else {
            const int height = pTarget->GetHeight();
            DrawStrips(m_pShader, 0, 0, pTarget->GetWidth(), height, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, kWhite, technique);
        }
    }
    SetVar(m_renderMapLinearVar, g_pNoneTexture);
}

/** Normal distribution. @ 0x821426B8 | size: 0x84 */
static float GetGaussWeight(float x, float /*y*/, float deviation) {
    static constexpr float kTwoPi = 6.2831855f;
    const float variance = deviation * deviation;
    const float height = 1.0f / sqrtf(variance * kTwoPi);
    return height * static_cast<float>(exp(-(x * x / (variance * 2.0f))));
}

static constexpr int kGaussTaps = 15;    // the center and 7 on both sides
static constexpr int kGaussArraySize = 16;

/** GetGaussTaps @ 0x82142740 | size: 0x218 */
static void GetGaussTaps(int size, float* pOffsets, FXLConstant* pWeights, float deviation, float scale) {
    static constexpr int kSideTaps = kGaussTaps / 2;
    const float texelSize = 1.0f / static_cast<float>(size);
    const float center = GetGaussWeight(0.0f, 0.0f, deviation) * scale;
    pWeights[0] = {{center, center, center, 1.0f}};
    pOffsets[0] = 0.0f;
    for (int i = 1; i <= kSideTaps; ++i) {
        const float weight = GetGaussWeight(static_cast<float>(i), 0.0f, deviation) * scale;
        pOffsets[i] = static_cast<float>(i) * texelSize;
        pWeights[i] = {{weight, weight, weight, 1.0f}};
    }
    for (int i = 1; i <= kSideTaps; ++i) {
        pWeights[kSideTaps + i] = pWeights[i];
        pOffsets[kSideTaps + i] = -pOffsets[i];
    }
}

void pongPostEffects::SetGaussVars(FXLHANDLE offsetsVar, int size, int component) {
    float offsets[kGaussArraySize];
    FXLConstant weights[kGaussArraySize];
    GetGaussTaps(size, offsets, weights, m_gaussDeviation, m_bloomIntensity);
    float offsetPairs[kGaussArraySize][2];
    for (int i = 0; i < kGaussArraySize; ++i) {
        offsetPairs[i][component] = offsets[i];
        offsetPairs[i][1 - component] = 0.0f;
    }
    if (m_vertTapOffsVar != 0) {    // for both directions
        m_pShader->m_effect.SetVar(offsetsVar, offsetPairs);
    }
    if (m_texelWeightVar != 0) {
        m_pShader->m_effect.SetVectors(m_texelWeightVar, weights, kGaussArraySize);
    }
}

void pongPostEffects::DrawBloom() {
    SetVar(m_brightPassThresholdVar, m_brightPassThreshold);
    SetVar(m_brightPassOffsetVar, m_brightPassOffset);
    SetVar(m_middleGrayVar, m_middleGray);
    SetVar(m_adaptedLuminanceMapVar, m_pAdaptedLuminance);
    DrawTexture(m_pBrightPass, m_pQuarter, m_brightPass);
    SetVar(m_adaptedLuminanceMapVar, g_pNoneTexture);
    SetGaussVars(m_vertTapOffsVar, m_pBrightPass->GetHeight(), 1);
    DrawTexture(m_pScratch, m_pBrightPass, m_gaussY);
    SetGaussVars(m_horzTapOffsVar, m_pScratch->GetWidth(), 0);
    DrawTexture(m_pGauss, m_pScratch, m_gaussX);
}

void pongPostEffects::UpdateAdaptedLuminance() {
    if (!m_bAdaptsLuminance) {
        const uint32_t white = kWhite;
        Fill(m_pAdaptedLuminance, white);
        return;
    }
    DrawTexture(m_pLuminance64, m_pQuarter, m_sampleAverageLuminance);
    DrawTexture(m_pLuminance16, m_pLuminance64, m_reSampleAverageLuminance, m_toneMapVar);
    DrawTexture(m_pLuminance4, m_pLuminance16, m_reSampleAverageLuminance, m_toneMapVar);
    DrawTexture(m_pLuminance1, m_pLuminance4, m_reSampleAverageLuminanceExp, m_toneMapVar);
    SetVar(m_elapsedTimeVar, g_timeManager.m_time);
    SetVar(m_fpsVar, 1.0f / hostFrameTime_GetDrawnTime(g_timeManager.m_realFrameTime) / (m_adaptationTime * 100.0f));
    SetVar(m_adaptedLuminanceMapVar, m_pAdaptedLuminance);
    DrawTexture(m_pAdaptedLuminance, m_pLuminance1, m_calculateAdaptedLuminance, m_toneMapVar);
    SetVar(m_toneMapVar, g_pNoneTexture);
}

void pongPostEffects::DrawToneMap(FXLHANDLE technique) {
    SetVar(m_adaptedLuminanceMapVar, m_pAdaptedLuminance);
    SetVar(m_renderMapVar, m_pGauss);
    DrawTexture(nullptr, m_pExposed, technique, m_fullResMapVar);
    SetVar(m_adaptedLuminanceMapVar, g_pNoneTexture);
    SetVar(m_renderMapVar, g_pNoneTexture);
}

/** pongPostEffects::Draw @ 0x82142958 | size: 0xC88 */
void pongPostEffects::Draw() {
    if (g_bChangesPixelRegisters) {
        pongGetGraphicsManager()->SetPixelRegisters(kPixelRegisters);
    }
    UpdateSettings();
    if (g_bIsPlain) {
        grcState_Reset();
        grcSetState(grcsDepthWrite, 0);
        grcSetState(grcsDepthTest, 0);
        grcSetState(grcsColorWrite, kAllChannels);
        DrawTexture(nullptr, m_pCourt, m_onlyColorFilters, m_renderMapLinearVar);
    } else {
        if (!m_bHasDepthOfField || g_bDisablesDof) {
            if (m_mode == kDepthOfField) {
                m_mode = kColorOnly;
            } else if (m_mode == kToneMapDof) {
                m_mode = kToneMap;
            }
        }
        SetVar(m_renderMapVar, m_pCourt);
        m_pSource = m_pCourt;
        if (m_mode == kColorOnly) {
            DrawTexture(g_bDrawsOnTexture ? m_pCourt : nullptr, m_pCourt, m_onlyColorFilters, m_renderMapLinearVar);
        } else if (m_mode == kDepthOfField || m_mode == kDepthOfFieldAndBloom) {
            // The effect uses the two parameters for something else here.
            SetVar(m_brightPassThresholdVar, g_bDisablesBloom    ? 1.1f
                                             : g_bUsesFixedBloom ? s_fixedBrightPassThreshold
                                                                 : m_brightPassThreshold);
            SetVar(m_brightPassOffsetVar, g_bUsesFixedBloom ? s_fixedBrightPassOffset : m_brightPassOffset);
            SetVar(m_middleGrayVar, g_bUsesFixedBloom ? s_fixedMiddleGray : m_exposure);
            SetVar(m_exposureVar, g_bUsesFixedBloom ? s_fixedExposure : m_bloomIntensity);
            DrawDepthOfField(m_pSource, g_bDrawsOnTexture ? m_pCourt : m_pCourtNoResolve);
        } else if (m_mode > kDepthOfFieldAndBloom) {
            SetVar(m_exposureVar, m_exposure);
            DrawTexture(m_pExposed, m_pSource, m_exposureTechnique);
            DrawTexture(m_pQuarter, m_pExposed, m_downSampleRT);
            UpdateAdaptedLuminance();
            DrawBloom();
            switch (m_mode) {
            case kToneMap:
                DrawToneMap(m_toneMap);
                break;
            case kToneMapDof:
                DrawTexture(m_pQuarter, m_pExposed, m_downSampleDepth4RT);
                DrawTexture(m_pScratch, m_pQuarter, m_dofGaussianBlur);
                SetVar(m_toneMapVar, m_pGauss);
                SetVar(m_adaptedLuminanceMapVar, m_pAdaptedLuminance);
                SetVar(m_renderMapVar, m_pScratch);
                DrawTexture(nullptr, m_pExposed, m_toneMapDof, m_fullResMapVar);
                SetVar(m_adaptedLuminanceMapVar, g_pNoneTexture);
                SetVar(m_renderMapVar, g_pNoneTexture);
                SetVar(m_toneMapVar, g_pNoneTexture);
                break;
            case kToneMapSepia:
                DrawToneMap(m_toneMapSepia);
                break;
            case kToneMapRadialBlur:
                if (m_scaleVar != 0) {
                    SetVar(m_scaleVar, m_radialBlurScale);
                }
                DrawToneMap(m_toneMapRadialBlur);
                break;
            case kToneMapAntiAlias:
                DrawToneMap(m_toneMapAntiAlias);
                break;
            default:
                break;
            }
        }
        if (g_bShowsTargets) {
            DrawTargets();
        }
    }
    if (g_bChangesPixelRegisters) {
        pongGetGraphicsManager()->SetPixelRegisters(0);
    }
}
