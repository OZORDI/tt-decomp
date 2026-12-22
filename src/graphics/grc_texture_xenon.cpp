/**
 * grc_texture_xenon.cpp — Textures and render targets on the Xbox 360
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "graphics/grc_texture_xenon.hpp"

#include <cstdint>
#include <cstring>
#include <new>

#include "rage/memory/alternate_allocator.hpp"

extern "C" char* rage_strDuplicate(const char* text);                // @ 0x820C29E0
extern "C" void  rage_free(void* memory);                            // @ 0x820C00C0
extern "C" void  nop_8240E6D0(const char* format, ...);              // @ 0x8240E6D0  debug log, empty in this build
extern "C" void* sysMemAllocator_Allocate(void* size, size_t alignment);  // @ 0x821861A0
extern "C" void  sysMemAllocator_Free(void* memory);                 // @ 0x82186228
extern "C" int   ke_KeGetCurrentProcessType_5E9C();                  // @ 0x82585E9C
extern "C" void* _crt_tls_fiber_setup(void);                         // @ 0x82566B78  returns the current thread id
extern "C" uint32_t MmQueryAllocationSize(void* pMemory);            // @ 0x82566B50
extern void phNormalizePath(char* out, const char* path, int size);  // @ 0x820F0908

extern "C" {
D3DResource* g_pBackBufferSurface;                      // @ 0x825EB984
D3DResource* g_pDepthBufferSurface;                     // @ 0x825EB9E0
D3DResource* g_pFrontBuffers[2];                        // @ 0x825EBA08
uint32_t     g_frontBufferIndex;                        // @ 0x825EB9F4
D3DFORMAT    g_depthBufferFormat = D3DFMT_D24S8;        // @ 0x825C9030
float        g_textureLodBias;                          // @ 0x82606408  added to the bias of every texture

// Device pointers of the kernel: one for the game, one for the system's own process.
extern D3DDevice** const g_ppVdGlobalDevice;            // @ 0x82000730
extern D3DDevice** const g_ppVdGlobalXamDevice;         // @ 0x82000734
}

// Formats by grcRenderTargetParams::m_format.
static const D3DFORMAT s_surfaceFormats[10] = {
    D3DFMT_UNKNOWN,          D3DFMT_R5G6B5,       D3DFMT_A8R8G8B8, D3DFMT_R16F,         D3DFMT_R32F,
    D3DFMT_A2B10G10R10F_EDRAM, D3DFMT_A16B16G16R16F, D3DFMT_G16R16_EDRAM, D3DFMT_G16R16F, D3DFMT_A32B32G32R32F,
};  // @ 0x825D4EA0
static const D3DFORMAT s_textureFormats[10] = {
    D3DFMT_UNKNOWN,          D3DFMT_R5G6B5,       D3DFMT_A8R8G8B8, D3DFMT_R16F,         D3DFMT_R32F,
    D3DFMT_A16B16G16R16F_EXPAND, D3DFMT_A16B16G16R16F_EXPAND, D3DFMT_G16R16, D3DFMT_G16R16F, D3DFMT_A32B32G32R32F,
};  // @ 0x825D4EC8

enum D3DRESOLVE : uint32_t {
    D3DRESOLVE_RENDERTARGET0 = 0,
    D3DRESOLVE_DEPTHSTENCIL = 4,
    D3DRESOLVE_CLEARRENDERTARGET = 0x100,
    D3DRESOLVE_CLEARDEPTHSTENCIL = 0x200,
};
static const uint32_t s_resolveSources[4] = {0, 1, 2, 3};  // @ 0x825D4EF0  D3DRESOLVE_RENDERTARGET0-3

static inline bool IsPowerOfTwo(uint32_t value) {
    return (value & (value - 1)) == 0;
}

/** Sampler states that a texture or render target sets when it is bound. */
static inline void SetSampler(int sampler, bool clampU, bool clampV, bool isLinear, float lodBias) {
    g_pD3DDevice->SetSamplerState(sampler, D3DSAMP_ADDRESSU, clampU ? 2 : 0);
    g_pD3DDevice->SetSamplerState(sampler, D3DSAMP_ADDRESSV, clampV ? 2 : 0);
    g_pD3DDevice->SetSamplerState(sampler, D3DSAMP_MAGFILTER, isLinear);
    g_pD3DDevice->SetSamplerState(sampler, D3DSAMP_MINFILTER, isLinear);
    g_pD3DDevice->SetSamplerState(sampler, D3DSAMP_MIPFILTER, isLinear);
    uint32_t bits;
    memcpy(&bits, &lodBias, sizeof(bits));
    g_pD3DDevice->SetSamplerState(sampler, D3DSAMP_MIPMAPLODBIAS, bits);
}

// ── Device helpers ───────────────────────────────────────────────────────────────────────────────

/** grcDevice_SetRenderTarget @ 0x8214EFE8 | size: 0xA0 */
void grcDevice_SetRenderTarget(uint32_t index, D3DResource* pSurface) {
    D3DDevice_SetRenderTarget(g_pD3DDevice, index, pSurface);
    D3DVIEWPORT9 viewport = g_pD3DDevice->m_viewport;
    if (IsDepthReversed()) {
        viewport.m_minZ = 1.0f - viewport.m_minZ;
        viewport.m_maxZ = 1.0f - viewport.m_maxZ;
    }
    D3DDevice_SetViewport(g_pD3DDevice, &viewport);
}

