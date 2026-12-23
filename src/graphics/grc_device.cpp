/**
 * grc_device.cpp — The graphics device: start, frames, and drawing without a model
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "graphics/grc_device.hpp"

#include <cstring>
#include <new>

#include "graphics/grc_state.hpp"
#include "graphics/grc_texture.hpp"
#include "graphics/grc_tiling.hpp"
#include "graphics/host_window.hpp"
#include "physics/ph_segment_tests.hpp"
#include "rage/sys_param.hpp"

extern "C" {
void rage_free(void* memory);                                                   // @ 0x820C00C0
void XMemFree(void* memory, uint32_t attributes);                               // @ 0x820C02D0
void nop_8240E6D0(const char* format, ...);                                     // @ 0x8240E6D0  debug log, empty in this build
void thunk_DbgBreakPoint();                                                     // @ 0x82566B70
void XGetVideoMode(void* pMode);                                                // @ 0x82585F0C
int32_t FXLCreateEffectPool(FXLEffectPool** ppPool);                            // @ 0x824455D0
int32_t FXLEffectPool_Release(FXLEffectPool* pPool);                            // @ 0x824456A8
/** Library function; what the last argument means is not known. */
int32_t FXLEffectPool_E9F8(FXLEffectPool* pPool, FXLHANDLE parameter, int32_t unk);  // @ 0x8243E9F8
extern void*    g_pGrcDeviceAlt;            // @ 0x825EBA9C  default viewport
extern int32_t  g_num2DPasses;              // @ 0x825EB97C  number of open grcBeginScreenSpace calls
extern const uint32_t g_renderStateOffsets[31];  // @ 0x825C8ED8  D3DRENDERSTATETYPE
class grmShader;
extern grmShader* g_pActiveShader;          // @ 0x825EBA68  its technique replaces the immediate one
}
extern void* g_pHudOverlay;                 // @ 0x825EBAA0  current viewport

struct fiAssetManager;
extern fiAssetManager g_assetManager;       // @ 0x825D0080
/** Copies the current folder. */
void fiAssetManager_GetFolder(const fiAssetManager* manager, char* path, int maxLength);       // @ 0x822E2D30

sysParam PARAM_hdr("hdr");                          // @ 0x825CA554
sysParam PARAM_debugshaders("debugshaders");        // @ 0x825CA568
sysParam PARAM_nohwtnl("nohwtnl");                  // @ 0x825CA57C
sysParam PARAM_novblank("novblank");                // @ 0x825CA590
sysParam PARAM_blockuntilidle("blockuntilidle");    // @ 0x825CA5A4
sysParam PARAM_d3dsinglestep("d3dsinglestep");      // @ 0x825CA5B8
sysParam PARAM_multisample("multisample");          // @ 0x825CA5CC
sysParam PARAM_fpz("fpz");                          // @ 0x825CA5E0

static D3DPRESENT_PARAMETERS s_presentParameters;   // @ 0x825EB900
D3DVertexDeclaration* g_pVertexDeclaration = nullptr;  // @ 0x825EB98C  the current one
D3DVertexDeclaration* g_pQuadDeclaration = nullptr;
D3DVertexDeclaration* g_pImmediateDeclaration = nullptr;

int32_t  g_presentInterval = 1;                     // @ 0x825C901C
bool     g_bPresentsLateFrames = true;              // @ 0x826063DB
bool     g_bIsDeviceReady = true;                   // @ 0x825C9020
bool     g_bIsWidescreen = true;                    // @ 0x825C9021
bool     g_bIsFullscreen = false;                   // @ 0x825EBCA2
bool     g_unk_825EB9EC = false;                    // @ 0x825EB9EC  bit 0 of the creation flags
bool     g_unk_825C89E7 = true;                     // @ 0x825C89E7  written with g_bIsDeviceReady
int32_t  g_unk_825EBA1C = 0;                        // @ 0x825EBA1C  written only
uint32_t g_ringBufferPrimarySize = 0;               // @ 0x825C9060
uint32_t g_ringBufferSecondarySize = 0;             // @ 0x825C9064
uint32_t g_ringBufferSegmentCount = 0;              // @ 0x825EB9E4

