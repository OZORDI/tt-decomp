/**
 * d3d_device.hpp — The part of the Direct3D device that inline library code reads
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * On the Xbox 360 a render state is a byte offset into a table of setter functions at the start of
 * the device, so setting one is a direct call through the table. The state names and their numbers
 * are those of the Xbox 360 Direct3D 9 headers; they match the offsets the game uses.
 */
#pragma once

#include <cstdint>

enum D3DRENDERSTATETYPE {
    D3DRS_ZENABLE = 0x28,
    D3DRS_ZFUNC = 0x2C,
    D3DRS_ZWRITEENABLE = 0x30,
    D3DRS_FILLMODE = 0x34,
    D3DRS_CULLMODE = 0x38,
    D3DRS_ALPHABLENDENABLE = 0x3C,
    D3DRS_SRCBLEND = 0x48,
    D3DRS_DESTBLEND = 0x4C,
    D3DRS_BLENDOP = 0x50,
    D3DRS_ALPHATESTENABLE = 0x60,
    D3DRS_ALPHAREF = 0x64,
    D3DRS_ALPHAFUNC = 0x68,
    D3DRS_STENCILENABLE = 0x6C,
    D3DRS_STENCILPASS = 0x7C,
    D3DRS_STENCILFUNC = 0x80,
    D3DRS_STENCILREF = 0x84,
    D3DRS_CLIPPLANEENABLE = 0xAC,
    D3DRS_COLORWRITEENABLE = 0xD4,
    D3DRS_VIEWPORTENABLE = 0x134,
    D3DRS_HIGHPRECISIONBLENDENABLE = 0x138,
    D3DRS_HALFPIXELOFFSET = 0x148,
    D3DRS_ALPHATOMASKENABLE = 0x154,
    D3DRS_ALPHATOMASKOFFSETS = 0x158,
    D3DRS_GUARDBAND_X = 0x15C,
    D3DRS_GUARDBAND_Y = 0x160,
    D3DRS_HISTENCILENABLE = 0x16C,
    D3DRS_HISTENCILWRITEENABLE = 0x170,
    D3DRS_HISTENCILFUNC = 0x174,
    D3DRS_HISTENCILREF = 0x178,
    D3DRS_PRESENTIMMEDIATETHRESHOLD = 0x180,
};

enum D3DSAMPLERSTATETYPE {
    D3DSAMP_ADDRESSU = 0x00,
    D3DSAMP_ADDRESSV = 0x04,
    D3DSAMP_ADDRESSW = 0x08,
    D3DSAMP_MAGFILTER = 0x10,
    D3DSAMP_MINFILTER = 0x14,
    D3DSAMP_MIPFILTER = 0x18,
    D3DSAMP_MIPMAPLODBIAS = 0x1C,
    D3DSAMP_MAXANISOTROPY = 0x24,
    D3DSAMP_MAGFILTERZ = 0x28,
    D3DSAMP_MINFILTERZ = 0x2C,
    D3DSAMP_SEPARATEZFILTERENABLE = 0x30,
    D3DSAMP_TRILINEARTHRESHOLD = 0x38,
};

struct D3DResource;

struct D3DVIEWPORT9 {
    uint32_t m_x, m_y, m_width, m_height;  // +0x00
    float    m_minZ, m_maxZ;               // +0x10
};

struct D3DVertexShader {
    uint32_t m_hostShader;  // +0x00  number of the renderer on the host
    int32_t  m_refCount;  // +0x04
};
struct D3DPixelShader {
    uint32_t m_hostShader;  // +0x00  number of the renderer on the host
    int32_t  m_refCount;  // +0x04
};

struct D3DVertexDeclaration {
    uint32_t m_elementCount;   // named by its use on the host
    int32_t  m_refCount;  // +0x04
};

struct D3DDevice {
    typedef void (*RenderStateSetter)(D3DDevice* pDevice, uint32_t value);
    typedef void (*SamplerStateSetter)(D3DDevice* pDevice, uint32_t sampler, uint32_t value);