static inline void ClearAllocation(uint32_t address) {
    void* const pMemory = reinterpret_cast<void*>(static_cast<uintptr_t>(address));
    if (pMemory != nullptr) {
        memset(pMemory, 0, MmQueryAllocationSize(pMemory));
    }
}

/**
 * grcDevice_CreateTexture @ 0x8214ED48 | size: 0x2A0
 *
 * For a resource file the header is a block of its own and the contents come from the allocator;
 * otherwise Direct3D makes the texture.
 */
int32_t grcDevice_CreateTexture(int width, int height, int depth, int levels, uint32_t usage, D3DFORMAT format,
                                uint32_t pool, int type, D3DResource** ppTexture) {
    const int32_t kOutOfMemory = static_cast<int32_t>(0x8007000E);
    if (IsBuildingResource()) {
        uint32_t baseSize;
        uint32_t mipSize;
        D3DResource* const pTexture = static_cast<D3DResource*>(operator new(40));
        *ppTexture = pTexture;
        if (type == grcImage::kCube) {
            XGSetCubeTextureHeader(width, levels, 0, format, 1, 0, 0xFFFFFFFF, pTexture, &baseSize, &mipSize);
        } else if (type == grcImage::kVolume) {
            XGSetVolumeTextureHeader(width, height, depth, levels, 0, format, 1, 0, 0xFFFFFFFF, pTexture, &baseSize,
                                     &mipSize);
        } else {
            XGSetTextureHeader(width, height, levels, 0, format, 1, 0, 0xFFFFFFFF, 0, pTexture, &baseSize, &mipSize);
        }
        (*ppTexture)->m_common |= D3DResource::kPhysicalMemory;
        void* const pMemory =
            sysMemAllocator_Allocate(reinterpret_cast<void*>(static_cast<uintptr_t>(baseSize + mipSize)), 0x1000);
        XGOffsetResourceAddress(*ppTexture, pMemory);
        return 0;
    }

    if (type == grcImage::kCube) {
        *ppTexture = D3DDevice_CreateTexture(width, width, 6, levels, usage, format, pool, 5);
        return *ppTexture != nullptr ? 0 : kOutOfMemory;
    }
    if (type == grcImage::kVolume) {
        *ppTexture = D3DDevice_CreateTexture(width, height, depth, levels, usage, format, pool, 4);
        return *ppTexture != nullptr ? 0 : kOutOfMemory;
    }
    *ppTexture = D3DDevice_CreateTexture(width, height, 1, levels, usage, format, pool, 3);
    if (*ppTexture == nullptr) {
        return kOutOfMemory;
    }
    const uint32_t address = (*ppTexture)->GetAddress();
    const uint32_t mipAddress = (*ppTexture)->GetMipAddress();
    ClearAllocation(address);
    ClearAllocation(mipAddress);
    return 0;
}

/** grcDevice_ReleaseTexture @ 0x8214EC40 | size: 0x108 */
void grcDevice_ReleaseTexture(D3DResource** ppTexture) {
    D3DResource* const pTexture = *ppTexture;
    if ((pTexture->m_common & D3DResource::kD3DCreated) != 0) {
        D3DResource_Release(pTexture);
        return;
    }

    // Wait until the GPU has passed the last use of the texture.
    D3DDevice* const pDevice =
        *(ke_KeGetCurrentProcessType_5E9C() == 2 ? g_ppVdGlobalXamDevice : g_ppVdGlobalDevice);
    uint32_t fence = pTexture->m_fence;
    const uint32_t threadId = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(_crt_tls_fiber_setup()));
    const bool isOwner = pDevice->m_ownerThreadId == threadId;
    const bool isInUse = (pTexture->m_common & D3DResource::kGpuBusyMask) != 0;
    if (isInUse && pDevice->m_currentFence != 0 && isOwner) {
        fence = pDevice->m_currentFence;
    }
    if (fence != 0) {
        D3DDevice_BlockOnFence(pDevice, &fence);
    }
    sysMemAllocator_Free(reinterpret_cast<void*>(static_cast<uintptr_t>((*ppTexture)->GetAddress())));
    rage_free(*ppTexture);
    *ppTexture = nullptr;
}

// ── grcTextureXenon ──────────────────────────────────────────────────────────────────────────────

/** grcTextureXenon::grcTextureXenon @ 0x8215F0A8 | size: 0xF0 — for a texture that exists already */
grcTextureXenon::grcTextureXenon(D3DResource* pTexture) : grcTexture(kStandard) {
    m_pName = rage_strDuplicate("Custom Color Tex");
    D3DSURFACE_DESC desc;
    D3DTexture_GetLevelDesc(pTexture, 0, &desc);
    m_width = static_cast<uint16_t>(desc.m_width);
    m_height = static_cast<uint16_t>(desc.m_height);
    m_mipCount = static_cast<uint8_t>(((pTexture->m_levels >> 6) & 0xF) + 1);
    m_pTexture = pTexture;
    SetDefaultState();
}

/**
 * grcTextureXenon::grcTextureXenon @ 0x8215F220 | size: 0x378
 *
 * Loads an image. "none" and "nonresident" are not files but stand for a plain white and a plain
 * half-transparent texture; white is also used if the size is not a multiple of 4.
 */