float   g_inverseScreenWidth = 0.0f;                // @ 0x825EBD14
float   g_inverseScreenHeight = 0.0f;               // @ 0x825EBD1C
int32_t g_deviceWidth = 0;                          // @ 0x825EBD18
int32_t g_deviceHeight = 0;                         // @ 0x825EBD0C

char g_shaderLibraryPath[0x80] = "$/tune/shaders/lib";  // @ 0x825C8E58

static FXLHANDLE s_drawTechnique = 0;               // @ 0x825EBA04
static FXLHANDLE s_unlitDrawTechnique = 0;          // @ 0x825EB9E8
static FXLHANDLE s_drawSkinnedTechnique = 0;        // @ 0x825EBA14
static FXLHANDLE s_unlitDrawSkinnedTechnique = 0;   // @ 0x825EB9F0
static FXLHANDLE s_drawBlitTechnique = 0;           // @ 0x825EBA18

static FXLHANDLE s_worldVar = 0;                    // @ 0x825EBAA4
static FXLHANDLE s_worldInverseTransposeVar = 0;    // @ 0x825EBA90
static FXLHANDLE s_worldViewVar = 0;                // @ 0x825EBA94
static FXLHANDLE s_worldViewProjectionVar = 0;      // @ 0x825EBA98
static FXLHANDLE s_viewInverseVar = 0;              // @ 0x825EBAA8

// ── Vertex declarations ──────────────────────────────────────────────────────────────────────────

static const uint32_t kVertexFormats[] = {          // @ 0x825C9034  D3DDECLTYPE of a grcDataFormat
    0x2C83A4, 0x2C23A5, 0x2A23B9, 0x1A23A6, 0x182886, 0x1A2387, 0x2C235F, 0x1A2360,
};
static const uint8_t kVertexUsages[] = {0, 0, 3, 7, 6, 5, 1, 2, 10, 1, 1, 1};    // @ 0x825C9054  D3DDECLUSAGE

static const grcVertexElement kQuadElements[] = {        // @ 0x825D4B28
    {0, grcvetTransformedPosition, 0, 16, grcdsFloat3},
    {0, grcvetColor, 0, 4, grcdsColor},
    {0, grcvetTexture, 0, 8, grcdsFloat2},
};
static const grcVertexElement kImmediateElements[] = {   // @ 0x825D4B68
    {0, grcvetTransformedPosition, 0, 12, grcdsFloat3},
    {0, grcvetNormal, 0, 12, grcdsFloat3},
    {0, grcvetColor, 0, 4, grcdsColor},
    {0, grcvetTexture, 0, 8, grcdsFloat2},
};

/** grcDevice_CreateVertexDeclaration @ 0x8214F148 | size: 0x100 */
D3DVertexDeclaration* grcDevice_CreateVertexDeclaration(const grcVertexElement* pElements, int count) {
    D3DVERTEXELEMENT9 elements[64];
    int stream = 0;
    int offset = 0;
    for (int i = 0; i < count; ++i) {
        const grcVertexElement& source = pElements[i];
        if (source.m_stream != stream) {
            stream = source.m_stream;
            offset = 0;
        }
        elements[i] = {static_cast<uint16_t>(source.m_stream), static_cast<uint16_t>(offset),
                       kVertexFormats[source.m_format], 0, kVertexUsages[source.m_type],
                       static_cast<uint8_t>(source.m_channel)};
        offset += source.m_size;
    }
    elements[count < 0 ? 0 : count] = {0xFF, 0, 0xFFFFFFFF, 0, 0, 0};
    return D3DDevice_CreateVertexDeclaration(elements);
}

