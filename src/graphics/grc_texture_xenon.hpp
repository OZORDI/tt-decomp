/**
 * grc_texture_xenon.hpp — Textures and render targets on the Xbox 360
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "graphics/d3d_device.hpp"
#include "graphics/grc_texture.hpp"

namespace rage {

/** The binary has no table of this class; what it adds is not known. */
class grcTextureXenonProxy : public grcTexture {
public:
    using grcTexture::grcTexture;
};

/** A Direct3D texture. [vtable @ 0x820353CC] */
class grcTextureXenon : public grcTextureXenonProxy {
public:
    explicit grcTextureXenon(const char* pName);                                      // @ 0x8215F220
    explicit grcTextureXenon(D3DResource* pTexture);                                  // @ 0x8215F0A8
    explicit grcTextureXenon(const grcImage* pImage) : grcTextureXenonProxy(kStandard) { Init("image", pImage); }
    explicit grcTextureXenon(const grcResourceMap& map);                              // @ 0x8215FD68

    ~grcTextureXenon() override;                                                      // [0]  @ 0x8215F198
    const char* GetName() const override;                                             // [4]  @ 0x8215D6A8
    void Bind(int sampler) override;                                                  // [7]  @ 0x8215FB88
    int  GetWidth() const override;                                                   // [8]  @ 0x8215DD58
    int  GetHeight() const override;                                                  // [9]  @ 0x8215DD60
    void SetWrap(bool clampU, bool clampV) override;                                  // [13] @ 0x8215DDB8
    void GetWrap(bool& clampU, bool& clampV) const override;                          // [14] @ 0x8215DDC8
    int  GetFilter() const override;                                                  // [15] @ 0x8215DDE8
    void SetFilter(int filter) override;                                              // [16] @ 0x8215DDE0
    void SetLodBias(float bias) override;                                             // [17] @ 0x82122748
    void GetLodBias(float& bias, int& reserved) const override;                            // [18] @ 0x8215DDF0
    D3DResource* GetTexturePtr() override;                                            // [20] @ 0x8215FC98
    bool LockRect(int layer, int mipLevel, grcTextureLock& lock) override;            // [21] @ 0x8215FAB0
    void UnlockRect(const grcTextureLock& lock) override;                             // [22] @ 0x8215FB70

    char*        m_pName;       // +0x0C
    D3DResource* m_pTexture;    // +0x10
    uint16_t     m_width;       // +0x14
    uint16_t     m_height;      // +0x16
    bool         m_bClampU;     // +0x18
    bool         m_bClampV;     // +0x19
    uint8_t      m_mipCount;    // +0x1A
    uint8_t      m_filter;      // +0x1B  0 = nearest pixel, otherwise linear
    float        m_lodBias;     // +0x1C

private:
    bool Init(const char* pName, const grcImage* pImage);                             // @ 0x8215F6D8
    void SetDefaultState();
    static D3DFORMAT GetFormat(const grcImage* pImage);                               // @ 0x8215F598
};

/** A surface in the fast memory of the GPU, and usually a texture to copy it to. [vtable @ 0x82035344] */
class grcRenderTargetXenon : public grcRenderTarget {
public:
    grcRenderTargetXenon();
    grcRenderTargetXenon(const char* pName, uint32_t type, int width, int height, int bitsPerPixel,
                         const grcRenderTargetParams* pParams);                       // @ 0x8215E7F0

    ~grcRenderTargetXenon() override;                                                 // [0]  @ 0x8215E750
    const char* GetName() const override { return m_pName; }                          // [4]  @ 0x8210CBD8
    void Bind(int sampler) override;                                                  // [7]  @ 0x8215EB28
    int  GetWidth() const override;                                                   // [8]  @ 0x8215DD58
    int  GetHeight() const override;                                                  // [9]  @ 0x8215DD60
    void SetWrap(bool clampU, bool clampV) override;                                  // [13] @ 0x8215DD68
    void GetWrap(bool& clampU, bool& clampV) const override;                          // [14] @ 0x8215DD78
    int  GetFilter() const override;                                                  // [15] @ 0x8215DDB0
    void SetFilter(int filter) override;                                              // [16] @ 0x8215DD90
    D3DResource* GetTexturePtr() override;                                            // [20] @ 0x8215EB10
    void Resolve(const grcResolveFlags* pFlags, int index) override;                  // [29] @ 0x8215EC28