grcTextureXenon::grcTextureXenon(const char* pName) : grcTexture(kStandard) {
    grcImage* pImage = nullptr;
    {
        AlternateAllocatorScope scope;
        if (strcmp(pName, "none") != 0 && strcmp(pName, "nonresident") != 0) {
            pImage = grcImage::Load(pName);
        }
    }
    if (pImage != nullptr && ((pImage->m_width & 3) != 0 || (pImage->m_height & 3) != 0)) {
        nop_8240E6D0("grcTextureXenon - Texture '%s' - invalid resolution %d by %d", pName, pImage->m_width,
                     pImage->m_height);
        AlternateAllocatorScope scope;
        pImage->Release();
        pImage = nullptr;
    }
    if (pImage == nullptr) {
        const uint32_t color = strcmp(pName, "nonresident") != 0 ? 0xFFFFFFFF : 0x40FFFFFF;
        {
            AlternateAllocatorScope scope;
            pImage = grcImage::Create(32, 32, 1, grcImage::kA8R8G8B8, grcImage::kStandard, 0, 0);
        }
        uint32_t* const pPixels = static_cast<uint32_t*>(pImage->m_pBits);
        for (int i = 0; i < 32 * 32; ++i) {
            pPixels[i] = color;
        }
    }
    Init(pName, pImage);
    AlternateAllocatorScope scope;
    pImage->Release();
}

/** grcTextureXenon::grcTextureXenon @ 0x8215FD68 | size: 0x108 — from a resource file */
grcTextureXenon::grcTextureXenon(const grcResourceMap& map) : grcTexture(map) {
    map.Fixup(m_pName);
    map.Fixup(m_pTexture);
    // Addresses of the contents move by whole pages; the low bits are other settings.
    const uint32_t address = m_pTexture->GetAddress();
    m_pTexture->m_address += static_cast<int32_t>(map.GetOffset(address)) >> 12 << 12;
    const uint32_t mipAddress = m_pTexture->GetMipAddress();
    if (mipAddress != 0) {
        m_pTexture->m_mipAddress += static_cast<int32_t>(map.GetOffset(mipAddress)) >> 12 << 12;
    }
}

/** grcTextureXenon::~grcTextureXenon @ 0x8215F198 | size: 0x88 */
grcTextureXenon::~grcTextureXenon() {
    if (m_pTexture != nullptr) {
        grcDevice_ReleaseTexture(&m_pTexture);
    }
    if (m_pName != nullptr) {
        rage_free(m_pName);
    }
}

/** Textures whose size is not a power of two cannot repeat. */
inline void grcTextureXenon::SetDefaultState() {
    const bool clamps = !IsPowerOfTwo(m_width) || !IsPowerOfTwo(m_height);
    m_bClampU = clamps;
    m_bClampV = clamps;
    m_filter = 1;
    m_lodBias = 0.0f;
}

/** grcTextureXenon::GetFormat @ 0x8215F598 | size: 0x120 */
D3DFORMAT grcTextureXenon::GetFormat(const grcImage* pImage) {
    switch (pImage->m_format) {
    case grcImage::kA8R8G8B8:
    case grcImage::kRGBE8:              return D3DFMT_A8R8G8B8;
    case grcImage::kDXT1:               return D3DFMT_DXT1;
    case grcImage::kDXT3:               return D3DFMT_DXT3;
    case grcImage::kDXT5:               return D3DFMT_DXT5;
    case grcImage::kDXN:                return D3DFMT_DXN;
    case grcImage::kA8:                 return D3DFMT_A8;
    case grcImage::kL8:                 return D3DFMT_L8;
    case grcImage::kL8Linear:           return D3DFMT_LIN_L8;
    case grcImage::kA16B16G16R16F:      return D3DFMT_A16B16G16R16F_EXPAND;
    case grcImage::kA32B32G32R32F:      return D3DFMT_A32B32G32R32F;
    case grcImage::kA32B32G32R32FLinear: return D3DFMT_LIN_A32B32G32R32F;
    case grcImage::kR32F:               return D3DFMT_R32F;
    case grcImage::kG16R16F:            return D3DFMT_G16R16F;
    case grcImage::kG16R16:             return D3DFMT_G16R16;
    default:                            return D3DFMT_UNKNOWN;
    }
}

/** The library cannot tile the "expand" format; the layout is that of the plain one. @ 0x8215F6B8 | size: 0x20 */
static D3DFORMAT GetTileFormat(D3DFORMAT format) {
    return format == D3DFMT_A16B16G16R16F_EXPAND ? D3DFMT_A16B16G16R16F : format;
}

static inline void InvalidateGpuCache(D3DResource* pTexture) {
    D3DResource_InvalidateGpuCache(pTexture, pTexture->GetAddress(), pTexture->GetMipAddress());
}