/** grcDevice_ReleaseVertexDeclaration @ 0x82151068 | size: 0x60 — it must not be used elsewhere any more. */
void grcDevice_ReleaseVertexDeclaration(D3DVertexDeclaration*& pDeclaration) {
    if (pDeclaration == nullptr) {
        return;
    }
    if (--pDeclaration->m_refCount == 0) {
        XMemFree(pDeclaration, 0x24800000);
    } else {
        thunk_DbgBreakPoint();
    }
    pDeclaration = nullptr;
}

// ── Start and end ────────────────────────────────────────────────────────────────────────────────

/** Releases what must have no other user. */
static void ReleaseLast(D3DResource*& pResource) {
    if (pResource != nullptr) {
        if (D3DResource_Release(pResource) != 0) {
            thunk_DbgBreakPoint();
        }
        pResource = nullptr;
    }
}

/** ReleaseSurfaces @ 0x8214F338 | size: 0xC8 */
static void ReleaseSurfaces() {
    ReleaseLast(g_pFrontBuffers[1]);
    ReleaseLast(g_pFrontBuffers[0]);
    ReleaseLast(g_pBackBufferSurface);
    ReleaseLast(g_pDepthBufferSurface);
}

/** CreateSurfaces @ 0x8214F248 | size: 0xF0 */
static void CreateSurfaces() {
    const D3DPRESENT_PARAMETERS& parameters = s_presentParameters;
    for (D3DResource*& pFrontBuffer : g_pFrontBuffers) {
        pFrontBuffer = D3DDevice_CreateTexture(parameters.m_backBufferWidth, parameters.m_backBufferHeight, 1, 1, 1,
                                               parameters.m_frontBufferFormat, 0, 3);
    }
    g_pDepthBufferSurface = D3DDevice_CreateSurface(parameters.m_backBufferWidth, parameters.m_backBufferHeight,
                                                    parameters.m_autoDepthStencilFormat, parameters.m_multiSampleType,
                                                    nullptr);
    g_pBackBufferSurface = D3DDevice_CreateSurface(parameters.m_backBufferWidth, parameters.m_backBufferHeight,
                                                   parameters.m_backBufferFormat, parameters.m_multiSampleType, nullptr);
    g_pD3DDevice->SetRenderState(D3DRS_PRESENTIMMEDIATETHRESHOLD, g_bPresentsLateFrames ? 100 : 0);
}

/** InitializeRenderConfig @ 0x8214F400 | size: 0x248 */
void InitializeRenderConfig() {
    if (PARAM_fpz.IsSet()) {
        g_depthBufferFormat = D3DFMT_D24FS8;
    }

    D3DPRESENT_PARAMETERS& parameters = s_presentParameters;
    memset(&parameters, 0, sizeof(parameters));

    static const uint32_t kMultiSampleTypes[5] = {0, 0, 1, 1, 2};    // @ 0x825D4B14  by number of samples
    int sampleCount = 0;
    PARAM_multisample.Get(sampleCount);

    parameters.m_backBufferWidth = static_cast<uint32_t>(g_screenWidth);
    parameters.m_backBufferHeight = static_cast<uint32_t>(g_screenHeight);
    parameters.m_backBufferFormat = static_cast<D3DFORMAT>(PARAM_hdr.IsSet() ? 0x1A2201BF : 0x18280186);
    parameters.m_backBufferCount = 1;
    parameters.m_multiSampleType = kMultiSampleTypes[sampleCount];
    parameters.m_multiSampleQuality = 0;
    parameters.m_swapEffect = 1;
    parameters.m_deviceWindow = 0;
    parameters.m_isWindowed = g_bIsFullscreen ? 1 : 0;
    parameters.m_autoDepthStencilFormat = static_cast<D3DFORMAT>(g_depthBufferFormat);
    parameters.m_flags = g_bIsWidescreen ? 0 : 1;
    parameters.m_refreshRate = 0;
    parameters.m_disableAutoBackBuffer = 1;
    parameters.m_disableAutoFrontBuffer = 1;
    parameters.m_presentationInterval = g_presentInterval != 0 ? static_cast<uint32_t>(g_presentInterval) : 0x80000000;
    parameters.m_frontBufferFormat = static_cast<D3DFORMAT>(0x28280106);

    g_deviceWidth = g_screenWidth;
    g_deviceHeight = g_screenHeight;
    g_inverseScreenWidth = 1.0f / static_cast<float>(g_screenWidth);
    g_inverseScreenHeight = 1.0f / static_cast<float>(g_screenHeight);

    if (g_ringBufferPrimarySize != 0 && g_ringBufferSecondarySize != 0) {
        parameters.m_ringBuffer = {0, g_ringBufferPrimarySize, 0, g_ringBufferSecondarySize, 0,
                                   g_ringBufferSegmentCount};
    }
}

