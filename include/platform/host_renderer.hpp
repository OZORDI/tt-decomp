/**
 * host_renderer.hpp — what the host's Direct3D device asks of the graphics system
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. src/platform/d3d_device.cpp keeps the state of the device as on the console and hands it
 * over with each drawing call. Implementations: src/platform/apple (Metal), src/platform/opengl.
 *
 * The numbers in render and sampler states, formats and vertex types are those of the console, see graphics/d3d_device.hpp.
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "graphics/d3d_device.hpp"

/** Everything that a drawing call depends on. It belongs to the caller and is only read during the call. */
struct hostDrawState {
    struct Stream {
        uint32_t m_address;    // 0 = none
        uint32_t m_stride;     // in bytes
        uint32_t m_size;       // in bytes, from m_address on. Behind its end the console's graphics chip reads zeros.
    };

    D3DResource* const*      m_ppRenderTargets;       // 4
    D3DResource*             m_pDepthStencil;
    D3DVIEWPORT9             m_viewport;
    uint32_t                 m_vertexShader;          // from hostRenderer_AddShader; 0 = none
    uint32_t                 m_pixelShader;
    const D3DVERTEXELEMENT9* m_pVertexElements;
    uint32_t                 m_vertexElementCount;
    Stream                   m_streams[16];
    uint32_t                 m_indexAddress;
    bool                     m_hasLongIndices;        // 32 bits
    D3DResource* const*      m_ppTextures;            // 26
    const uint32_t*          m_pRenderStates;         // 97, by D3DRENDERSTATETYPE / 4
    const uint32_t         (*m_pSamplerStates)[20];   // 26, by D3DSAMPLERSTATETYPE / 4
    const float            (*m_pVertexConstants)[4];  // 256
    const float            (*m_pPixelConstants)[4];   // 256
    bool                     m_hasNewVertexConstants;  // since the last call
    bool                     m_hasNewPixelConstants;
    const float            (*m_pClipPlanes)[4];       // 6, after the projection
    uint32_t                 m_booleans;              // bits 0-15 of the vertex shader, 16-31 of the pixel shader
};

struct hostRect {
    int32_t m_left, m_top, m_right, m_bottom;
};

/** Finds the host's version of a shader. The data are those of the console and stay valid. Returns its number, not 0. */
uint32_t hostRenderer_AddShader(const void* pContainer, size_t size);

void     hostRenderer_DrawIndexed(const hostDrawState& state, uint32_t primitiveType, int32_t baseVertex,
                                  uint32_t firstIndex, uint32_t indexCount);
/** The caller writes the vertices afterwards, before any other call. */
void*    hostRenderer_DrawVertices(const hostDrawState& state, uint32_t primitiveType, uint32_t count, uint32_t stride);
/** colorMask: bits 0-3 as in D3DRS_COLORWRITEENABLE. */
void     hostRenderer_Clear(const hostDrawState& state, const hostRect& rect, uint32_t colorMask, bool clearsDepth,
                            bool clearsStencil, const float* pColor, float depth, uint32_t stencil);
/** Copies a target to a level and face of a texture. source: 0-3 a render target, 4 the depth. pRect: null = everything. */
void     hostRenderer_Resolve(const hostDrawState& state, uint32_t source, const hostRect* pRect, D3DResource* pTexture,
                              int32_t destinationX, int32_t destinationY, uint32_t level, uint32_t face);

/** Until the next call with 0, 0 all targets are this large: the host does not need to draw in strips. */
void     hostRenderer_SetTiledSize(uint32_t width, uint32_t height);

/** Shows a texture that was the destination of a resolve, and begins the next frame. */
void     hostRenderer_Present(D3DResource* pFrontBuffer);

/** The brightness curves of the screen, 256 values each. They change everything that is shown from the next picture on. */
void     hostRenderer_SetGammaRamp(const uint16_t* pRed, const uint16_t* pGreen, const uint16_t* pBlue);

/** So many pictures of the game per second can be seen at most; 0 = the renderer waits for the screen by itself or never. */
double   hostRenderer_GetHighestFrameRate();

/** Number of the picture that was shown last, as in TT_PICTURES. Any thread. */
uint32_t hostRenderer_GetPictureNumber();

/** This thread has done with drawing. The next one that draws can be another. */
void     hostRenderer_ReleaseThread();

/** The memory of a resource has changed, or belongs to another resource now. */
void     hostRenderer_ForgetTexture(const D3DResource* pTexture);

/** Every command has a fence: the value at its time. Values are never 0. */
uint32_t hostRenderer_GetCurrentFence();
/** Returns when the graphics chip has finished all commands of this fence. */
void     hostRenderer_WaitForFence(uint32_t fence);