/** grcTextureXenon::Init @ 0x8215F6D8 | size: 0x3D8 — makes the texture and copies the image */
bool grcTextureXenon::Init(const char* pName, const grcImage* pImage) {
    const D3DFORMAT format = GetFormat(pImage);
    m_pName = rage_strDuplicate(pName);
    const uint8_t type = static_cast<uint8_t>(pImage->m_type);

    int layerCount = 0;
    for (const grcImage* pLayer = pImage; pLayer != nullptr; pLayer = pLayer->m_pNextLayer) {
        ++layerCount;
    }
    m_extraLayers = static_cast<uint8_t>(layerCount - 1);

    const int mipCount = pImage->GetExtraMipCount() + 1;
    grcDevice_CreateTexture(pImage->m_width, pImage->m_height, pImage->m_depth, mipCount, 4, format, 1, type,
                            &m_pTexture);
    {
        AlternateAllocatorScope scope;
        const bool isTiled = (format & 0x100) != 0;
        int layer = 0;
        for (const grcImage* pLayer = pImage; pLayer != nullptr; pLayer = pLayer->m_pNextLayer, ++layer) {
            XGTEXTURE_DESC desc;
            XGGetTextureDesc(m_pTexture, 0, &desc);
            const grcImage* pMip = pLayer;
            for (int level = 0; level < pLayer->GetExtraMipCount() + 1; ++level, pMip = pMip->m_pNextMip) {
                void* pBits;
                uint32_t rowPitch;
                uint32_t slicePitch;
                uint32_t unk;
                D3DTexture_LockLevel(m_pTexture, type == grcImage::kCube ? layer : 0, level, 0, &pBits, &rowPitch,
                                     &slicePitch, &unk);
                // Images that are not tiled are not copied.
                if (isTiled) {
                    const uint32_t pitch = desc.m_width / desc.m_widthInBlocks * pMip->m_stride;
                    const uint32_t gpuFormat = GetTileFormat(desc.m_format) & 0x3F;
                    if (type == grcImage::kVolume) {
                        const D3DBOX box = {0, 0, desc.m_width >> level, desc.m_height >> level,
                                            0, desc.m_depth >> level};
                        const XGPOINT3D origin = {0, 0, 0};
                        XGTileVolumeTextureLevel(desc.m_width, desc.m_height, desc.m_depth, level, gpuFormat, 0, pBits,
                                                 &origin, pMip->m_pBits, pitch, slicePitch, &box);
                    } else {
                        XGTileTextureLevel(desc.m_width, desc.m_height, level, gpuFormat, 0, pBits, nullptr,
                                           pMip->m_pBits, pitch, nullptr);
                    }
                }
                InvalidateGpuCache(m_pTexture);
            }
        }
    }

    m_width = pImage->m_width;
    m_height = pImage->m_height;
    m_mipCount = static_cast<uint8_t>(pImage->GetExtraMipCount() + 1);
    SetDefaultState();
    return true;
}

/** grcTextureXenon::GetName @ 0x8215D6A8 | size: 0x8 — the code of grcTextureReferenceBase::GetName */
const char* grcTextureXenon::GetName() const {
    return m_pName;
}

/** grcTextureXenon::Bind @ 0x8215FB88 | size: 0x110 */
void grcTextureXenon::Bind(int sampler) {
    m_lastUsedFrame = g_grcFrameCounter;
    D3DDevice_SetTexture(g_pD3DDevice, sampler, m_pTexture);
    SetSampler(sampler, m_bClampU, m_bClampV, m_filter != 0, m_lodBias + g_textureLodBias);
}

/** grcTextureXenon::GetWidth @ 0x8215DD58 | size: 0x8 — shared with grcRenderTargetXenon */
int grcTextureXenon::GetWidth() const {
    return m_width;
}

/** grcTextureXenon::GetHeight @ 0x8215DD60 | size: 0x8 — shared with grcRenderTargetXenon */
int grcTextureXenon::GetHeight() const {
    return m_height;
}

/** grcTextureXenon::SetWrap @ 0x8215DDB8 | size: 0x10 */
void grcTextureXenon::SetWrap(bool clampU, bool clampV) {
    m_bClampU = clampU;
    m_bClampV = clampV;
}

/** grcTextureXenon::GetWrap @ 0x8215DDC8 | size: 0x18 */
void grcTextureXenon::GetWrap(bool& clampU, bool& clampV) const {
    clampU = m_bClampU;
    clampV = m_bClampV;
}

/** grcTextureXenon::SetFilter @ 0x8215DDE0 | size: 0x8 */
void grcTextureXenon::SetFilter(int filter) {
    m_filter = static_cast<uint8_t>(filter);
}

/** grcTextureXenon::GetFilter @ 0x8215DDE8 | size: 0x8 */
int grcTextureXenon::GetFilter() const {
    return m_filter;
}

/** grcTextureXenon::SetLodBias @ 0x82122748 | size: 0x8 */
void grcTextureXenon::SetLodBias(float bias) {
    m_lodBias = bias;
}

/** grcTextureXenon::GetLodBias @ 0x8215DDF0 | size: 0x10 — the second value is not set */
void grcTextureXenon::GetLodBias(float& bias, int&) const {
    bias = m_lodBias;
}

/** grcTextureXenon::GetTexturePtr @ 0x8215FC98 | size: 0x18 */
D3DResource* grcTextureXenon::GetTexturePtr() {
    m_lastUsedFrame = g_grcFrameCounter;
    return m_pTexture;
}