    void InitFromBackBuffer();                                                        // @ 0x8215EFA0
    void InitFromDepthBuffer();                                                       // @ 0x8215EEB8

    char*        m_pName;       // +0x10
    uint16_t     m_width;       // +0x14
    uint16_t     m_height;      // +0x16
    uint32_t     m_reservedAfterHeight;  // +0x18  only cleared, purpose unknown
    bool         m_bClampU;     // +0x1C
    bool         m_bClampV;     // +0x1D
    uint8_t      m_filter;      // +0x1E  0 = nearest pixel, otherwise linear
    D3DResource* m_pSurface;    // +0x20
    uint32_t     m_layer;       // +0x24  face of a cube map to draw on
    D3DResource* m_pTexture;    // +0x28
};

/** [vtable @ 0x82035444] */
class grcTextureFactoryXenon : public grcTextureFactory {
public:
    grcTextureFactoryXenon();                                                         // @ 0x8215DE00
    ~grcTextureFactoryXenon() override;                                               // [0]  @ 0x8215E0E0

    grcTexture* Create(const grcImage* pImage) override;                              // [1]  @ 0x8215E260
    grcTexture* Create(const char* pName) override;                                   // [2]  @ 0x8215E180
    const grcTexture* GetBackBuffer(bool resolve) override;                           // [3]  @ 0x8215E688
    const grcTexture* GetFrontBuffer() override;                                      // [4]  @ 0x8215E6E0
    const grcTexture* GetBackBufferDepth(bool resolve) override;                      // [5]  @ 0x8215E6F8
    grcRenderTarget* CreateRenderTarget(const char* pName, uint32_t type, int width, int height, int bitsPerPixel,
                                        const grcRenderTargetParams* pParams) override;  // [6]  @ 0x8215E308
    void LockRenderTarget(int index, grcRenderTarget* pColor, grcRenderTarget* pDepth, uint32_t layer,
                          bool lockDepth) override;                                   // [7]  @ 0x8215E390
    void UnlockRenderTarget(int index, const grcResolveFlags* pFlags) override;       // [8]  @ 0x8215E528
    void PlaceTexture(const grcResourceMap& map, grcTexture** ppTextures, int count) override;  // [10] @ 0x8215FCB0
    void OnReservedAfterPlaceTexture() override {}                                    // [11]

    bool                  m_bDepthLocked = false;    // +0x04  see LockRenderTarget
    D3DResource*          m_pSavedSurfaces[4];       // +0x08  surfaces that were set before LockRenderTarget
    grcRenderTargetXenon* m_pRenderTargets[4];       // +0x18
    D3DResource*          m_pSavedDepthSurface;      // +0x28
    int32_t               m_savedScreenWidth;        // +0x2C
    int32_t               m_savedScreenHeight;       // +0x30
    uint32_t              m_reservedAfterSavedHeight;  // +0x34  only cleared, purpose unknown
    grcRenderTargetXenon* m_pDepthTarget;            // +0x38
    grcRenderTargetXenon* m_pBackBuffer;             // +0x3C
    grcRenderTargetXenon* m_pBackBufferDepth;        // +0x40
    grcTextureXenon*      m_pFrontBuffers[2];        // +0x44
};

}  // namespace rage

using rage::grcTextureXenon;
using rage::grcRenderTargetXenon;
using rage::grcTextureFactoryXenon;

/** Makes a texture without contents; 0 or an error code. type: 1 cube map, 3 volume, otherwise flat. @ 0x8214ED48 */
int32_t grcDevice_CreateTexture(int width, int height, int depth, int levels, uint32_t usage, D3DFORMAT format,
                                uint32_t pool, int type, D3DResource** ppTexture);
/** Frees a texture from grcDevice_CreateTexture once the GPU is done with it. @ 0x8214EC40 */
void grcDevice_ReleaseTexture(D3DResource** ppTexture);
/** Also makes the viewport cover the surface. @ 0x8214EFE8 */
void grcDevice_SetRenderTarget(uint32_t index, D3DResource* pSurface);