/** rage_SetRenderMode @ 0x8214F9A8 | size: 0xB0 */
void rage_SetRenderMode(int32_t interval, bool presentsLateFrames) {
    g_presentInterval = PARAM_novblank.IsSet() ? 0 : interval;
    g_bPresentsLateFrames = presentsLateFrames;
    if (g_pD3DDevice == nullptr) {
        return;
    }
    ReleaseSurfaces();
    InitializeRenderConfig();
    D3DDevice* const pDevice = g_pD3DDevice;
    D3DDevice_BlockUntilIdle(pDevice);
    D3DDevice_ReleaseBuffers(pDevice);
    if (D3DDevice_ApplyPresentParameters(pDevice, &s_presentParameters) == 0) {
        D3DDevice_ReleaseBuffers(pDevice);
    }
    CreateSurfaces();
}

void grcDevice_SetNotWidescreen() {
    g_bIsWidescreen = false;
    InitializeRenderConfig();
    D3DDevice* const pDevice = g_pD3DDevice;
    D3DDevice_BlockUntilIdle(pDevice);
    D3DDevice_ReleaseBuffers(pDevice);
    if (D3DDevice_ApplyPresentParameters(pDevice, &s_presentParameters) == 0) {
        D3DDevice_ReleaseBuffers(pDevice);
    }
}

/** Inline part of the library: Direct3D_CreateDevice. */
static bool CreateDevice(uint32_t flags) {
    g_pD3DDevice = nullptr;
    D3DDevice* const pDevice = static_cast<D3DDevice*>(D3D_Allocate(sizeof(D3DDevice), 0x80));
    if (pDevice == nullptr) {
        return false;
    }
    if ((flags & 0x100) == 0 && (flags & 0x3F000000) == 0) {
        flags |= 0x4000000;
    }
    pDevice->m_creationFlags = flags;
    if (D3DDevice_Construct(pDevice, &s_presentParameters) == 0) {
        D3DDevice_Destroy(pDevice);
        return false;
    }
    g_pD3DDevice = pDevice;
    return true;
}