/** grcTextureXenon::LockRect @ 0x8215FAB0 | size: 0xC0 — always locks the first layer */
bool grcTextureXenon::LockRect(int layer, int mipLevel, grcTextureLock& lock) {
    void* pBits;
    uint32_t rowPitch;
    uint32_t slicePitch;
    uint32_t unk;
    D3DTexture_LockLevel(m_pTexture, 0, mipLevel, 0, &pBits, &rowPitch, &slicePitch, &unk);
    D3DSURFACE_DESC desc;
    D3DTexture_GetLevelDesc(m_pTexture, mipLevel, &desc);
    if (m_pTexture == nullptr) {
        return false;
    }
    lock.m_mipLevel = mipLevel;
    lock.m_pBits = pBits;
    lock.m_pitch = rowPitch;
    lock.m_bitsPerPixel = desc.m_format == D3DFMT_DXT1 ? 4 : 8;
    lock.m_format = desc.m_format;
    lock.m_layer = layer;
    lock.m_width = desc.m_width;
    lock.m_height = desc.m_height;
    return true;
}

/** grcTextureXenon::UnlockRect @ 0x8215FB70 | size: 0x18 */
void grcTextureXenon::UnlockRect(const grcTextureLock&) {
    InvalidateGpuCache(m_pTexture);
}

// ── grcRenderTargetXenon ─────────────────────────────────────────────────────────────────────────

/** Empty; filled in by InitFromBackBuffer or InitFromDepthBuffer. */
grcRenderTargetXenon::grcRenderTargetXenon()
    : m_pName(nullptr), m_width(0), m_height(0), m_unk18(0), m_bClampU(true), m_bClampV(true), m_filter(0),
      m_pSurface(nullptr), m_layer(0) {}

/** grcRenderTargetXenon::grcRenderTargetXenon @ 0x8215E7F0 | size: 0x320 */
grcRenderTargetXenon::grcRenderTargetXenon(const char* pName, uint32_t type, int width, int height, int bitsPerPixel,
                                           const grcRenderTargetParams* pParams) {
    m_pName = rage_strDuplicate(pName);
    m_width = static_cast<uint16_t>(width);
    m_height = static_cast<uint16_t>(height);
    m_type = type;
    m_pSurface = nullptr;
    m_pTexture = nullptr;

    bool hasSurface = true;
    bool hasTexture = true;
    bool hasHierarchicalZ = true;
    bool isFloat = false;
    uint32_t multiSample = 0;  // D3DMULTISAMPLE_NONE
    if (pParams != nullptr) {
        hasSurface = pParams->m_bHasSurface;
        hasTexture = pParams->m_bHasTexture;
        hasHierarchicalZ = pParams->m_bHierarchicalZ;
        isFloat = pParams->m_bFloat;
        multiSample = pParams->m_multiSample == 4 ? 2 : pParams->m_multiSample == 2 ? 1 : 0;
    }
    uint32_t format;
    if (pParams != nullptr && pParams->m_format != 0) {
        format = pParams->m_format;
    } else if (isFloat) {
        format = bitsPerPixel == 32 ? 4 : 3;
    } else {
        format = bitsPerPixel == 32 ? 2 : 1;
    }
    m_bClampU = true;
    m_bClampV = true;
    m_filter = 1;

    D3DSURFACE_PARAMETERS parameters = {0, 0, 0};
    const D3DSURFACE_PARAMETERS* pSurfaceParameters = nullptr;
    if (pParams != nullptr && pParams->m_bPlaceAfter) {
        pSurfaceParameters = &parameters;
        if (pParams->m_pPrevious != nullptr) {
            const D3DResource* const pPrevious = pParams->m_pPrevious->m_pSurface;
            const uint32_t kTileSize = 5120;
            parameters.m_base = (pPrevious->m_size + kTileSize - 1) / kTileSize + (pPrevious->m_base & 0xFFF);
        } else {
            parameters.m_base = g_pDepthBufferSurface->m_base & 0xFFF;
        }
    }

    switch (type) {
    case kDepthBuffer:
        if (!hasHierarchicalZ) {
            parameters.m_hierarchicalZBase = 0xFFFFFFFF;
        }
        if (hasSurface) {
            m_pSurface = D3DDevice_CreateSurface(width, height, bitsPerPixel == 32 ? g_depthBufferFormat : D3DFMT_D16,
                                                 multiSample, pSurfaceParameters);
        }
        if (hasTexture) {
            m_pTexture = D3DDevice_CreateTexture(width, height, 1, 1, 1, g_depthBufferFormat, 0, 3);
            if (m_pTexture == nullptr) {
                nop_8240E6D0("Unable to create backup texture for depth render target");
            }
        }
        break;
    case kFrontBuffer:
    case kPermanent:
    case kCubeMap:
        if (type == kFrontBuffer) {
            m_pSurface = g_pBackBufferSurface;
            D3DResource_AddRef(m_pSurface);
        } else if (hasSurface) {
            m_pSurface =
                D3DDevice_CreateSurface(width, height, s_surfaceFormats[format], multiSample, pSurfaceParameters);
        }
        if (hasTexture && grcDevice_CreateTexture(width, height, 1, 1, 1, s_textureFormats[format], 0,
                                                  type == kCubeMap ? grcImage::kCube : grcImage::kStandard,
                                                  &m_pTexture) < 0) {
            nop_8240E6D0("Unable to create backup texture for rendertarget");
        }
        break;
    default:
        nop_8240E6D0("unsupported render target type %d", type);
        break;
    }
}

/** grcRenderTargetXenon::~grcRenderTargetXenon @ 0x8215E750 | size: 0xA0 */
grcRenderTargetXenon::~grcRenderTargetXenon() {
    rage_free(m_pName);
    if (m_pTexture != nullptr) {
        grcDevice_ReleaseTexture(&m_pTexture);
    }
    if (m_pSurface != nullptr) {
        D3DResource_Release(m_pSurface);
    }
}