    uint32_t           m_commandWrite;           // +0x000  address of the next command
    uint32_t           m_skippedBeforeRefCount[2];
    uint32_t           m_refCount;               // +0x00C
    uint64_t           m_dirtyVertexConstants;   // +0x010  one bit for 4 registers, the first ones in the highest
    uint32_t           m_skippedBeforeSetRenderState[(0x60 - 0x18) / 4];
    RenderStateSetter  m_aSetRenderState[97];    // +0x060
    SamplerStateSetter m_aSetSamplerState[20];   // +0x1E4
    uint32_t           m_skippedBeforeVertexConstants[(0x780 - 0x234) / 4];
    float              m_vertexConstants[256][4];  // +0x780
    uint32_t           m_skippedBeforeOwnerThread[(0x2888 - 0x1780) / 4];
    uint32_t           m_ownerThreadId;          // +0x2888
    uint32_t           m_skippedBeforeCurrentFence[4];
    uint32_t           m_currentFence;           // +0x289C
    uint32_t           m_skippedBeforeIndices[(0x30F4 - 0x28A0) / 4];
    D3DResource*       m_pIndices;               // +0x30F4
    D3DResource*       m_pRenderTargets[4];      // +0x30F8
    D3DResource*       m_pDepthStencilSurface;   // +0x3108
    struct { uint32_t m_offset; D3DResource* m_pBuffer; } m_aStreams[16];  // +0x310C
    uint32_t           m_skippedBeforeStreamStrides;
    uint8_t            m_aStreamStrides[16];     // +0x3190
    D3DResource*       m_pTextures[26];          // +0x31A0
    D3DVIEWPORT9       m_viewport;               // +0x3208
    uint32_t           m_skippedBeforePixelShader[(0x3290 - 0x3220) / 4];
    D3DPixelShader*    m_pPixelShader;           // +0x3290
    uint32_t           m_skippedBeforeCommandAfterVertices[(0x3554 - 0x3294) / 4];
    uint32_t           m_commandAfterVertices;   // +0x3554  set by BeginVertices
    uint32_t           m_skippedBeforeVertexShader[(0x4FFC - 0x3558) / 4];
    D3DVertexShader*   m_pVertexShader;          // +0x4FFC
    uint32_t           m_skippedBeforeCreationFlags[0x70 / 4];
    uint32_t           m_creationFlags;          // +0x5070
    uint32_t           m_skippedAtEnd[3];

    void EndVertices() { m_commandWrite = m_commandAfterVertices; }

    void SetRenderState(uint32_t state, uint32_t value) { m_aSetRenderState[state / 4](this, value); }
    /** Takes a resource out of a slot. It stays alive until the GPU has reached the current fence. */
    inline void Unbind(D3DResource*& pSlot);
    void SetSamplerState(uint32_t sampler, uint32_t state, uint32_t value) {
        m_aSetSamplerState[state / 4](this, sampler, value);
    }
};

extern D3DDevice* g_pD3DDevice;  // @ 0x825EB988  the graphics device

/** Shares the 128 registers of the shader processor. 0 and 0 = as usual. @ 0x82357580 */
extern "C" void D3DDevice_SetShaderGPRAllocation(D3DDevice* pDevice, uint32_t flags, uint32_t vertexRegisters,
                                                 uint32_t pixelRegisters);

// The values the library restores after an effect that saved the state. The game changes them so
// that they describe the current defaults. Bit n (highest first) of a pass's masks is entry n.
struct RenderStateDefault {
    uint32_t m_state;  // D3DRENDERSTATETYPE
    uint32_t m_value;
};
struct SamplerStateDefault {
    uint16_t m_sampler;
    uint16_t m_state;  // D3DSAMPLERSTATETYPE
    uint32_t m_value;
};
extern RenderStateDefault g_renderStateCache[87];  // @ 0x825B1F90  device offset, value
extern SamplerStateDefault g_samplerStateCache[20];  // @ 0x825B2248