/** grcDevice_Init @ 0x8214F648 | size: 0x308 */
void grcDevice_Init() {
    struct {
        uint32_t m_width;
        uint32_t m_height;
        uint32_t m_unk08[10];
    } videoMode;
    XGetVideoMode(&videoMode);
    if (g_screenWidth == 1) {
        g_screenWidth = static_cast<int32_t>(videoMode.m_width);
    }
    if (g_screenHeight == 1) {
        g_screenHeight = static_cast<int32_t>(videoMode.m_height);
    }
    g_bIsFullscreen = false;
    g_unk_825EBA1C = 1;
    rage_SetRenderMode(g_presentInterval, g_bPresentsLateFrames);
    InitializeRenderConfig();

    const uint32_t flags = (g_unk_825EB9EC ? 1 : 0) | 0x1000000;
    const bool isReady = !PARAM_nohwtnl.IsSet() && CreateDevice(flags);
    g_unk_825C89E7 = isReady;
    g_bIsDeviceReady = isReady;
    if (!isReady) {
        nop_8240E6D0("Unable to create D3D device.  Try setting desktop to 32 bit color?");
    }
    CreateSurfaces();
    g_pQuadDeclaration = grcDevice_CreateVertexDeclaration(kQuadElements, 3);
    g_pImmediateDeclaration = grcDevice_CreateVertexDeclaration(kImmediateElements, 4);
    FXLCreateEffectPool(&grcEffect::s_pPool);

    char name[0xC0];
    strcpy(name, g_shaderLibraryPath);
    strcat(name, "/rage_im");
    if (!g_imEffect.Init(name)) {
        // Left over from a message that this build does not have.
        char path[0x200];
        fiAssetManager_GetFolder(&g_assetManager, path, sizeof(path) - 1);
        strcat(path, name);
    }
    s_drawTechnique = g_imEffect.LookupTechnique("draw", true);
    s_unlitDrawTechnique = g_imEffect.LookupTechnique("unlit_draw", true);
    s_drawSkinnedTechnique = g_imEffect.LookupTechnique("drawskinned", true);
    s_unlitDrawSkinnedTechnique = g_imEffect.LookupTechnique("unlit_drawskinned", true);
    s_drawBlitTechnique = g_imEffect.LookupTechnique("drawblit", true);
    g_imDiffuseTexture = g_imEffect.LookupVar("DiffuseTex", true);
    grcDevice_InitViewport();
}

/** grcDevice_InitViewport @ 0x82153ED0 | size: 0x200 */
void grcDevice_InitViewport() {
    cameraViewport* const pViewport = new cameraViewport;
    const cameraViewport::Window& window = pViewport->m_window;
    const float width = static_cast<float>(pViewport->m_width);
    const float height = static_cast<float>(pViewport->m_height);
    pViewport->SetOrtho(width * window.m_x, (window.m_width + window.m_x) * width,
                        (window.m_height + window.m_y) * height, window.m_y * height, 0.0f, 1.0f);
    g_pGrcDeviceAlt = pViewport;

    if (grcEffect::LookupGlobalVar("WorldInverse", false) != 0) {
        nop_8240E6D0("*** WorldInverse is no longer supported, please remove it [use WorldInverseTranspose instead].");
    }
    if (grcEffect::LookupGlobalVar("WorldViewInverse", false) != 0) {
        nop_8240E6D0("*** WorldViewInverse is no longer supported, please remove it [use ViewInverse and "
                     "WorldInverseTranspose instead].");
    }
    // These live in fixed registers, see game_2E80 in grc_viewport.cpp.
    s_worldVar = grcEffect::LookupGlobalVar("World", false);
    s_worldInverseTransposeVar = grcEffect::LookupGlobalVar("WorldInverseTranspose", false);
    s_worldViewVar = grcEffect::LookupGlobalVar("WorldView", false);
    s_worldViewProjectionVar = grcEffect::LookupGlobalVar("WorldViewProjection", false);
    s_viewInverseVar = grcEffect::LookupGlobalVar("ViewInverse", false);
    FXLEffectPool_E9F8(grcEffect::s_pPool, s_worldVar, 0);
    FXLEffectPool_E9F8(grcEffect::s_pPool, s_worldInverseTransposeVar, 0);
    FXLEffectPool_E9F8(grcEffect::s_pPool, s_worldViewVar, 0);
    FXLEffectPool_E9F8(grcEffect::s_pPool, s_worldViewProjectionVar, 0);
    FXLEffectPool_E9F8(grcEffect::s_pPool, s_viewInverseVar, 0);
}


static void ReleaseLast(grcRenderTarget*& pTarget) {
    if (pTarget != nullptr) {
        if (pTarget->Release() != 0) {
            thunk_DbgBreakPoint();
        }
        pTarget = nullptr;
    }
}