/** What a surface looks like, also if it is a level of a texture. */
static inline void GetSurfaceDesc(D3DResource* pSurface, D3DSURFACE_DESC* pDesc) {
    if ((pSurface->m_common & D3DResource::kSurfaceOfTexture) != 0) {
        D3DTexture_GetLevelDesc(pSurface->m_pParent, (pSurface->m_levels >> 2) & 0xF, pDesc);
    } else {
        D3DTexture_GetLevelDesc(pSurface, 0, pDesc);
    }
}

/** grcRenderTargetXenon::InitFromDepthBuffer @ 0x8215EEB8 | size: 0xE8 */
void grcRenderTargetXenon::InitFromDepthBuffer() {
    D3DResource* const pSurface = g_pDepthBufferSurface;
    m_pName = rage_strDuplicate("Custom Depth Tgt");
    D3DSURFACE_DESC desc;
    GetSurfaceDesc(pSurface, &desc);
    m_pSurface = pSurface;
    m_width = static_cast<uint16_t>(desc.m_width);
    m_height = static_cast<uint16_t>(desc.m_height);
    m_type = kDepthBuffer;
    m_bClampU = true;
    m_bClampV = true;
    m_filter = 1;
    m_pTexture = nullptr;
    if (grcDevice_CreateTexture(desc.m_width, desc.m_height, 1, 1, 1, g_depthBufferFormat, 0, 0, &m_pTexture) < 0) {
        nop_8240E6D0("Unable to create backup texture for depth render target");
    }
}

/** grcRenderTargetXenon::InitFromBackBuffer @ 0x8215EFA0 | size: 0x108 */
void grcRenderTargetXenon::InitFromBackBuffer() {
    D3DResource* const pSurface = g_pBackBufferSurface;
    m_pName = rage_strDuplicate("Custom Color Tgt");
    D3DSURFACE_DESC desc;
    GetSurfaceDesc(pSurface, &desc);
    m_pSurface = pSurface;
    m_bClampU = true;
    m_bClampV = true;
    m_filter = 1;
    m_width = static_cast<uint16_t>(desc.m_width);
    m_height = static_cast<uint16_t>(desc.m_height);
    m_type = kPermanent;
    m_pTexture = nullptr;
    const D3DFORMAT format =
        desc.m_format == D3DFMT_A2B10G10R10F_EDRAM ? D3DFMT_A16B16G16R16F_EXPAND : desc.m_format;
    if (grcDevice_CreateTexture(desc.m_width, desc.m_height, 1, 1, 1, format, 0, 0, &m_pTexture) < 0) {
        nop_8240E6D0("Unable to create backup texture for rendertarget");
    }
}

/** grcRenderTargetXenon::Bind @ 0x8215EB28 | size: 0x100 */
void grcRenderTargetXenon::Bind(int sampler) {
    m_lastUsedFrame = g_grcFrameCounter;
    D3DDevice_SetTexture(g_pD3DDevice, sampler, m_pTexture);
    SetSampler(sampler, m_bClampU, m_bClampV, m_filter != 0, 0.0f);
}

/** grcRenderTargetXenon::GetWidth @ 0x8215DD58 | size: 0x8 */
int grcRenderTargetXenon::GetWidth() const {
    return m_width;
}

/** grcRenderTargetXenon::GetHeight @ 0x8215DD60 | size: 0x8 */
int grcRenderTargetXenon::GetHeight() const {
    return m_height;
}

/** grcRenderTargetXenon::SetWrap @ 0x8215DD68 | size: 0x10 */
void grcRenderTargetXenon::SetWrap(bool clampU, bool clampV) {
    m_bClampU = clampU;
    m_bClampV = clampV;
}

/** grcRenderTargetXenon::GetWrap @ 0x8215DD78 | size: 0x18 */
void grcRenderTargetXenon::GetWrap(bool& clampU, bool& clampV) const {
    clampU = m_bClampU;
    clampV = m_bClampV;
}

/** grcRenderTargetXenon::SetFilter @ 0x8215DD90 | size: 0x20 */
void grcRenderTargetXenon::SetFilter(int filter) {
    m_filter = static_cast<uint8_t>(filter < 2 ? filter : 2);
}

/** grcRenderTargetXenon::GetFilter @ 0x8215DDB0 | size: 0x8 */
int grcRenderTargetXenon::GetFilter() const {
    return m_filter;
}

/** grcRenderTargetXenon::GetTexturePtr @ 0x8215EB10 | size: 0x18 */
D3DResource* grcRenderTargetXenon::GetTexturePtr() {
    m_lastUsedFrame = g_grcFrameCounter;
    return m_pTexture;
}

/**
 * grcRenderTargetXenon::Resolve @ 0x8215EC28 | size: 0x290
 *
 * Copies the surface to the texture. With pFlags the surface is cleared as well.
 */
