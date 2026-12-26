/**
 * grc_device.hpp — The graphics device: start, frames, and drawing without a model
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/camera/camera_viewport.hpp"
#include "graphics/d3d_device.hpp"
#include "graphics/grc_effect.hpp"
#include "graphics/grc_state.hpp"

struct grcResolveFlags;

extern int32_t g_screenWidth;  // @ 0x825C9014
extern int32_t g_screenHeight;  // @ 0x825C9018

extern int32_t g_grcFrameCounter;  // @ 0x825C9010

/** Colour as the device wants it: 0xAARRGGBB. */
struct grcColor32 {
    uint32_t m_argb;
};

/** What an element of a vertex is. */
enum grcVertexElementType {
    grcvetTransformedPosition = 0,
    grcvetPosition = 1,
    grcvetNormal = 2,
    grcvetBinormal = 3,
    grcvetTangent = 4,
    grcvetTexture = 5,
    grcvetBlendWeights = 6,
    grcvetBlendIndices = 7,
    grcvetColor = 8,
};

enum grcDataFormat {
    grcdsFloat = 0,
    grcdsFloat2 = 1,
    grcdsFloat3 = 2,
    grcdsFloat4 = 3,
    grcdsColor = 4,
    grcdsUbyte4 = 5,
    grcdsHalf2 = 6,
    grcdsHalf4 = 7,
};

struct grcVertexElement {
    int32_t m_stream;    // +0x00
    int32_t m_type;      // +0x04  grcVertexElementType
    int32_t m_channel;   // +0x08
    int32_t m_size;      // +0x0C  in bytes
    int32_t m_format;    // +0x10  grcDataFormat
};

/** Up to 63 elements, those of a stream together. @ 0x8214F148 */
D3DVertexDeclaration* grcDevice_CreateVertexDeclaration(const grcVertexElement* pElements, int count);
/** @ 0x82151068 */
void grcDevice_ReleaseVertexDeclaration(D3DVertexDeclaration*& pDeclaration);
/** Does nothing if it is the current one. Inlined in the original. */
extern D3DVertexDeclaration* g_pVertexDeclaration;    // @ 0x825EB98C  the current one
inline void grcDevice_SetVertexDeclaration(D3DVertexDeclaration* pDeclaration) {
    if (pDeclaration != g_pVertexDeclaration) {
        g_pVertexDeclaration = pDeclaration;
        D3DDevice_SetVertexDeclaration(g_pD3DDevice, pDeclaration);
    }
}

extern D3DVertexDeclaration* g_pQuadDeclaration;       // @ 0x825EB9F8  position with w, colour, texture coordinates
extern D3DVertexDeclaration* g_pImmediateDeclaration;  // @ 0x825EBA00  the same with a normal, for grcBegin

// ── Start and end ────────────────────────────────────────────────────────────────────────────────

extern "C" {
/** Creates the device and what every program needs. @ 0x8214F648 */
void grcDevice_Init();
void grcDevice_shutdown();                             // @ 0x8214FA58
/** Creates the viewport that is used when nothing else is, and looks up the matrix parameters. @ 0x82153ED0 */
void grcDevice_InitViewport();
void grcDevice_shutdownAlt();                          // @ 0x821540D0
/** Fills in the parameters for creating or resetting the device. @ 0x8214F400 */
void InitializeRenderConfig();
/** interval: D3DPRESENT_INTERVAL value, 0 = as fast as possible. Resets the device if there is one. @ 0x8214F9A8 */
void rage_SetRenderMode(int32_t interval, bool presentsLateFrames);
/** Tells the device that the display is not wide. Inlined in shShell::Start. */
void grcDevice_SetNotWidescreen();
}

// ── Frames ───────────────────────────────────────────────────────────────────────────────────────

void grcDevice_BeginFrame();                           // @ 0x8214FC30
/** The code of grcDevice_BeginFrame, for places where the original has it inline. */
inline void grcDevice_BeginFrameInline() {
    g_pVertexDeclaration = nullptr;
    D3DDevice_SetRenderTarget(g_pD3DDevice, 0, g_pBackBufferSurface);
    D3DDevice_SetDepthStencilSurface(g_pD3DDevice, g_pDepthBufferSurface);
    grcState_Reset();
}
/** Shows the frame, and clears the back buffer if there are flags. @ 0x8214FC90 */
void grcDevice_EndFrame(const grcResolveFlags* pClearFlags);
/** Clears the colour, or depth and stencil. depth is not read: it is always 1. @ 0x8214F088 */
void grcClear(bool clearColor, uint32_t color, bool clearDepth, float depth, uint32_t stencil);

void grcDevice_SetViewport(const cameraViewport::Window& window);              // @ 0x8214EB10
/** depth, or 1 - depth if the depth buffer is reversed. @ 0x8214EAE8 */
float grcDevice_GetDeviceDepth(float depth);

/**
 * Sets a state of the device at once, and makes the value the default. `state` is an index into
 * g_renderStateOffsets, not a grcStateId: 0 depth test, 1 fill mode, 2 depth write, 3 alpha test, 4 and 5 blend
 * factors, 6 cull mode, 7 depth function, 19 color write ... @ 0x8215B060
 */
void grcDevice_SetRenderState(int state, uint32_t value);

/** One bit per plane. Returns the old value. @ 0x821503A8 */
uint32_t grcDevice_SetClipPlaneEnable(uint32_t planes);
/** Plane in world space: normal and distance. @ 0x821503F8 */
void grcDevice_SetClipPlane(int index, const FXLConstant& plane);

// ── Drawing without a model ──────────────────────────────────────────────────────────────────────

/** Makes one of the "draw" techniques of g_imEffect active. @ 0x8214F950 */
void grcBindImmediateTechnique(bool isLit, bool isSkinned);

/** Positions are pixels from here on, until the counterpart. @ 0x82150000 */
void grcBeginScreenSpace();
void grcEndScreenSpace();

/** Rectangle in pixels with the current texture. @ 0x821501E8 */
void grcDrawSingleQuadf(float x1, float y1, float x2, float y2, float z, float u1, float v1, float u2, float v2,
                        const grcColor32& color);
/** The same with texture coordinates in texels. u1 and v1 are not read: they are 0. @ 0x82150078 */
void grcBlit(int x1, int y1, int x2, int y2, float z, int u1, int v1, int u2, int v2, const grcColor32& color);