/** grcDevice_shutdown @ 0x8214FA58 | size: 0x1D4 */
void grcDevice_shutdown() {
    g_grcLightColorVar = 0;
    if (g_pVertexDeclaration != nullptr) {
        g_pVertexDeclaration = nullptr;
        D3DDevice_SetVertexDeclaration(g_pD3DDevice, nullptr);
    }
    g_imEffect.Shutdown();
    grcDevice_shutdownAlt();
    if (grcEffect::s_pPool != nullptr) {
        FXLEffectPool_Release(grcEffect::s_pPool);
        grcEffect::s_pPool = nullptr;
    }
    grcDevice_ReleaseVertexDeclaration(g_pQuadDeclaration);
    grcDevice_ReleaseVertexDeclaration(g_pImmediateDeclaration);
    for (int i = 0; i < 2; ++i) {
        ReleaseLast(g_pTiledColorSurfaces[i]);
        ReleaseLast(g_pTiledDepthSurfaces[i]);
    }
    ReleaseSurfaces();

    if (g_pD3DDevice != nullptr) {
        // Inline part of the library: the release of the device.
        if (g_pD3DDevice->m_refCount == 1) {
            D3DDevice_Shutdown(g_pD3DDevice);
            XMemFree(reinterpret_cast<void**>(g_pD3DDevice)[-1], 0x24800000);
        } else if (--g_pD3DDevice->m_refCount != 0) {
            thunk_DbgBreakPoint();
        }
        g_pD3DDevice = nullptr;
    }
}

/** grcDevice_shutdownAlt @ 0x821540D0 | size: 0x58 */
void grcDevice_shutdownAlt() {
    delete static_cast<cameraViewport*>(g_pGrcDeviceAlt);
    g_pGrcDeviceAlt = nullptr;
}

// ── Frames ───────────────────────────────────────────────────────────────────────────────────────

/** grcDevice_BeginFrame @ 0x8214FC30 | size: 0x60 */
void grcDevice_BeginFrame() {
    g_pVertexDeclaration = nullptr;
    D3DDevice_SetRenderTarget(g_pD3DDevice, 0, g_pBackBufferSurface);
    D3DDevice_SetDepthStencilSurface(g_pD3DDevice, g_pDepthBufferSurface);
    grcState_Reset();
}

/** 0xAARRGGBB to red, green, blue, alpha */
static void UnpackColor(uint32_t argb, float (&color)[4]) {
    const float kScale = 0.003921569f;
    color[0] = static_cast<float>((argb >> 16) & 0xFF) * kScale;
    color[1] = static_cast<float>((argb >> 8) & 0xFF) * kScale;
    color[2] = static_cast<float>(argb & 0xFF) * kScale;
    color[3] = static_cast<float>(argb >> 24) * kScale;
}

/** grcDevice_EndFrame @ 0x8214FC90 | size: 0x370 */
void grcDevice_EndFrame(const grcResolveFlags* pClearFlags) {
    ++g_grcFrameCounter;

    // Nothing may stay in use between two frames.
    D3DDevice* const pDevice = g_pD3DDevice;
    pDevice->Unbind(pDevice->m_pIndices);
    for (int stream = 0; stream < 4; ++stream) {
        pDevice->Unbind(pDevice->m_aStreams[stream].m_pBuffer);
        pDevice->m_aStreams[stream].m_offset = 0;
        pDevice->m_aStreamStrides[stream] = 0;
    }
    grcBindImmediateTechnique(&g_imEffect, 0);

    D3DResource* const pFrontBuffer = g_pFrontBuffers[g_frontBufferIndex];
    if (pClearFlags != nullptr) {
        const uint32_t kClearAll = 0x300;
        float color[4];
        UnpackColor(pClearFlags->m_color, color);
        D3DDevice_Resolve(pDevice, kClearAll, nullptr, pFrontBuffer, nullptr, 0, 0, color,
                          IsDepthReversed() ? 1.0f - pClearFlags->m_depth : pClearFlags->m_depth,
                          pClearFlags->m_stencil, nullptr);
    } else {
        D3DDevice_Resolve(pDevice, 0, nullptr, pFrontBuffer, nullptr, 0, 0, nullptr, IsDepthReversed() ? 1.0f : 0.0f, 0,
                          nullptr);
    }
    D3DDevice_SynchronizeToPresentationInterval(pDevice);
    D3DDevice_Swap(pDevice, pFrontBuffer, nullptr);
    hostWindow_PollAndSwap();
    g_frontBufferIndex = g_frontBufferIndex == 0 ? 1 : 0;
    if (PARAM_blockuntilidle.IsSet()) {
        D3DDevice_BlockUntilIdle(pDevice);
    }
}