void grcRenderTargetXenon::Resolve(const grcResolveFlags* pFlags, int index) {
    if (m_pTexture == nullptr) {
        return;
    }
    if (m_type == kDepthBuffer) {
        if (pFlags != nullptr) {
            const uint32_t flags = D3DRESOLVE_DEPTHSTENCIL | (pFlags->m_bClearDepth ? D3DRESOLVE_CLEARDEPTHSTENCIL : 0);
            const float depth = IsDepthReversed() ? 1.0f - pFlags->m_depth : pFlags->m_depth;
            D3DDevice_Resolve(g_pD3DDevice, flags, nullptr, m_pTexture, nullptr, 0, 0, nullptr, depth,
                              pFlags->m_stencil, nullptr);
        } else {
            D3DDevice_Resolve(g_pD3DDevice, D3DRESOLVE_DEPTHSTENCIL, nullptr, m_pTexture, nullptr, 0, 0, nullptr, 0.0f,
                              0, nullptr);
        }
        return;
    }
    if (pFlags != nullptr) {
        uint32_t flags = s_resolveSources[index];
        if (pFlags->m_bClearColor) {
            flags |= D3DRESOLVE_CLEARRENDERTARGET;
        }
        if (pFlags->m_bClearDepth) {
            flags |= D3DRESOLVE_CLEARDEPTHSTENCIL;
        }
        const float kByteToUnit = 1.0f / 255.0f;
        const uint32_t color = pFlags->m_color;
        const float clearColor[4] = {
            static_cast<float>((color >> 16) & 0xFF) * kByteToUnit,
            static_cast<float>((color >> 8) & 0xFF) * kByteToUnit,
            static_cast<float>(color & 0xFF) * kByteToUnit,
            static_cast<float>(color >> 24) * kByteToUnit,
        };
        const float depth = IsDepthReversed() ? 1.0f - pFlags->m_depth : pFlags->m_depth;
        D3DDevice_Resolve(g_pD3DDevice, flags, nullptr, m_pTexture, nullptr, 0, m_layer, clearColor, depth,
                          pFlags->m_stencil, nullptr);
    } else {
        D3DDevice_Resolve(g_pD3DDevice, s_resolveSources[index], nullptr, m_pTexture, nullptr, 0, m_layer, nullptr,
                          0.0f, 0, nullptr);
    }
}

// ── grcTextureFactoryXenon ───────────────────────────────────────────────────────────────────────

/** grcTextureFactoryXenon::grcTextureFactoryXenon @ 0x8215DE00 | size: 0x2E0 */
grcTextureFactoryXenon::grcTextureFactoryXenon()
    : m_pSavedDepthSurface(nullptr), m_savedScreenWidth(0), m_savedScreenHeight(0), m_unk34(0),
      m_pDepthTarget(nullptr) {
    for (int i = 0; i < 4; ++i) {
        m_pSavedSurfaces[i] = nullptr;
        m_pRenderTargets[i] = nullptr;
    }
    m_pBackBuffer = new grcRenderTargetXenon;
    m_pBackBuffer->InitFromBackBuffer();
    D3DResource_AddRef(g_pBackBufferSurface);
    m_pBackBufferDepth = new grcRenderTargetXenon;
    m_pBackBufferDepth->InitFromDepthBuffer();
    D3DResource_AddRef(g_pDepthBufferSurface);
    for (int i = 0; i < 2; ++i) {
        m_pFrontBuffers[i] = new grcTextureXenon(g_pFrontBuffers[i]);
        D3DResource_AddRef(g_pFrontBuffers[i]);
    }
}

/** grcTextureFactoryXenon::~grcTextureFactoryXenon @ 0x8215E0E0 | size: 0xA0 */
grcTextureFactoryXenon::~grcTextureFactoryXenon() {
    m_pBackBuffer->Release();
    m_pBackBufferDepth->Release();
    m_pFrontBuffers[1]->Release();
    m_pFrontBuffers[0]->Release();
}

/** grcTextureFactoryXenon::Create @ 0x8215E180 | size: 0xE0 */
grcTexture* grcTextureFactoryXenon::Create(const char* pName) {
    char path[256];
    phNormalizePath(path, pName, sizeof(path));
    if (grcTexture* pReference = LookupReference(path)) {
        return pReference;
    }
    grcTexture* const pTexture = new grcTextureXenon(path);
    if (pTexture != nullptr) {
        if (const grcTextureTune* pTune = FindTune(path)) {
            pTexture->SetWrap(pTune->m_bWrapU, pTune->m_bWrapV);
            pTexture->SetLodBias(pTune->m_lodBias);
        }
    }
    return pTexture;
}

/** grcTextureFactoryXenon::Create @ 0x8215E260 | size: 0xA8 */
grcTexture* grcTextureFactoryXenon::Create(const grcImage* pImage) {
    return new grcTextureXenon(pImage);
}

/** grcTextureFactoryXenon::CreateRenderTarget @ 0x8215E308 | size: 0x88 */
grcRenderTarget* grcTextureFactoryXenon::CreateRenderTarget(const char* pName, uint32_t type, int width, int height,
                                                            int bitsPerPixel, const grcRenderTargetParams* pParams) {
    return new grcRenderTargetXenon(pName, type, width, height, bitsPerPixel, pParams);
}

/**
 * grcTextureFactoryXenon::LockRenderTarget @ 0x8215E390 | size: 0x198
 *
 * Drawing goes to pColor and, if lockDepth, to pDepth until UnlockRenderTarget. layer is the face of
 * a cube map. While target 0 is locked, the screen size is that of the target.
 */
