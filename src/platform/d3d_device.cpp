/**
 * d3d_device.cpp — the Direct3D device for the host
 * Rockstar Presents Table Tennis
 *
 * Not decompiled: replaces a library of the console (0x82352298-0x82368158, see docs/LIBRARY_CODE.md).
 *
 * The device keeps its state as on the console: what is bound where, with the counters of the resources, the viewport,
 * the constants of the shaders, and all render and sampler states. IT DRAWS NOTHING. Every function whose work would be
 * visible says so once on the error output. There is no graphics chip that works behind the game's back, so a fence has
 * always been reached.
 */

#include <algorithm>
#include <cstring>
#include <ctime>
#include <utility>

#include "graphics/d3d_device.hpp"
#include "platform/host_heap.h"
#include "platform/host_log.h"
#include "platform/metal_backend.hpp"
#include "platform/xenon_format.hpp"
#include "xam/xapi.h"

struct D3DRECT;         // src/graphics/grc_tiling.cpp
struct D3DGAMMARAMP;    // src/graphics/gamma_control.cpp

extern "C" {
void* GetCurrentThreadId(void);                           // @ 0x82566B78 (was _crt_tls_fiber_setup), the id of the thread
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
    uint32_t m_predication;
    D3DVertexDeclaration* m_pDeclaration;
    void*    m_pVertices;          // for BeginVertices
    size_t   m_verticesSize;
    timespec m_nextVerticalBlank;
} s_state;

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

void AddNanoseconds(timespec* pTime, long nanoseconds) {
    pTime->tv_nsec += nanoseconds;
    if (pTime->tv_nsec >= 1000000000) {
        pTime->tv_nsec -= 1000000000;
        ++pTime->tv_sec;
    }
}

bool IsEarlier(const timespec& a, const timespec& b) {
    return a.tv_sec != b.tv_sec ? a.tv_sec < b.tv_sec : a.tv_nsec < b.tv_nsec;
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

/** @ 0x8235EB30 — like cal_movie_device.cpp, but for the layout of the host. */
void grcDevice_AcquireThreadOwnership(void* device) {
    static_cast<D3DDevice*>(device)->m_ownerThreadId =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetCurrentThreadId()));
}