/** grcClear @ 0x8214F088 | size: 0xC0 */
void grcClear(bool clearColor, uint32_t color, bool clearDepth, float /*depth*/, uint32_t stencil) {
    const uint32_t kColor = 0xF;
    const uint32_t kDepthAndStencil = 0x30;
    float components[4];
    UnpackColor(color, components);
    // The original gives the library 0 for the stencil value, whatever it is asked for.
    static_cast<void>(stencil);
    D3DDevice_Clear(g_pD3DDevice, (clearColor ? kColor : 0) | (clearDepth ? kDepthAndStencil : 0), nullptr, components,
                    IsDepthReversed() ? 0.0f : 1.0f, 0);
}

/** grcDevice_GetDeviceDepth @ 0x8214EAE8 | size: 0x28 */
float grcDevice_GetDeviceDepth(float depth) {
    return IsDepthReversed() ? 1.0f - depth : depth;
}

/** grcDevice_SetViewport @ 0x8214EB10 | size: 0x130 */
void grcDevice_SetViewport(const cameraViewport::Window& window) {
    const float width = static_cast<float>(g_screenWidth);
    const float height = static_cast<float>(g_screenHeight);
    D3DVIEWPORT9 viewport;
    viewport.m_x = static_cast<uint32_t>(static_cast<int32_t>(width * window.m_x));
    viewport.m_y = static_cast<uint32_t>(static_cast<int32_t>(window.m_y * height));
    viewport.m_width = static_cast<uint32_t>(static_cast<int32_t>(window.m_width * width));
    viewport.m_height = static_cast<uint32_t>(static_cast<int32_t>(window.m_height * height));
    viewport.m_minZ = IsDepthReversed() ? 1.0f - window.m_minZ : window.m_minZ;
    viewport.m_maxZ = IsDepthReversed() ? 1.0f - window.m_maxZ : window.m_maxZ;
    D3DDevice_SetViewport(g_pD3DDevice, &viewport);
}

static uint32_t s_clipPlaneEnable = 0;      // @ 0x825EBA10
static FXLConstant s_clipPlanes[6] = {};    // @ 0x82617E00  in world space

/** grcDevice_SetClipPlaneEnable @ 0x821503A8 | size: 0x50 */
uint32_t grcDevice_SetClipPlaneEnable(uint32_t planes) {
    const uint32_t oldPlanes = s_clipPlaneEnable;
    s_clipPlaneEnable = planes;
    g_pD3DDevice->SetRenderState(D3DRS_CLIPPLANEENABLE, planes);
    return oldPlanes;
}

/** grcDevice_SetClipPlane @ 0x821503F8 | size: 0x108 — the device wants the plane after the projection. */
void grcDevice_SetClipPlane(int index, const FXLConstant& plane) {
    s_clipPlanes[index] = plane;

    const cameraMatrix44& matrix = static_cast<cameraViewport*>(g_pHudOverlay)->m_worldViewProjection;
    alignas(16) float transposed[4][4];
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            transposed[row][column] = matrix.m[column][row];
        }
    }
    alignas(16) float inverse[4][4];
    phMat44_Inverse(reinterpret_cast<phMat44*>(inverse), reinterpret_cast<const phMat44*>(transposed));
    FXLConstant devicePlane;
    for (int column = 0; column < 4; ++column) {
        devicePlane.f[column] = plane.f[0] * inverse[0][column] + plane.f[1] * inverse[1][column] +
                                plane.f[2] * inverse[2][column] + plane.f[3] * inverse[3][column];
    }
    D3DDevice_SetClipPlane(g_pD3DDevice, static_cast<uint32_t>(index), devicePlane.f);
}

