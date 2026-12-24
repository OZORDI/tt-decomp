/**
 * grc_tiling.cpp — Drawing with multisampling: the picture is drawn in horizontal strips
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "graphics/grc_tiling.hpp"

#include "graphics/d3d_device.hpp"
#include "graphics/grc_device.hpp"
#include "graphics/grc_state.hpp"
#include "rage/sys_param.hpp"

extern "C" void rage_DebugLog(const char* format, ...);    // @ 0x8240E6D0  debug log, empty in this build
extern sysParam PARAM_hdr;                                // @ 0x825CA554

struct D3DRECT {
    int32_t m_left;
    int32_t m_top;
    int32_t m_right;
    int32_t m_bottom;
};
struct D3DPOINT {
    int32_t m_x;
    int32_t m_y;
};
extern "C" {
/** Commands from here on are only for the tiles of a mask; two bits for each. */
void D3DDevice_SetPredication(D3DDevice* pDevice, uint32_t mask);                                 // @ 0x8235BF00
void D3DDevice_BeginTiling(D3DDevice* pDevice, uint32_t flags, uint32_t count, const D3DRECT* pRects,
                           const float* pClearColor, float clearZ, uint32_t clearStencil);        // @ 0x8235C038
void D3DDevice_EndTiling(D3DDevice* pDevice, uint32_t flags, const D3DRECT* pRects, D3DResource* pTexture,
                         const float* pClearColor, float clearZ, uint32_t clearStencil, const void* pParameters);  // @ 0x8235C460
}
enum : uint32_t {
    kSkipFirstTileClear = 1,        // for BeginTiling
    kResolveDepth = 0x14,           // for Resolve: the depth buffer, first sample
    kResolveClearColor = 0x100,
    kResolveClearDepth = 0x200,
};

static const int kMaxTiles = 5;
static const int kSurfaceKinds = 2;

static D3DRECT s_tileRects[kMaxTiles];                                     // @ 0x825EB990
static uint32_t s_tilingFlags;                                             // @ 0x825EB9FC  always 0
static int32_t s_tiledMultiSample[kSurfaceKinds] = {-1, -1};               // @ 0x825C9024
static int32_t s_tileCount = -1;                                           // @ 0x825C9068  -1 = not in tiled rendering
static const int32_t s_tileOrder[kMaxTiles] = {0, 1, 2, 3, 4};             // @ 0x825C906C
static grcResolveFlags s_tileClearFlags = {true, true, 0xFF000000, 1.0f, 0};  // @ 0x825CA5F4
grcRenderTarget* g_pTiledColorSurfaces[kSurfaceKinds] = {};                // @ 0x826063E8
grcRenderTarget* g_pTiledDepthSurfaces[kSurfaceKinds] = {};                // @ 0x826063F0
static grcRenderTarget* s_pTiledColor;                                     // @ 0x826063F8
static grcRenderTarget* s_pTiledDepth;                                     // @ 0x826063FC

static void UnpackColor(float (&color)[4], uint32_t argb) {
    const float kInverse255 = 0.003921569f;
    color[0] = static_cast<float>(argb >> 16 & 0xFF) * kInverse255;
    color[1] = static_cast<float>(argb >> 8 & 0xFF) * kInverse255;
    color[2] = static_cast<float>(argb & 0xFF) * kInverse255;
    color[3] = static_cast<float>(argb >> 24) * kInverse255;
}

/** The surface for one tile of this size, in a colour or depth version. */
static grcRenderTarget* CreateTileSurface(bool isDepth, int width, int height, int multiSample,
                                          grcRenderTarget* pPrevious) {
    grcRenderTargetParams params;
    params.m_bFloat = false;
    params.m_multiSample = static_cast<uint8_t>(multiSample);
    params.m_bHasTexture = false;
    params.m_bHasSurface = true;
    params.m_bHierarchicalZ = true;
    params.m_bPlaceAfter = true;
    params.m_pPrevious = static_cast<grcRenderTargetXenon*>(static_cast<void*>(pPrevious));
    if (isDepth) {
        params.m_format = 0;
        return g_pGrcTextureFactory->CreateRenderTarget("m_DepthBuffer", grcRenderTarget::kDepthBuffer, width, height,
                                                        32, &params);
    }
    params.m_format = PARAM_hdr.IsSet() ? 5 : 2;
    return g_pGrcTextureFactory->CreateRenderTarget("m_ShadowComposite", grcRenderTarget::kPermanent, width, height, 32,
                                                    &params);
}