inline void SetRenderStateDefault(uint32_t state, uint32_t value) {
    for (RenderStateDefault& entry : g_renderStateCache) {
        if (entry.m_state == state) {
            entry.m_value = value;
            return;
        }
    }
}

inline void SetSamplerStateDefault(uint32_t state, uint32_t value) {
    for (SamplerStateDefault& entry : g_samplerStateCache) {
        if (entry.m_state == state) {
            entry.m_value = value;
            return;
        }
    }
}

// ── Resources and library functions ──────────────────────────────────────────────────────────────

enum D3DFORMAT {
    D3DFMT_UNKNOWN = -1,
    D3DFMT_A8 = 0x04900102,
    D3DFMT_A8R8G8B8 = 0x18280186,
    D3DFMT_DXT1 = 0x1A200152,
    D3DFMT_DXT3 = 0x1A200153,
    D3DFMT_DXT5 = 0x1A200154,
    D3DFMT_DXN = 0x1A200171,
    D3DFMT_D16 = 0x1A220158,
    D3DFMT_D24FS8 = 0x1A220197,  // floating point depth; the game stores it reversed
    D3DFMT_A2B10G10R10F_EDRAM = 0x1A2201BF,
    D3DFMT_LIN_A32B32G32R32F = 0x1A22AAA6,
    D3DFMT_A16B16G16R16F_EXPAND = 0x1A22AB5D,
    D3DFMT_A16B16G16R16F = 0x1A22AB60,
    D3DFMT_A32B32G32R32F = 0x1A22ABA6,
    D3DFMT_LIN_L8 = 0x28000002,
    D3DFMT_L8 = 0x28000102,
    D3DFMT_R5G6B5 = 0x28280144,
    D3DFMT_G16R16_EDRAM = 0x2D20AB8D,
    D3DFMT_G16R16 = 0x2D200199,
    D3DFMT_D24S8 = 0x2D200196,
    D3DFMT_G16R16F = 0x2D22AB9F,
    D3DFMT_R16F = 0x2DA2AB5E,
    D3DFMT_R32F = 0x2DA2ABA4,
};

/** Any texture, surface or buffer. */
struct D3DResource {
    enum Common : uint32_t {
        kRefCountMask = 0xFF,
        kGpuBusyMask = 0xF80000,         // number of slots of the device that hold it
        kBinding = 0x80000,              // one of them
        kD3DCreated = 0x1000000,         // made by the library, not by the game with an XG function
        kSurfaceOfTexture = 0x2000000,   // a surface that is a level of m_pParent
        kPhysicalMemory = 0x40000000,    // the game's own mark: memory from the resource allocator
    };

    uint32_t     m_common;       // +0x00
    uint32_t     m_fence;        // +0x04  last use by the GPU
    uint32_t     m_baseFlush;    // +0x08  0xFFFF0000 at first
    uint32_t     m_mipFlush;     // +0x0C  textures only
    uint32_t     m_format0;      // +0x10  first word of the texture fetch constant, see TextureWords
    uint32_t     m_address;      // +0x14  bits 12-31: address of the data
    uint32_t     m_sizes;        // +0x18  third word
    uint32_t     m_swizzle;      // +0x1C  fourth word
    uint32_t     m_levels;       // +0x20  bits 6-9: number of mip levels - 1; of a surface, bits 2-5: its level
    uint32_t     m_mipAddress;   // +0x24  bits 12-31: address of the smaller mip levels
    uint32_t     m_size;         // +0x28  surface: bytes in the fast memory
    D3DResource* m_pParent;      // +0x2C  texture of a surface
    uint32_t     m_surfaceInfo;  // +0x30
    uint32_t     m_base;         // +0x34  surface: bits 0-11: first tile in the fast memory