void grcTextureFactoryXenon::LockRenderTarget(int index, grcRenderTarget* pColor, grcRenderTarget* pDepth,
                                              uint32_t layer, bool lockDepth) {
    grcRenderTargetXenon* const pColorTarget = static_cast<grcRenderTargetXenon*>(pColor);
    grcRenderTargetXenon* const pDepthTarget = static_cast<grcRenderTargetXenon*>(pDepth);

    D3DResource* const pOldSurface = g_pD3DDevice->m_pRenderTargets[index];
    if (pOldSurface != nullptr) {
        D3DResource_AddRef(pOldSurface);
    }
    m_pSavedSurfaces[index] = pOldSurface;

    D3DResource* const pColorSurface = pColorTarget != nullptr ? pColorTarget->m_pSurface : nullptr;
    D3DResource* const pDepthSurface = pDepthTarget != nullptr && lockDepth ? pDepthTarget->m_pSurface : nullptr;
    if (pColorTarget != nullptr) {
        pColorTarget->m_layer = layer;
    }
    if (pDepthTarget != nullptr && lockDepth) {
        pDepthTarget->m_layer = layer;
    }
    grcDevice_SetRenderTarget(index, pColorSurface);

    if (index == 0) {
        if (lockDepth) {
            D3DResource* const pOldDepth = g_pD3DDevice->m_pDepthStencilSurface;
            if (pOldDepth != nullptr) {
                D3DResource_AddRef(pOldDepth);
            }
            m_pSavedDepthSurface = pOldDepth;
            D3DDevice_SetDepthStencilSurface(g_pD3DDevice, pDepthSurface);
            m_pDepthTarget = pDepthTarget;
        }
        m_savedScreenWidth = g_screenWidth;
        m_savedScreenHeight = g_screenHeight;
        if (grcRenderTarget* pTarget = pColor != nullptr ? pColor : pDepth) {
            const int height = pTarget->GetHeight();
            const int width = pTarget->GetWidth();
            g_screenHeight = height;
            g_screenWidth = width;
        }
        m_bDepthLocked = lockDepth;
    }
    m_pRenderTargets[index] = pColorTarget;
}

/** grcTextureFactoryXenon::UnlockRenderTarget @ 0x8215E528 | size: 0x160 */
void grcTextureFactoryXenon::UnlockRenderTarget(int index, const grcResolveFlags* pFlags) {
    if (index == 0 && m_bDepthLocked && m_pDepthTarget != nullptr) {
        // With a colour target the clear happens in the second copy.
        m_pDepthTarget->Resolve(m_pRenderTargets[0] != nullptr ? nullptr : pFlags, 0);
    }
    if (m_pRenderTargets[index] != nullptr) {
        if (pFlags != nullptr) {
            grcResolveFlags flags = *pFlags;
            if (m_pDepthTarget == nullptr) {
                flags.m_bClearDepth = false;
            }
            m_pRenderTargets[index]->Resolve(&flags, index);
        } else {
            m_pRenderTargets[index]->Resolve(nullptr, index);
        }
    }
    if (index == 0) {
        if (m_bDepthLocked) {
            D3DDevice_SetDepthStencilSurface(g_pD3DDevice, m_pSavedDepthSurface);
            D3DResource_Release(m_pSavedDepthSurface);
        }
        m_pSavedDepthSurface = nullptr;
        g_screenWidth = m_savedScreenWidth;
        g_screenHeight = m_savedScreenHeight;
    }
    grcDevice_SetRenderTarget(index, m_pSavedSurfaces[index]);
    if (m_pSavedSurfaces[index] != nullptr) {
        D3DResource_Release(m_pSavedSurfaces[index]);
    }
    m_pSavedSurfaces[index] = nullptr;
}

/** grcTextureFactoryXenon::GetBackBuffer @ 0x8215E688 | size: 0x58 */
const grcTexture* grcTextureFactoryXenon::GetBackBuffer(bool resolve) {
    if (resolve) {
        m_pBackBuffer->Resolve(nullptr, 0);
    }
    return m_pBackBuffer;
}

/** grcTextureFactoryXenon::GetFrontBuffer @ 0x8215E6E0 | size: 0x18 — the one that is not drawn to now */
const grcTexture* grcTextureFactoryXenon::GetFrontBuffer() {
    return m_pFrontBuffers[1 - g_frontBufferIndex];
}

/** grcTextureFactoryXenon::GetBackBufferDepth @ 0x8215E6F8 | size: 0x58 */
const grcTexture* grcTextureFactoryXenon::GetBackBufferDepth(bool resolve) {
    if (resolve) {
        m_pBackBufferDepth->Resolve(nullptr, 0);
    }
    return m_pBackBufferDepth;
}

/** grcTextureFactoryXenon::PlaceTexture @ 0x8215FCB0 | size: 0xB8 — for textures in a loaded resource file */
void grcTextureFactoryXenon::PlaceTexture(const grcResourceMap& map, grcTexture** ppTextures, int count) {
    for (int i = 0; i < count; ++i) {
        map.Fixup(ppTextures[i]);
        grcTexture* const pTexture = ppTextures[i];
        if (pTexture == nullptr) {
            continue;
        }
        switch (pTexture->m_resourceType) {
        case grcTexture::kStandard:
            new (pTexture) grcTextureXenon(map);
            break;
        case grcTexture::kRenderTarget:
            break;
        case grcTexture::kReference:
            new (pTexture) grcTextureReference(map);
            break;
        default:
            nop_8240E6D0("Bad resource type %d in grcTextureFactoryXenon::PlaceTexture", pTexture->m_resourceType);
            break;
        }
    }
}
