/**
 * d3d_device.cpp — the Direct3D device for the host
 * Rockstar Presents Table Tennis
 *
 * Not decompiled: replaces a library of the console (0x82352298-0x82368158, see docs/LIBRARY_CODE.md).
 *
 * The device keeps its state as on the console: what is bound where, with the counters of the resources, the viewport,
 * the constants of the shaders, and all render and sampler states. The drawing itself is behind an interface, see
 * platform/host_renderer.hpp.
 */

#include <algorithm>
#include <cstring>
#include <ctime>
#include <utility>

#include "graphics/d3d_device.hpp"
#include "platform/host_address.h"
#include "platform/host_clock.h"
#include "platform/host_frame_time.hpp"
#include "platform/host_log.h"
#include "platform/host_renderer.hpp"
#include "platform/xenon_format.hpp"
#include "xam/xapi.h"

struct D3DRECT {        // src/graphics/grc_tiling.cpp
    int32_t m_left, m_top, m_right, m_bottom;
};
struct D3DPOINT {
    int32_t m_x, m_y;
};
struct D3DGAMMARAMP {    // src/graphics/gamma_control.cpp
    uint16_t m_red[256];
    uint16_t m_green[256];
    uint16_t m_blue[256];
};

extern "C" {
void* GetCurrentThreadId(void);                           // @ 0x82566B78, the id of the thread
}