    uint32_t GetAddress() const { return m_address & 0xFFFFF000; }
    uint32_t GetMipAddress() const { return m_mipAddress & 0xFFFFF000; }
};

/** The part of a resource that a vertex or index buffer has. 20 bytes. */
struct D3DBuffer {
    uint32_t m_common;   // +0x00  as D3DResource
    uint32_t m_fence;    // +0x04
    uint32_t m_baseFlush;  // +0x08  0xFFFF0000 at first
    uint32_t m_address;  // +0x0C  of a vertex buffer: bits 0-1 are 3
    uint32_t m_size;     // +0x10  of a vertex buffer: bits 2-25, and bit 1 is set

    D3DResource* AsResource() { return reinterpret_cast<D3DResource*>(this); }
};

/** What a surface or a texture level looks like. */
struct D3DSURFACE_DESC {
    D3DFORMAT m_format;       // +0x00
    uint32_t  m_type;                // +0x04
    uint32_t  m_usage;               // +0x08
    uint32_t  m_pool;                // +0x0C
    uint32_t  m_multiSampleType;     // +0x10
    uint32_t  m_multiSampleQuality;  // +0x14
    uint32_t  m_width;        // +0x18
    uint32_t  m_height;       // +0x1C
};

/** Place of a new surface in the fast memory. */
struct D3DSURFACE_PARAMETERS {
    uint32_t m_base;                 // +0x00  first tile
    uint32_t m_hierarchicalZBase;    // +0x04  0xFFFFFFFF = none
    int32_t  m_colorExponentBias;    // +0x08
};

struct XGTEXTURE_DESC {
    uint32_t  m_resourceType;        // +0x00
    uint32_t  m_width;               // +0x04
    uint32_t  m_height;              // +0x08
    uint32_t  m_depth;               // +0x0C
    D3DFORMAT m_format;              // +0x10
    uint32_t  m_rowPitch;            // +0x14
    uint32_t  m_slicePitch;          // +0x18
    uint32_t  m_bitsPerPixel;        // +0x1C
    uint32_t  m_widthInBlocks;       // +0x20
    uint32_t  m_heightInBlocks;      // +0x24
    uint32_t  m_depthInBlocks;       // +0x28
    uint32_t  m_bytesPerBlock;       // +0x2C
    int32_t   m_expBias;             // +0x30
    uint32_t  m_flags;               // +0x34
    uint32_t  m_multiSampleType;     // +0x38
};
/** One element of a vertex. */
struct D3DVERTEXELEMENT9 {
    uint16_t m_stream;      // +0x00
    uint16_t m_offset;      // +0x02
    uint32_t m_type;        // +0x04
    uint8_t  m_method;      // +0x08
    uint8_t  m_usage;       // +0x09
    uint8_t  m_usageIndex;  // +0x0A
};
struct D3DPRESENT_PARAMETERS {
    uint32_t  m_backBufferWidth;             // +0x00
    uint32_t  m_backBufferHeight;            // +0x04
    D3DFORMAT m_backBufferFormat;            // +0x08
    uint32_t  m_backBufferCount;             // +0x0C
    uint32_t  m_multiSampleType;             // +0x10
    uint32_t  m_multiSampleQuality;          // +0x14
    uint32_t  m_swapEffect;                  // +0x18
    uint32_t  m_deviceWindow;                // +0x1C
    uint32_t  m_isWindowed;                  // +0x20
    uint32_t  m_enableAutoDepthStencil;      // +0x24
    D3DFORMAT m_autoDepthStencilFormat;      // +0x28
    uint32_t  m_flags;                       // +0x2C
    uint32_t  m_refreshRate;                 // +0x30
    uint32_t  m_presentationInterval;        // +0x34
    uint32_t  m_disableAutoBackBuffer;       // +0x38
    uint32_t  m_disableAutoFrontBuffer;      // +0x3C
    D3DFORMAT m_frontBufferFormat;           // +0x40
    uint32_t  m_frontBufferColorSpace;       // +0x44
    struct {
        uint32_t m_flags, m_primarySize, m_primary, m_secondarySize, m_secondary, m_segmentCount;
    }         m_ringBuffer;                  // +0x48
    uint32_t  m_videoScaler[7];              // +0x60
};
static_assert(sizeof(D3DPRESENT_PARAMETERS) == 0x7C, "D3DPRESENT_PARAMETERS size");
struct XGPOINT3D {
    int32_t m_x, m_y, m_z;
};
struct D3DBOX {
    uint32_t m_left, m_top, m_right, m_bottom, m_front, m_back;
};