/** @ 0x8235EB70 */
void grcDevice_ReleaseThreadOwnership(void* device) {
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
    pDevice->m_currentFence = 1;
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
    hostHeap_Free(s_state.m_pVertices);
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
    const host::Size size = host::GetSize(*pTarget);
    D3DVIEWPORT9 viewport = *pViewport;
    viewport.m_x = std::min(viewport.m_x, size.m_width);
    viewport.m_y = std::min(viewport.m_y, size.m_height);
    viewport.m_width = std::min(viewport.m_width, size.m_width - viewport.m_x);
    viewport.m_height = std::min(viewport.m_height, size.m_height - viewport.m_y);
    pDevice->m_viewport = viewport;
    metalBackend_SetViewport(viewport.m_x, viewport.m_y, viewport.m_width, viewport.m_height,
                             viewport.m_minZ, viewport.m_maxZ);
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
        pDeclaration->m_unk00 = count;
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

/** @ 0x823567C8 */
void D3DDevice_SetGammaRamp(D3DDevice* /*pDevice*/, uint32_t /*flags*/, const D3DGAMMARAMP* /*pRamp*/) {
    HOST_NOT_IMPLEMENTED("brightness curve of the screen");
}

// ── Drawing: nothing of this is visible ──────────────────────────────────────────────────────────────────────────────

/** @ 0x82357B30 */
void D3DDevice_DrawIndexedVertices(D3DDevice* /*pDevice*/, uint32_t /*primitiveType*/, int32_t /*baseVertex*/,
                                   uint32_t /*firstIndex*/, uint32_t /*indexCount*/) {
    HOST_NOT_IMPLEMENTED("drawing");
}

/** The caller writes the vertices to the memory it gets; they are not drawn. @ 0x82357630 */
void* D3DDevice_BeginVertices(D3DDevice* /*pDevice*/, uint32_t /*primitiveType*/, uint32_t count, uint32_t stride) {
    HOST_NOT_IMPLEMENTED("drawing");
    const size_t size = static_cast<size_t>(count) * stride;
    if (size > s_state.m_verticesSize) {
        hostHeap_Free(s_state.m_pVertices);
        s_state.m_pVertices = hostHeap_Allocate(size, 128);
        s_state.m_verticesSize = s_state.m_pVertices != nullptr ? size : 0;
    }
    return s_state.m_pVertices;
}

/** @ 0x82353268 */
void D3DDevice_BeginExport(D3DDevice* /*pDevice*/, uint32_t /*flags*/, D3DBuffer* /*pBuffer*/) {
    HOST_NOT_IMPLEMENTED("vertex shaders that write to a buffer");
}

/** @ 0x823533C8 */
void D3DDevice_EndExport(D3DDevice* /*pDevice*/, uint32_t /*flags*/, D3DBuffer* /*pBuffer*/) {}

/** @ 0x8235CFD8 — forwards clear color/depth/stencil to the Metal backend. */
void D3DDevice_Clear(D3DDevice* /*pDevice*/, uint32_t flags, const void* /*pRect*/, const float* pColor,
                     float depth, uint32_t stencil) {
    if ((flags & 0xFu) != 0 && pColor != nullptr) {
        metalBackend_SetClearColor(pColor[0], pColor[1], pColor[2], pColor[3]);
        metalBackend_RequestClear();
    }
    if ((flags & 0x30u) != 0) {
        metalBackend_SetClearDepthStencil(depth, stencil);
    }
}

/** @ 0x8235DD08 — forwards front-buffer clear parameters to the Metal backend. */
void D3DDevice_Resolve(D3DDevice* /*pDevice*/, uint32_t /*flags*/, const void* /*pSourceRect*/,
                       D3DResource* /*pTexture*/, const void* /*pDestPoint*/, uint32_t /*level*/, uint32_t /*face*/,
                       const float* pClearColor, float clearZ, uint32_t clearStencil,
                       const void* /*pParameters*/) {
    if (pClearColor != nullptr) {
        metalBackend_SetClearColor(pClearColor[0], pClearColor[1], pClearColor[2], pClearColor[3]);
        metalBackend_RequestClear();
    }
    metalBackend_SetClearDepthStencil(clearZ, clearStencil);
}

/** @ 0x8235C038 */
void D3DDevice_BeginTiling(D3DDevice* /*pDevice*/, uint32_t /*flags*/, uint32_t /*count*/, const D3DRECT* /*pRects*/,
                           const float* /*pClearColor*/, float /*clearZ*/, uint32_t /*clearStencil*/) {
    HOST_NOT_IMPLEMENTED("drawing in tiles");
}

/** @ 0x8235C460 */
void D3DDevice_EndTiling(D3DDevice* /*pDevice*/, uint32_t /*flags*/, const D3DRECT* /*pRects*/,
                         D3DResource* /*pTexture*/, const float* /*pClearColor*/, float /*clearZ*/,
                         uint32_t /*clearStencil*/, const void* /*pParameters*/) {}

// ── Time ─────────────────────────────────────────────────────────────────────────────────────────────────────────────

/** @ 0x8235AD98 */
void D3DDevice_BlockUntilIdle(D3DDevice* /*pDevice*/) {}

/** @ 0x8235AA78 */
void D3DDevice_BlockOnFence(D3DDevice* /*pDevice*/, const uint32_t* /*pFence*/) {}

/** Waits for the next of 60 vertical blanks in a second, counted by a clock and not by the screen. @ 0x8235B5E0 */
void D3DDevice_SynchronizeToPresentationInterval(D3DDevice* /*pDevice*/) {
    timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    if (IsEarlier(now, s_state.m_nextVerticalBlank)) {
        const timespec& next = s_state.m_nextVerticalBlank;
        timespec delay = {next.tv_sec - now.tv_sec, next.tv_nsec - now.tv_nsec};
        if (delay.tv_nsec < 0) {
            delay.tv_nsec += 1000000000;
            --delay.tv_sec;
        }
        nanosleep(&delay, nullptr);
    } else {
        s_state.m_nextVerticalBlank = now;
    }
    AddNanoseconds(&s_state.m_nextVerticalBlank, 1000000000 / 60);
}

/** The frame ends and is marked ready for presentation on the Metal layer. @ 0x8235B750 */
void D3DDevice_Swap(D3DDevice* pDevice, D3DResource* /*pFrontBuffer*/, const void* /*pParameters*/) {
    ++pDevice->m_currentFence;
    metalBackend_MarkFrameReady();
}

/** @ 0x8235BDC0 */
void D3DDevice_Present(D3DDevice* pDevice) {
    D3DDevice_Swap(pDevice, nullptr, nullptr);
}

}  // extern "C"