// ── Drawing without a model ──────────────────────────────────────────────────────────────────────

/** grcBindImmediateTechnique @ 0x8214F950 | size: 0x58 */
void grcBindImmediateTechnique(bool isLit, bool isSkinned) {
    const FXLHANDLE technique = isLit ? (isSkinned ? s_drawSkinnedTechnique : s_drawTechnique)
                                      : (isSkinned ? s_unlitDrawSkinnedTechnique : s_unlitDrawTechnique);
    grcBindImmediateTechnique(&g_imEffect, technique);
}

/** grcDevice_SetRenderState @ 0x8215B060 | size: 0x88 */
void grcDevice_SetRenderState(int state, uint32_t value) {
    const uint32_t type = g_renderStateOffsets[state];
    g_pD3DDevice->SetRenderState(type, value);
    SetRenderStateDefault(type, value);
}

/** grcBeginScreenSpace @ 0x82150000 | size: 0x78 */
void grcBeginScreenSpace() {
    if (++g_num2DPasses != 1) {
        return;
    }
    g_pD3DDevice->SetRenderState(D3DRS_VIEWPORTENABLE, 0);
    if (g_pActiveShader == nullptr) {
        grcBindImmediateTechnique(&g_imEffect, s_drawBlitTechnique);
    }
}

/** Inlined in the original. */
void grcEndScreenSpace() {
    if (--g_num2DPasses == 0) {
        g_pD3DDevice->SetRenderState(D3DRS_VIEWPORTENABLE, 1);
    }
}

/** grcDrawSingleQuadf @ 0x821501E8 | size: 0x1C0 */
void grcDrawSingleQuadf(float x1, float y1, float x2, float y2, float z, float u1, float v1, float u2, float v2,
                        const grcColor32& color) {
    struct Vertex {
        float    m_x, m_y, m_z, m_w;
        uint32_t m_color;
        float    m_u, m_v;
    };
    const uint32_t kRectangleList = 8;    // the device adds the fourth corner

    grcDevice_SetVertexDeclaration(g_pQuadDeclaration);
    grcState_FlushIfNeeded();
    grcBeginScreenSpace();
    if (void* const pMemory = D3DDevice_BeginVertices(g_pD3DDevice, kRectangleList, 3, sizeof(Vertex))) {
        Vertex* const pVertices = static_cast<Vertex*>(pMemory);
        const float depth = IsDepthReversed() ? 1.0f - z : z;
        pVertices[0] = {x1, y1, depth, 1.0f, color.m_argb, u1, v1};
        pVertices[1] = {x2, y1, depth, 1.0f, color.m_argb, u2, v1};
        pVertices[2] = {x1, y2, depth, 1.0f, color.m_argb, u1, v2};
        g_pD3DDevice->EndVertices();
    }
    grcEndScreenSpace();
}

/** grcBlit @ 0x82150078 | size: 0x170 */
void grcBlit(int x1, int y1, int x2, int y2, float z, int /*u1*/, int /*v1*/, int u2, int v2, const grcColor32& color) {
    float inverseWidth = 0.0f;
    float inverseHeight = 0.0f;
    if (const grcTexture* const pTexture = g_grcTextureStages[0].m_pTexture) {
        inverseWidth = 1.0f / static_cast<float>(pTexture->GetWidth());
        inverseHeight = 1.0f / static_cast<float>(pTexture->GetHeight());
    }
    // Half a pixel, because the device puts the centre of a pixel at whole numbers.
    grcDrawSingleQuadf(static_cast<float>(x1) - 0.5f, static_cast<float>(y1) - 0.5f, static_cast<float>(x2) - 0.5f,
                       static_cast<float>(y2) - 0.5f, z, inverseWidth * 0.0f, inverseHeight * 0.0f,
                       static_cast<float>(u2) * inverseWidth, static_cast<float>(v2) * inverseHeight, color);
}