namespace {

constexpr uint32_t kD3DMemory = 0x24800000;    // what the library passes to XMemAlloc
constexpr int32_t kSuccess = 1;                // of Construct and ApplyPresentParameters: 0 is a failure

/** What the device of the console keeps in parts that the game does not know. There is only one device. */
struct HostState {
    uint32_t m_renderStates[97];
    uint32_t m_samplerStates[26][20];
    float    m_pixelConstants[256][4];
    float    m_clipPlanes[6][4];
    bool     m_hasNewPixelConstants;
    uint32_t m_booleans;           // bits 0-15 for the vertex shader, 16-31 for the pixel shader
    uint32_t m_predication;
    uint32_t m_tiledWidth;         // size of the whole picture between BeginTiling and EndTiling
    uint32_t m_tiledHeight;
    bool     m_isExporting;        // between BeginExport and EndExport
    D3DVertexDeclaration* m_pDeclaration;
    uint64_t m_nextVerticalBlank;       // by hostClock_ReadTimeBase
};

// Never destroyed: at the end of the program other threads can still draw while the static objects go away.
HostState& s_state = *new HostState();

template <size_t kState>
void StoreRenderState(D3DDevice* /*pDevice*/, uint32_t value) {
    s_state.m_renderStates[kState] = value;
}

template <size_t kState>
void StoreSamplerState(D3DDevice* /*pDevice*/, uint32_t sampler, uint32_t value) {
    if (sampler < 26) {
        s_state.m_samplerStates[sampler][kState] = value;
    }
}

template <size_t... kStates>
void SetRenderStateSetters(D3DDevice* pDevice, std::index_sequence<kStates...>) {
    ((pDevice->m_aSetRenderState[kStates] = StoreRenderState<kStates>), ...);
}

template <size_t... kStates>
void SetSamplerStateSetters(D3DDevice* pDevice, std::index_sequence<kStates...>) {
    ((pDevice->m_aSetSamplerState[kStates] = StoreSamplerState<kStates>), ...);
}

/** Puts a resource into a slot of the device. The device does not count as a user, but keeps the resource alive. */
void Bind(D3DDevice* pDevice, D3DResource*& pSlot, D3DResource* pResource) {
    if (pResource != nullptr) {
        pResource->m_common += D3DResource::kBinding;    // first, it may be in the slot already
    }
    pDevice->Unbind(pSlot);
    pSlot = pResource;
}

template <typename Shader>
void BindShader(Shader*& pSlot, Shader* pShader, void (*Release)(Shader*)) {
    if (pShader != nullptr) {
        ++pShader->m_refCount;
    }
    Shader* const pOld = pSlot;
    pSlot = pShader;
    if (pOld != nullptr) {
        Release(pOld);
    }
}

void ReleaseDeclaration(D3DVertexDeclaration* pDeclaration) {
    if (--pDeclaration->m_refCount == 0) {
        XMemFree(pDeclaration, kD3DMemory);
    }
}

/** The state for the next drawing call, for the renderer. */
hostDrawState GetDrawState(D3DDevice* pDevice) {
    hostDrawState state{};
    state.m_ppRenderTargets = pDevice->m_pRenderTargets;
    state.m_pDepthStencil = pDevice->m_pDepthStencilSurface;
    state.m_viewport = pDevice->m_viewport;
    state.m_vertexShader = pDevice->m_pVertexShader != nullptr ? pDevice->m_pVertexShader->m_hostShader : 0;
    state.m_pixelShader = pDevice->m_pPixelShader != nullptr ? pDevice->m_pPixelShader->m_hostShader : 0;
    if (s_state.m_pDeclaration != nullptr) {
        state.m_pVertexElements = reinterpret_cast<const D3DVERTEXELEMENT9*>(s_state.m_pDeclaration + 1);
        state.m_vertexElementCount = s_state.m_pDeclaration->m_elementCount;
    }
    for (int i = 0; i < 16; ++i) {
        const auto& stream = pDevice->m_aStreams[i];
        if (stream.m_pBuffer != nullptr) {
            const D3DBuffer* const pVertices = reinterpret_cast<const D3DBuffer*>(stream.m_pBuffer);
            const uint32_t size = pVertices->m_size & 0x3FFFFFC;
            state.m_streams[i] = {(pVertices->m_address & ~3u) + stream.m_offset, pDevice->m_aStreamStrides[i] * 4u,
                                  size > stream.m_offset ? size - stream.m_offset : 0};
        }
    }
    if (pDevice->m_pIndices != nullptr) {
        const D3DBuffer* const pIndices = reinterpret_cast<const D3DBuffer*>(pDevice->m_pIndices);
        state.m_indexAddress = pIndices->m_address;
        state.m_hasLongIndices = (pIndices->m_common & 0x80000000) != 0;
    }
    state.m_ppTextures = pDevice->m_pTextures;
    state.m_pRenderStates = s_state.m_renderStates;
    state.m_pSamplerStates = s_state.m_samplerStates;
    state.m_pVertexConstants = pDevice->m_vertexConstants;
    state.m_pPixelConstants = s_state.m_pixelConstants;
    state.m_hasNewVertexConstants = pDevice->m_dirtyVertexConstants != 0;
    state.m_hasNewPixelConstants = s_state.m_hasNewPixelConstants;
    state.m_pClipPlanes = s_state.m_clipPlanes;
    state.m_booleans = s_state.m_booleans;
    return state;
}

/** After the renderer has taken the constants. */
void MarkConstantsAsSent(D3DDevice* pDevice) {
    pDevice->m_dirtyVertexConstants = 0;
    s_state.m_hasNewPixelConstants = false;
}

void SetBooleans(uint32_t firstBit, const uint32_t* pValues, uint32_t count) {
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t bit = 1u << (firstBit + i);
        s_state.m_booleans = pValues[i] != 0 ? s_state.m_booleans | bit : s_state.m_booleans & ~bit;
    }
}

}  // namespace

/** Where the library keeps its device: one for the game, one for the system's own screens. */
static D3DDevice* s_pGlobalDevice;
extern "C" {
extern D3DDevice** const g_ppVdGlobalDevice;
extern D3DDevice** const g_ppVdGlobalXamDevice;
D3DDevice** const g_ppVdGlobalDevice = &s_pGlobalDevice;
D3DDevice** const g_ppVdGlobalXamDevice = &s_pGlobalDevice;
}

/** @ 0x8235EB30 — like d3d_device_access.cpp, but for the layout of the host. */
void grcDevice_AcquireThreadOwnership(void* device) {
    static_cast<D3DDevice*>(device)->m_ownerThreadId =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetCurrentThreadId()));
}

/** @ 0x8235EB70 */
void grcDevice_ReleaseThreadOwnership(void* device) {
    hostRenderer_ReleaseThread();
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    static_cast<D3DDevice*>(device)->m_ownerThreadId = 0;
}