/** grcDevice_BeginTiledRendering @ 0x82150500 | size: 0x538 */
void grcDevice_BeginTiledRendering(grcRenderTarget* pColor, grcRenderTarget* pDepth, const grcResolveFlags* pClearFlags,
                                   int multiSample, int /*unused*/, int overlap) {
    if (pClearFlags != nullptr) {
        s_tileClearFlags = *pClearFlags;
    } else {
        s_tileClearFlags.m_color = 0xFF000000;
        s_tileClearFlags.m_depth = 1.0f;
        s_tileClearFlags.m_stencil = 0;
    }
    s_tilingFlags = 0;

    int width;
    int height;
    if (pColor != nullptr) {
        width = pColor->GetWidth();
        height = pColor->GetHeight();
    } else {
        width = g_screenWidth;
        height = g_screenHeight;
    }

    // The fast memory has blocks of 80 x 16 samples; colour and depth can use 1024 of them each.
    const int blockWidth = multiSample <= 1 || multiSample == 2 ? 80 : 40;
    const int blockHeight = multiSample <= 1 ? 16 : 8;
    const int surfaceWidth = static_cast<int>(static_cast<uint32_t>(width + 159) / 160 * 160);
    const int maxHeight = (blockHeight * 1024 / (surfaceWidth / blockWidth)) & ~31;
    s_tileCount = (maxHeight - overlap * 2 + height - 1) / (maxHeight - overlap);
    const int surfaceHeight = (maxHeight + 31) & ~31;

    // Up to two kinds of surfaces are kept.
    int kind = 0;
    for (; kind < kSurfaceKinds; ++kind) {
        if (g_pTiledColorSurfaces[kind] == nullptr) {
            rage_DebugLog("TileCount = %d (%d x %d -> %d x %d)", s_tileCount, width, height, surfaceWidth,
                          surfaceHeight);
            g_pTiledDepthSurfaces[kind] = CreateTileSurface(true, surfaceWidth, surfaceHeight, multiSample, nullptr);
            g_pTiledColorSurfaces[kind] = CreateTileSurface(false, surfaceWidth, surfaceHeight, multiSample,
                                                            g_pTiledDepthSurfaces[kind]);
            s_tiledMultiSample[kind] = multiSample;
            break;
        }
        if (s_tiledMultiSample[kind] == multiSample && g_pTiledColorSurfaces[kind]->GetWidth() == surfaceWidth &&
            g_pTiledColorSurfaces[kind]->GetHeight() == surfaceHeight) {
            break;
        }
    }
    if (kind >= kSurfaceKinds) {
        // The original goes on and reads behind the arrays.
        rage_DebugLog("Error: grcDevice::BeginTiledRendering() - More than %d different tiled rendering "
                      "sizes have been used!", kSurfaceKinds);
    }

    s_pTiledColor = pColor;
    s_pTiledDepth = pDepth;
    const int step = surfaceHeight - overlap;
    for (int i = 0; i < s_tileCount; ++i) {
        const int tile = s_tileOrder[i];
        D3DRECT& rect = s_tileRects[i];
        rect.m_left = 0;
        rect.m_right = width;
        rect.m_top = step * tile;
        const int bottom = (tile + 1) * step + overlap;
        rect.m_bottom = height < bottom ? height : bottom;
    }

    // Setting the render target changes the viewport.
    const D3DVIEWPORT9 viewport = g_pD3DDevice->m_viewport;
    g_pGrcTextureFactory->LockRenderTarget(0, g_pTiledColorSurfaces[kind], g_pTiledDepthSurfaces[kind], 0, true);
    g_screenWidth = width;
    g_screenHeight = height;
    D3DDevice_SetViewport(g_pD3DDevice, &viewport);

    float clearColor[4];
    UnpackColor(clearColor, s_tileClearFlags.m_color);
    const float clearDepth = grcDevice_GetDeviceDepth(s_tileClearFlags.m_depth);
    const bool clears = pClearFlags != nullptr && (pClearFlags->m_bClearColor || pClearFlags->m_bClearDepth);
    D3DDevice_BeginTiling(g_pD3DDevice, clears ? 0 : kSkipFirstTileClear, s_tileCount, s_tileRects, clearColor,
                          clearDepth, s_tileClearFlags.m_stencil);
    D3DDevice_SetPredication(g_pD3DDevice, 0);
    D3DDevice_SetViewport(g_pD3DDevice, &viewport);
}