// Direct3D itself is a library and is not rewritten. Where a function is internal to it, the name is ours.
extern "C" {
uint32_t D3DResource_AddRef(D3DResource* pResource);                                       // @ 0x82352E78
uint32_t D3DResource_Release(D3DResource* pResource);                                      // @ 0x82352EE0
void     D3DResource_Destroy(D3DResource* pResource);                                      // @ 0x82352708
/** Makes the GPU read the memory of a resource again after it was written. */
void     D3D_UnlockResource(D3DResource* pResource, uint32_t address, uint32_t mipAddress);  // @ 0x82352CC8
/** Waits until the GPU does not use a buffer any more, and returns the address for the processor. The library has no
 *  public name for it. cacheFlags tells the GPU which caches to empty. @ 0x823529E0 */
void*    D3DBuffer_Lock(D3DBuffer* pBuffer, uint32_t fence, uint32_t reason, uint32_t flags, uint32_t address,
                        uint32_t mipAddress, uint32_t firstByte, uint32_t size, uint32_t lockFlags, uint32_t cacheFlags);
D3DBuffer* D3DDevice_CreateVertexBuffer(uint32_t size, uint32_t usage);                    // @ 0x82353010
D3DBuffer* D3DDevice_CreateIndexBuffer(uint32_t size, uint32_t usage, uint32_t format);    // @ 0x82353140
void     D3DDevice_SetViewport(D3DDevice* pDevice, const D3DVIEWPORT9* pViewport);         // @ 0x82355ED0
void     D3DDevice_SetRenderTarget(D3DDevice* pDevice, uint32_t index, D3DResource* pSurface);  // @ 0x82356290
void     D3DDevice_SetDepthStencilSurface(D3DDevice* pDevice, D3DResource* pSurface);      // @ 0x823565F8
void     D3DDevice_SetPixelShader(D3DDevice* pDevice, D3DPixelShader* pShader);            // @ 0x82356F50
void     D3DDevice_SetVertexShader(D3DDevice* pDevice, D3DVertexShader* pShader);           // @ 0x82357240
void     D3DPixelShader_Release(D3DPixelShader* pShader);                                  // @ 0x82356CF0
void     D3DVertexShader_Release(D3DVertexShader* pShader);                                // @ 0x82356DA8
void     D3DTexture_GetLevelDesc(D3DResource* pTexture, uint32_t level, D3DSURFACE_DESC* pDesc);  // @ 0x82358928
// The two last results are not used by the game; the third is the size of a slice.
void     D3DTexture_LockLevel(D3DResource* pTexture, uint32_t face, uint32_t level, uint32_t flags, void** ppBits,
                              uint32_t* pRowPitch, uint32_t* pSlicePitch, uint32_t* pTotalSize);  // @ 0x82358E20
D3DResource* D3DDevice_CreateTexture(uint32_t width, uint32_t height, uint32_t depth, uint32_t levels, uint32_t usage,
                                     D3DFORMAT format, uint32_t pool, uint32_t type);      // @ 0x823593C0
D3DResource* D3DDevice_CreateSurface(uint32_t width, uint32_t height, D3DFORMAT format, uint32_t multiSample,
                                     const D3DSURFACE_PARAMETERS* pParameters);                         // @ 0x823594E0
void     D3DDevice_SetTexture(D3DDevice* pDevice, uint32_t sampler, D3DResource* pTexture);  // @ 0x82359940
void     D3DDevice_Resolve(D3DDevice* pDevice, uint32_t flags, const void* pSourceRect, D3DResource* pTexture,
                           const void* pDestPoint, uint32_t level, uint32_t face, const float* pClearColor,
                           float clearZ, uint32_t clearStencil, const void* pParameters);  // @ 0x8235DD08
void     D3DDevice_SetIndices(D3DDevice* pDevice, D3DBuffer* pIndices);                    // @ 0x82356210
void     D3DDevice_SetStreamSource(D3DDevice* pDevice, uint32_t stream, D3DBuffer* pVertices, uint32_t offset,
                                   uint32_t stride);                                       // @ 0x82356118
void     D3DDevice_DrawIndexedVertices(D3DDevice* pDevice, uint32_t primitiveType, int32_t baseVertex,
                                       uint32_t firstIndex, uint32_t indexCount);          // @ 0x82357B30
/** Until EndExport, vertex shaders may write to the buffer. */
void     D3DDevice_BeginExport(D3DDevice* pDevice, uint32_t flags, D3DBuffer* pBuffer);    // @ 0x82353268
void     D3DDevice_EndExport(D3DDevice* pDevice, uint32_t flags, D3DBuffer* pBuffer);      // @ 0x823533C8
/** Reserves room in the command buffer for vertices; null if there is none. */
void*    D3DDevice_BeginVertices(D3DDevice* pDevice, uint32_t primitiveType, uint32_t count, uint32_t stride);  // @ 0x82357630
void     D3DDevice_SetVertexDeclaration(D3DDevice* pDevice, D3DVertexDeclaration* pDeclaration);  // @ 0x82357400
D3DVertexDeclaration* D3DDevice_CreateVertexDeclaration(const D3DVERTEXELEMENT9* pElements);  // @ 0x82357480
void     D3DDevice_SetVertexShaderConstantF(D3DDevice* pDevice, uint32_t firstRegister, const float* pVectors,
                                            uint32_t count);                               // @ 0x82356928
void     D3DDevice_SetPixelShaderConstantF(D3DDevice* pDevice, uint32_t firstRegister, const float* pVectors,
                                           uint32_t count);                                // @ 0x82356A70
void     D3DDevice_SetVertexShaderConstantB(D3DDevice* pDevice, uint32_t firstRegister, const uint32_t* pValues,
                                            uint32_t count);                               // @ 0x82356BA0
void     D3DDevice_SetPixelShaderConstantB(D3DDevice* pDevice, uint32_t firstRegister, const uint32_t* pValues,
                                           uint32_t count);                                // @ 0x82356BF8
void     D3DDevice_SetClipPlane(D3DDevice* pDevice, uint32_t index, const float* pPlane);  // @ 0x82356858
void     D3DDevice_Clear(D3DDevice* pDevice, uint32_t flags, const void* pRect, const float* pColor, float depth,
                         uint32_t stencil);                                                // @ 0x8235CFD8
void     D3DDevice_BlockUntilIdle(D3DDevice* pDevice);                                     // @ 0x8235AD98
void     D3DDevice_SynchronizeToPresentationInterval(D3DDevice* pDevice);                  // @ 0x8235B5E0
void     D3DDevice_Swap(D3DDevice* pDevice, D3DResource* pFrontBuffer, const void* pParameters);  // @ 0x8235B750
void     D3DDevice_ReleaseBuffers(D3DDevice* pDevice);                                     // @ 0x823666F0
int32_t  D3DDevice_ApplyPresentParameters(D3DDevice* pDevice, const D3DPRESENT_PARAMETERS* pParameters);  // @ 0x82366530
void*    D3D_Allocate(uint32_t size, uint32_t alignment);                                  // @ 0x82359A98
int32_t  D3DDevice_Construct(D3DDevice* pDevice, const D3DPRESENT_PARAMETERS* pParameters);  // @ 0x82366A30
uint32_t D3DDevice_Release(D3DDevice* pDevice);  // @ 0x8235EAD8, returns the number of users that are left
void     D3DDevice_Present(D3DDevice* pDevice);  // @ 0x8235BDC0
void     D3DDevice_Shutdown(D3DDevice* pDevice);                                           // @ 0x82366CA0
void     D3DDevice_BlockOnFence(D3DDevice* pDevice, const uint32_t* pFence);               // @ 0x8235AA78
void     XGTileTextureLevel(uint32_t width, uint32_t height, uint32_t level, uint32_t gpuFormat, uint32_t flags,
                            void* pDest, const void* pPoint, const void* pSource, uint32_t rowPitch,
                            const void* pRect);                                            // @ 0x8243F118
void     XGTileVolumeTextureLevel(uint32_t width, uint32_t height, uint32_t depth, uint32_t level,
                                  uint32_t gpuFormat, uint32_t flags, void* pDest, const XGPOINT3D* pPoint,
                                  const void* pSource, uint32_t rowPitch, uint32_t slicePitch,
                                  const D3DBOX* pBox);                                     // @ 0x82447868
void     XGGetTextureDesc(const D3DResource* pTexture, uint32_t level, XGTEXTURE_DESC* pDesc);  // @ 0x8243FD80
void     XGSetTextureHeader(uint32_t width, uint32_t height, uint32_t levels, uint32_t usage, D3DFORMAT format,
                            uint32_t pool, uint32_t baseOffset, uint32_t mipOffset, uint32_t pitch,
                            D3DResource* pTexture, uint32_t* pBaseSize, uint32_t* pMipSize);  // @ 0x8243F538
void     XGSetCubeTextureHeader(uint32_t edgeLength, uint32_t levels, uint32_t usage, D3DFORMAT format,
                                uint32_t pool, uint32_t baseOffset, uint32_t mipOffset, D3DResource* pTexture,
                                uint32_t* pBaseSize, uint32_t* pMipSize);                  // @ 0x8243F5A8
void     XGSetVolumeTextureHeader(uint32_t width, uint32_t height, uint32_t depth, uint32_t levels, uint32_t usage,
                                  D3DFORMAT format, uint32_t pool, uint32_t baseOffset, uint32_t mipOffset,
                                  D3DResource* pTexture, uint32_t* pBaseSize, uint32_t* pMipSize);  // @ 0x8243F620
void     XGSetVertexBufferHeader(uint32_t length, uint32_t usage, uint32_t pool, uint32_t baseOffset,
                                 D3DBuffer* pBuffer);                                      // @ 0x8243F2D0
void     XGOffsetResourceAddress(D3DResource* pResource, void* pBase);                     // @ 0x8243F700
}

// State of the screen that the game keeps next to the device.
extern "C" {
extern D3DResource* g_pBackBufferSurface;    // @ 0x825EB984
extern D3DResource* g_pDepthBufferSurface;   // @ 0x825EB9E0
extern D3DResource* g_pFrontBuffers[2];      // @ 0x825EBA08
extern uint32_t     g_frontBufferIndex;      // @ 0x825EB9F4
extern D3DFORMAT    g_depthBufferFormat;     // @ 0x825C9030
}

/** Floating-point depth is stored with 1 at the near plane. */
inline bool IsDepthReversed() { return g_depthBufferFormat == D3DFMT_D24FS8; }

inline void D3DDevice::Unbind(D3DResource*& pSlot) {
    D3DResource* const pResource = pSlot;
    pSlot = nullptr;
    if (pResource != nullptr) {
        pResource->m_fence = m_currentFence;
        pResource->m_common -= D3DResource::kBinding;
        if ((pResource->m_common & (D3DResource::kGpuBusyMask | D3DResource::kRefCountMask)) == 0) {
            D3DResource_Destroy(pResource);
        }
    }
}