extern "C" {

// ── Life ─────────────────────────────────────────────────────────────────────────────────────────────────────────────

/** The word in front of the memory is the start of the block. @ 0x82359A98 */
void* D3D_Allocate(uint32_t size, uint32_t alignment) {
    const uint32_t slack = alignment + sizeof(void*);
    void* const pBlock = XMemAlloc(size + slack, kD3DMemory);
    if (pBlock == nullptr) {
        return nullptr;
    }
    const uintptr_t memory = (reinterpret_cast<uintptr_t>(pBlock) + slack) & ~static_cast<uintptr_t>(alignment - 1);
    reinterpret_cast<void**>(memory)[-1] = pBlock;
    return reinterpret_cast<void*>(memory);
}

/** Keeps the creation flags, which the caller has set. @ 0x82366A30 */
int32_t D3DDevice_Construct(D3DDevice* pDevice, const D3DPRESENT_PARAMETERS* pParameters) {
    const uint32_t creationFlags = pDevice->m_creationFlags;
    std::memset(static_cast<void*>(pDevice), 0, sizeof(*pDevice));
    s_state = {};
    pDevice->m_creationFlags = creationFlags;
    pDevice->m_refCount = 1;
    pDevice->m_currentFence = hostRenderer_GetCurrentFence();
    pDevice->m_dirtyVertexConstants = ~0ull;
    s_state.m_hasNewPixelConstants = true;
    for (const RenderStateDefault& state : g_renderStateCache) {    // at this time still the values of the library
        s_state.m_renderStates[state.m_state / 4] = state.m_value;
    }
    for (auto& states : s_state.m_samplerStates) {
        for (const SamplerStateDefault& state : g_samplerStateCache) {
            states[state.m_state / 4] = state.m_value;
        }
    }
    SetRenderStateSetters(pDevice, std::make_index_sequence<97>());
    SetSamplerStateSetters(pDevice, std::make_index_sequence<20>());
    grcDevice_AcquireThreadOwnership(pDevice);
    s_pGlobalDevice = pDevice;
    return D3DDevice_ApplyPresentParameters(pDevice, pParameters);
}

/** The game always disables the library's own buffers, so there are none to make. @ 0x82366530 */
int32_t D3DDevice_ApplyPresentParameters(D3DDevice* pDevice, const D3DPRESENT_PARAMETERS* pParameters) {
    if (pParameters->m_disableAutoBackBuffer == 0 || pParameters->m_disableAutoFrontBuffer == 0) {
        HOST_NOT_IMPLEMENTED("back and front buffers made by the library");
        return 0;
    }
    pDevice->m_viewport = {0, 0, pParameters->m_backBufferWidth, pParameters->m_backBufferHeight, 0.0f, 1.0f};
    return kSuccess;
}

/** @ 0x823666F0 — see ApplyPresentParameters. */
void D3DDevice_ReleaseBuffers(D3DDevice* /*pDevice*/) {}

/** @ 0x82366CA0 */
void D3DDevice_Shutdown(D3DDevice* pDevice) {
    D3DDevice_SetVertexDeclaration(pDevice, nullptr);
    D3DDevice_SetVertexShader(pDevice, nullptr);
    D3DDevice_SetPixelShader(pDevice, nullptr);
    for (D3DResource*& pTexture : pDevice->m_pTextures) {
        pDevice->Unbind(pTexture);
    }
    for (D3DResource*& pTarget : pDevice->m_pRenderTargets) {
        pDevice->Unbind(pTarget);
    }
    pDevice->Unbind(pDevice->m_pDepthStencilSurface);
    pDevice->Unbind(pDevice->m_pIndices);
    for (auto& stream : pDevice->m_aStreams) {
        pDevice->Unbind(stream.m_pBuffer);
    }
    s_state = {};
    s_pGlobalDevice = nullptr;
}

/** @ 0x8235EAD8 */
uint32_t D3DDevice_Release(D3DDevice* pDevice) {
    if (pDevice->m_refCount == 1) {
        D3DDevice_Shutdown(pDevice);
        XMemFree(reinterpret_cast<void**>(pDevice)[-1], kD3DMemory);
        return 0;
    }
    return --pDevice->m_refCount;
}

// ── State ────────────────────────────────────────────────────────────────────────────────────────────────────────────

/** Cuts the viewport to the size of the target. Nothing changes without a target. @ 0x82355ED0 */
void D3DDevice_SetViewport(D3DDevice* pDevice, const D3DVIEWPORT9* pViewport) {
    D3DResource* const pTarget =
        pDevice->m_pRenderTargets[0] != nullptr ? pDevice->m_pRenderTargets[0] : pDevice->m_pDepthStencilSurface;
    if (pTarget == nullptr) {
        return;
    }
    host::Size size = host::GetSize(*pTarget);
    if (s_state.m_tiledWidth != 0) {
        size = {s_state.m_tiledWidth, s_state.m_tiledHeight, 1};
    }
    D3DVIEWPORT9 viewport = *pViewport;
    viewport.m_x = std::min(viewport.m_x, size.m_width);
    viewport.m_y = std::min(viewport.m_y, size.m_height);
    viewport.m_width = std::min(viewport.m_width, size.m_width - viewport.m_x);
    viewport.m_height = std::min(viewport.m_height, size.m_height - viewport.m_y);
    pDevice->m_viewport = viewport;
}

/** @ 0x82356290 — the first target also sets the viewport to its size. */
void D3DDevice_SetRenderTarget(D3DDevice* pDevice, uint32_t index, D3DResource* pSurface) {
    Bind(pDevice, pDevice->m_pRenderTargets[index], pSurface);
    if (index == 0 && pSurface != nullptr) {
        const host::Size size = host::GetSize(*pSurface);
        const D3DVIEWPORT9 viewport = {0, 0, size.m_width, size.m_height, 0.0f, 1.0f};
        D3DDevice_SetViewport(pDevice, &viewport);
    }
}

/** @ 0x823565F8 */
void D3DDevice_SetDepthStencilSurface(D3DDevice* pDevice, D3DResource* pSurface) {
    Bind(pDevice, pDevice->m_pDepthStencilSurface, pSurface);
}

/** @ 0x82359940 */
void D3DDevice_SetTexture(D3DDevice* pDevice, uint32_t sampler, D3DResource* pTexture) {
    Bind(pDevice, pDevice->m_pTextures[sampler], pTexture);
}

/** @ 0x82356210 */
void D3DDevice_SetIndices(D3DDevice* pDevice, D3DBuffer* pIndices) {
    Bind(pDevice, pDevice->m_pIndices, pIndices != nullptr ? pIndices->AsResource() : nullptr);
}

/** @ 0x82356118 */
void D3DDevice_SetStreamSource(D3DDevice* pDevice, uint32_t stream, D3DBuffer* pVertices, uint32_t offset,
                               uint32_t stride) {
    Bind(pDevice, pDevice->m_aStreams[stream].m_pBuffer, pVertices != nullptr ? pVertices->AsResource() : nullptr);
    pDevice->m_aStreams[stream].m_offset = offset;
    pDevice->m_aStreamStrides[stream] = static_cast<uint8_t>(stride / 4);
}

/** @ 0x82356F50 */
void D3DDevice_SetPixelShader(D3DDevice* pDevice, D3DPixelShader* pShader) {
    BindShader(pDevice->m_pPixelShader, pShader, D3DPixelShader_Release);
}

/** @ 0x82357240 */
void D3DDevice_SetVertexShader(D3DDevice* pDevice, D3DVertexShader* pShader) {
    BindShader(pDevice->m_pVertexShader, pShader, D3DVertexShader_Release);
}

/** @ 0x82356CF0 */
void D3DPixelShader_Release(D3DPixelShader* pShader) {
    if (--pShader->m_refCount == 0) {
        XMemFree(pShader, kD3DMemory);
    }
}

/** @ 0x82356DA8 */
void D3DVertexShader_Release(D3DVertexShader* pShader) {
    if (--pShader->m_refCount == 0) {
        XMemFree(pShader, kD3DMemory);
    }
}

/** The end of the list is the element for stream 255. @ 0x82357480 */
D3DVertexDeclaration* D3DDevice_CreateVertexDeclaration(const D3DVERTEXELEMENT9* pElements) {
    uint32_t count = 0;
    while (pElements[count].m_stream != 0xFF) {
        ++count;
    }
    const size_t elementsSize = (count + 1) * sizeof(D3DVERTEXELEMENT9);
    auto* const pDeclaration =
        static_cast<D3DVertexDeclaration*>(XMemAlloc(sizeof(D3DVertexDeclaration) + elementsSize, kD3DMemory));
    if (pDeclaration != nullptr) {
        pDeclaration->m_elementCount = count;
        pDeclaration->m_refCount = 1;
        std::memcpy(pDeclaration + 1, pElements, elementsSize);
    }
    return pDeclaration;
}

/** @ 0x82357400 */
void D3DDevice_SetVertexDeclaration(D3DDevice* /*pDevice*/, D3DVertexDeclaration* pDeclaration) {
    BindShader(s_state.m_pDeclaration, pDeclaration, ReleaseDeclaration);
}

/** @ 0x82356928 */
void D3DDevice_SetVertexShaderConstantF(D3DDevice* pDevice, uint32_t firstRegister, const float* pVectors,
                                        uint32_t count) {
    std::memcpy(pDevice->m_vertexConstants[firstRegister], pVectors, count * sizeof(float[4]));
    for (uint32_t group = firstRegister / 4; group * 4 < firstRegister + count; ++group) {
        pDevice->m_dirtyVertexConstants |= 1ull << (63 - group);
    }
}

/** @ 0x82356A70 */
void D3DDevice_SetPixelShaderConstantF(D3DDevice* /*pDevice*/, uint32_t firstRegister, const float* pVectors,
                                       uint32_t count) {
    std::memcpy(s_state.m_pixelConstants[firstRegister], pVectors, count * sizeof(float[4]));
    s_state.m_hasNewPixelConstants = true;
}

/** @ 0x82356BA0 */
void D3DDevice_SetVertexShaderConstantB(D3DDevice* /*pDevice*/, uint32_t firstRegister, const uint32_t* pValues,
                                        uint32_t count) {
    SetBooleans(firstRegister, pValues, count);
}

/** @ 0x82356BF8 */
void D3DDevice_SetPixelShaderConstantB(D3DDevice* /*pDevice*/, uint32_t firstRegister, const uint32_t* pValues,
                                       uint32_t count) {
    SetBooleans(16 + firstRegister, pValues, count);
}

/** @ 0x82356858 */
void D3DDevice_SetClipPlane(D3DDevice* /*pDevice*/, uint32_t index, const float* pPlane) {
    std::memcpy(s_state.m_clipPlanes[index], pPlane, sizeof(float[4]));
}

/** Only matters for the speed. @ 0x82357580 */
void D3DDevice_SetShaderGPRAllocation(D3DDevice* /*pDevice*/, uint32_t /*flags*/, uint32_t /*vertexRegisters*/,
                                      uint32_t /*pixelRegisters*/) {}

/** Which tiles the following commands are for. @ 0x8235BF00 */
void D3DDevice_SetPredication(D3DDevice* /*pDevice*/, uint32_t mask) {
    s_state.m_predication = mask;
}

/**
 * The original first converts the curve from sRGB to the gamma of the screen (0x82360EF8). For an sRGB screen nothing changes.
 * @ 0x823567C8
 */
void D3DDevice_SetGammaRamp(D3DDevice* /*pDevice*/, uint32_t /*flags*/, const D3DGAMMARAMP* pRamp) {
    hostRenderer_SetGammaRamp(pRamp->m_red, pRamp->m_green, pRamp->m_blue);
}

// ── Drawing ──────────────────────────────────────────────────────────────────────────────────────────────────────────

/** @ 0x82357B30 */
void D3DDevice_DrawIndexedVertices(D3DDevice* pDevice, uint32_t primitiveType, int32_t baseVertex, uint32_t firstIndex,
                                   uint32_t indexCount) {
    if (s_state.m_isExporting) {
        return;    // BeginExport has said that it cannot be done
    }
    hostRenderer_DrawIndexed(GetDrawState(pDevice), primitiveType, baseVertex, firstIndex, indexCount);
    MarkConstantsAsSent(pDevice);
}

/** The caller writes the vertices to the memory it gets. @ 0x82357630 */
void* D3DDevice_BeginVertices(D3DDevice* pDevice, uint32_t primitiveType, uint32_t count, uint32_t stride) {
    void* const pVertices = hostRenderer_DrawVertices(GetDrawState(pDevice), primitiveType, count, stride);
    MarkConstantsAsSent(pDevice);
    return pVertices;
}

/** @ 0x82353268 */
void D3DDevice_BeginExport(D3DDevice* /*pDevice*/, uint32_t /*flags*/, D3DBuffer* /*pBuffer*/) {
    HOST_NOT_IMPLEMENTED("vertex shaders that write to a buffer");
    s_state.m_isExporting = true;
}

/** @ 0x823533C8 */
void D3DDevice_EndExport(D3DDevice* /*pDevice*/, uint32_t /*flags*/, D3DBuffer* /*pBuffer*/) {
    s_state.m_isExporting = false;
}

/** Only inside the viewport. flags: bits 0-3 the parts of the colour, 4 depth, 5 stencil. @ 0x8235CFD8 */
void D3DDevice_Clear(D3DDevice* pDevice, uint32_t flags, const void* pRect, const float* pColor, float depth,
                     uint32_t stencil) {
    const D3DVIEWPORT9& viewport = pDevice->m_viewport;
    hostRect rect = {static_cast<int32_t>(viewport.m_x), static_cast<int32_t>(viewport.m_y),
                     static_cast<int32_t>(viewport.m_x + viewport.m_width),
                     static_cast<int32_t>(viewport.m_y + viewport.m_height)};
    if (const D3DRECT* const pAsked = static_cast<const D3DRECT*>(pRect)) {
        rect = {std::max(rect.m_left, pAsked->m_left), std::max(rect.m_top, pAsked->m_top),
                std::min(rect.m_right, pAsked->m_right), std::min(rect.m_bottom, pAsked->m_bottom)};
    }
    static const float kBlack[4] = {};
    if (rect.m_right > rect.m_left && rect.m_bottom > rect.m_top) {
        hostRenderer_Clear(GetDrawState(pDevice), rect, flags & 0xF, (flags & 0x10) != 0, (flags & 0x20) != 0,
                           pColor != nullptr ? pColor : kBlack, depth, stencil);
    }
}

/** flags: bits 0-2 the source, 0x100 and 0x200 clear the colour and the depth of the source afterwards. @ 0x8235DD08 */
void D3DDevice_Resolve(D3DDevice* pDevice, uint32_t flags, const void* pSourceRect, D3DResource* pTexture,
                       const void* pDestPoint, uint32_t level, uint32_t face, const float* pClearColor, float clearZ,
                       uint32_t clearStencil, const void* /*pParameters*/) {
    const uint32_t kClearColor = 0x100;
    const uint32_t kClearDepth = 0x200;
    const uint32_t source = flags & 7;
    const hostDrawState state = GetDrawState(pDevice);
    const hostRect* const pRect = static_cast<const hostRect*>(pSourceRect);
    const D3DPOINT* const pPoint = static_cast<const D3DPOINT*>(pDestPoint);
    if (pTexture != nullptr) {
        hostRenderer_Resolve(state, source, pRect, pTexture, pPoint != nullptr ? pPoint->m_x : 0,
                             pPoint != nullptr ? pPoint->m_y : 0, level, face);
    }
    if ((flags & (kClearColor | kClearDepth)) != 0) {
        static const float kBlack[4] = {};
        const hostRect everything = {0, 0, 0x7FFF, 0x7FFF};
        hostRenderer_Clear(state, pRect != nullptr ? *pRect : everything, (flags & kClearColor) != 0 ? 0xF : 0,
                           (flags & kClearDepth) != 0, (flags & kClearDepth) != 0,
                           pClearColor != nullptr ? pClearColor : kBlack, clearZ, clearStencil);
    }
}

/**
 * Drawing in strips is only needed because the fast memory of the console is too small for a large picture with
 * multisampling. Here the targets get the size of the whole picture and everything is drawn once. @ 0x8235C038
 */
void D3DDevice_BeginTiling(D3DDevice* pDevice, uint32_t flags, uint32_t count, const D3DRECT* pRects,
                           const float* pClearColor, float clearZ, uint32_t clearStencil) {
    const uint32_t kSkipFirstTileClear = 1;
    int32_t width = 0;
    int32_t height = 0;
    for (uint32_t i = 0; i < count; ++i) {
        width = std::max(width, pRects[i].m_right);
        height = std::max(height, pRects[i].m_bottom);
    }
    s_state.m_tiledWidth = static_cast<uint32_t>(width);
    s_state.m_tiledHeight = static_cast<uint32_t>(height);
    hostRenderer_SetTiledSize(s_state.m_tiledWidth, s_state.m_tiledHeight);
    if ((flags & kSkipFirstTileClear) == 0) {
        static const float kBlack[4] = {};
        hostRenderer_Clear(GetDrawState(pDevice), {0, 0, width, height}, 0xF, true, true,
                           pClearColor != nullptr ? pClearColor : kBlack, clearZ, clearStencil);
    }
}

/** @ 0x8235C460 */
void D3DDevice_EndTiling(D3DDevice* pDevice, uint32_t flags, const D3DRECT* pRects, D3DResource* pTexture,
                         const float* pClearColor, float clearZ, uint32_t clearStencil, const void* pParameters) {
    if (pTexture != nullptr) {
        D3DDevice_Resolve(pDevice, flags, pRects, pTexture, nullptr, 0, 0, pClearColor, clearZ, clearStencil, pParameters);
    }
    s_state.m_tiledWidth = 0;
    s_state.m_tiledHeight = 0;
    hostRenderer_SetTiledSize(0, 0);
}

// ── Time ─────────────────────────────────────────────────────────────────────────────────────────────────────────────

/** @ 0x8235AD98 */
void D3DDevice_BlockUntilIdle(D3DDevice* pDevice) {
    hostRenderer_WaitForFence(hostRenderer_GetCurrentFence());
    pDevice->m_currentFence = hostRenderer_GetCurrentFence();
}

/** @ 0x8235AA78 */
void D3DDevice_BlockOnFence(D3DDevice* pDevice, const uint32_t* pFence) {
    hostRenderer_WaitForFence(*pFence);
    pDevice->m_currentFence = hostRenderer_GetCurrentFence();
}

/**
 * The console waits for the next of 60 vertical blanks in a second. Here it is as many as the renderer can show, counted by a
 * clock and not by the screen; see hostFrameTime_BeginUpdate. @ 0x8235B5E0
 */
void D3DDevice_SynchronizeToPresentationInterval(D3DDevice* /*pDevice*/) {
    constexpr double kTicksPerSecond = 49875000.0;
    const double fixedRate = hostFrameTime_GetFixedRate();
    const double rate = fixedRate > 0.0 ? fixedRate : hostRenderer_GetHighestFrameRate();
    if (rate <= 0.0) {
        return;
    }
    const uint64_t ticksPerPicture = static_cast<uint64_t>(kTicksPerSecond / rate);
    const uint64_t now = hostClock_ReadTimeBase();
    if (now < s_state.m_nextVerticalBlank) {
        const uint64_t ticks = std::min(s_state.m_nextVerticalBlank - now, ticksPerPicture);    // the rate can change
        const timespec delay = {0, static_cast<long>(static_cast<double>(ticks) * 1.0e9 / kTicksPerSecond)};
        nanosleep(&delay, nullptr);
    } else {
        s_state.m_nextVerticalBlank = now;
    }
    s_state.m_nextVerticalBlank += ticksPerPicture;
}

/** Shows the picture. @ 0x8235B750 */
void D3DDevice_Swap(D3DDevice* pDevice, D3DResource* pFrontBuffer, const void* /*pParameters*/) {
    hostRenderer_Present(pFrontBuffer);
    pDevice->m_currentFence = hostRenderer_GetCurrentFence();
}

/** @ 0x8235BDC0 */
void D3DDevice_Present(D3DDevice* pDevice) {
    D3DDevice_Swap(pDevice, nullptr, nullptr);
}

}  // extern "C"