/** grcDevice_EndTiledRendering @ 0x82150A38 | size: 0x3F0 */
void grcDevice_EndTiledRendering() {
    for (int i = 0; i < s_tileCount; ++i) {
        const D3DRECT& rect = s_tileRects[i];
        D3DDevice_SetPredication(g_pD3DDevice, 3u << i * 2);
        const D3DPOINT position = {rect.m_left, rect.m_top};
        float clearColor[4];
        UnpackColor(clearColor, s_tileClearFlags.m_color);

        if (s_pTiledDepth != nullptr) {
            const float clearDepth = grcDevice_GetDeviceDepth(s_tileClearFlags.m_depth);
            D3DDevice_Resolve(g_pD3DDevice, kResolveDepth, &rect, s_pTiledDepth->GetTexturePtr(), &position, 0, 0,
                              clearColor, clearDepth, s_tileClearFlags.m_stencil, nullptr);
        }

        D3DResource* pTexture;
        if (s_pTiledColor != nullptr) {
            pTexture = s_pTiledColor->GetTexturePtr();
        } else {
            pTexture = const_cast<grcTexture*>(g_pGrcTextureFactory->GetBackBuffer(false))->GetTexturePtr();
        }
        uint32_t flags = s_tileClearFlags.m_bClearColor ? kResolveClearColor : 0;
        if (s_tileClearFlags.m_bClearDepth) {
            flags |= kResolveClearDepth;
        }
        D3DDevice_Resolve(g_pD3DDevice, flags, &rect, pTexture, &position, 0, 0, clearColor,
                          grcDevice_GetDeviceDepth(s_tileClearFlags.m_depth), s_tileClearFlags.m_stencil, nullptr);
    }
    D3DDevice_SetPredication(g_pD3DDevice, 0);
    D3DDevice_EndTiling(g_pD3DDevice, 0, nullptr, nullptr, nullptr, 1.0f, 0, nullptr);
    g_pGrcTextureFactory->UnlockRenderTarget(0, nullptr);

    if (s_pTiledColor == nullptr && (s_tilingFlags & 2) == 0) {
        grcSetState(grcsAlphaTest, 0);
        grcSetState(grcsAlphaBlend, 0);
        grcSetState(grcsDepthTest, 0);
        grcSetTexture(const_cast<grcTexture*>(g_pGrcTextureFactory->GetBackBuffer(false)));
        grcBlit(0, 0, g_screenWidth, g_screenHeight, 0.0f, 0, 0, g_screenWidth, g_screenHeight,
                grcColor32{0xFFFFFFFF});
        grcSetState(grcsAlphaTest, 1);
        grcSetState(grcsAlphaBlend, 1);
        grcSetState(grcsDepthTest, 1);
    }
    s_tileCount = -1;
}

/** grcDevice_CopySurfaces @ 0x82150E28 | size: 0x240 */
void grcDevice_CopySurfaces(grcRenderTarget* pColor, grcRenderTarget* pDepth) {
    // The original passes a clear colour that it has not set; without the flag it is not used.
    float clearColor[4];
    if (s_tileCount > 0) {
        for (int i = 0; i < s_tileCount; ++i) {
            const D3DRECT& rect = s_tileRects[i];
            D3DDevice_SetPredication(g_pD3DDevice, 3u << i * 2);
            const D3DPOINT position = {rect.m_left, rect.m_top};
            if (pDepth != nullptr) {
                D3DDevice_Resolve(g_pD3DDevice, kResolveDepth, &rect, pDepth->GetTexturePtr(), &position, 0, 0, nullptr,
                                  0.0f, 0, nullptr);
            }
            if (pColor != nullptr) {
                const float clearDepth = grcDevice_GetDeviceDepth(s_tileClearFlags.m_depth);
                D3DDevice_Resolve(g_pD3DDevice, 0, &rect, pColor->GetTexturePtr(), &position, 0, 0, clearColor,
                                  clearDepth, s_tileClearFlags.m_stencil, nullptr);
            }
        }
        D3DDevice_SetPredication(g_pD3DDevice, 0);
        return;
    }
    if (pDepth != nullptr) {
        D3DDevice_Resolve(g_pD3DDevice, kResolveDepth, nullptr, pDepth->GetTexturePtr(), nullptr, 0, 0, nullptr, 0.0f,
                          0, nullptr);
    }
    if (pColor != nullptr) {
        const float clearDepth = grcDevice_GetDeviceDepth(s_tileClearFlags.m_depth);
        D3DDevice_Resolve(g_pD3DDevice, 0, nullptr, pColor->GetTexturePtr(), nullptr, 0, 0, clearColor, clearDepth,
                          s_tileClearFlags.m_stencil, nullptr);
    }
}
