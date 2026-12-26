/**
 * host_renderer.cpp — no renderer yet for the systems other than Apple's
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Every function whose work would be visible says so once on the error output. There is no
 * graphics chip that works behind the game's back, so a fence has always been reached.
 */
#include "platform/platform.h"

#if TT_PLATFORM_DESKTOP

#include "platform/host_log.h"
#include "platform/host_renderer.hpp"

#include <vector>

uint32_t hostRenderer_AddShader(const void* /*pContainer*/, size_t /*size*/) {
    HOST_NOT_IMPLEMENTED("shaders");
    return 1;
}

void hostRenderer_DrawIndexed(const hostDrawState& /*state*/, uint32_t /*primitiveType*/, int32_t /*baseVertex*/,
                              uint32_t /*firstIndex*/, uint32_t /*indexCount*/) {
    HOST_NOT_IMPLEMENTED("drawing with an index buffer");
}

void* hostRenderer_DrawVertices(const hostDrawState& /*state*/, uint32_t /*primitiveType*/, uint32_t count,
                                uint32_t stride) {
    HOST_NOT_IMPLEMENTED("drawing of vertices that are written now");
    static std::vector<unsigned char> s_vertices;
    s_vertices.resize(static_cast<size_t>(count) * stride + 1);
    return s_vertices.data();
}

void hostRenderer_Clear(const hostDrawState& /*state*/, const hostRect& /*rect*/, uint32_t /*colorMask*/,
                        bool /*clearsDepth*/, bool /*clearsStencil*/, const float* /*pColor*/, float /*depth*/,
                        uint32_t /*stencil*/) {
    HOST_NOT_IMPLEMENTED("clearing of the targets");
}

void hostRenderer_Resolve(const hostDrawState& /*state*/, uint32_t /*source*/, const hostRect* /*pRect*/,
                          D3DResource* /*pTexture*/, int32_t /*destinationX*/, int32_t /*destinationY*/,
                          uint32_t /*level*/, uint32_t /*face*/) {
    HOST_NOT_IMPLEMENTED("copies of the targets to textures");
}

void hostRenderer_SetTiledSize(uint32_t /*width*/, uint32_t /*height*/) {}

void hostRenderer_Present(D3DResource* /*pFrontBuffer*/) {
    HOST_NOT_IMPLEMENTED("the picture");
}

void hostRenderer_SetGammaRamp(const uint16_t* /*pRed*/, const uint16_t* /*pGreen*/, const uint16_t* /*pBlue*/) {}

double hostRenderer_GetHighestFrameRate() {
    return 60.0;
}

uint32_t hostRenderer_GetPictureNumber() {
    return 0;
}

void hostRenderer_ForgetTexture(const D3DResource* /*pTexture*/) {}

uint32_t hostRenderer_GetCurrentFence() {
    return 1;
}

void hostRenderer_WaitForFence(uint32_t /*fence*/) {}

#endif  // TT_PLATFORM_DESKTOP
