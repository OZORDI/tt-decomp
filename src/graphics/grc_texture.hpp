/**
 * grc_texture.hpp — Images, textures, references to textures, and the texture factories
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The factory creates textures by name. A texture name can be met before the texture exists, so
 * models hold references (grcTextureReference) that pass every call on to the texture they found.
 */
#pragma once

#include <cstdint>
#include <new>

#include "graphics/d3d_device.hpp"
#include "rage/data/dat_base.hpp"
#include "rage/data/resource_map.hpp"

namespace rage {
class grcRenderTargetXenon;
}
using rage::grcRenderTargetXenon;

/** Settings of one texture in a .textune file. */
struct grcTextureTune {
    grcTextureTune() {}  // sets the members only, not the two bytes between them

    bool    m_bWrapU = false;      // +0x00  "clamps"
    bool    m_bWrapV = false;      // +0x01  "clampt"
    float   m_lodBias = 0.0f;      // +0x04  "d3d_bias"
    float   m_ps2Bias = 0.0f;      // +0x08  "ps2_bias", not used
    int32_t m_ps2Inclination = 0;  // +0x0C  "ps2_inclination", not used
};

/**
 * Pixels in main memory. The mip levels of an image and the layers of a cube map or the slices of a
 * volume are images of their own, linked through m_pNextMip and m_pNextLayer.
 */
struct grcImage {
    enum Format : uint32_t {
        kA8R8G8B8 = 1,
        kDXT1 = 2,
        kDXT3 = 3,
        kDXT5 = 4,
        kDXN = 5,
        kA8 = 6,
        kL8 = 7,
        kL8Linear = 8,
        kA16B16G16R16F = 11,
        kA32B32G32R32F = 12,
        kA32B32G32R32FLinear = 13,
        kRGBE8 = 14,  // colour with a common exponent in the alpha byte, sampled as A8R8G8B8
        kR32F = 15,
        kG16R16F = 16,
        kG16R16 = 17,
    };
    enum Type : uint32_t { kStandard = 0, kCube = 1, kVolume = 3 };

    uint16_t  m_width = 0;             // +0x00
    uint16_t  m_height = 0;            // +0x02
    uint32_t  m_format = 0;            // +0x04
    uint32_t  m_type = 0;              // +0x08
    uint16_t  m_stride = 0;            // +0x0C  bytes per row of pixels, for block formats a quarter of a row of blocks
    uint16_t  m_depth;                 // +0x0E  not set by the constructor
    void*     m_pBits = nullptr;       // +0x10
    void*     m_pPalette = nullptr;    // +0x14
    grcImage* m_pNextMip = nullptr;    // +0x18
    grcImage* m_pNextLayer = nullptr;  // +0x1C
    int32_t   m_refCount = 1;          // +0x20

    ~grcImage();                                                                    // @ 0x821512B8

    static grcImage* Create(uint32_t width, uint32_t height, uint32_t depth, uint32_t format, uint32_t type,
                            uint32_t extraMips, uint32_t extraLayers);              // @ 0x8215B810
    static grcImage* Load(const char* pName);                                       // @ 0x8215CAE0
    static grcImage* LoadDDS(const char* pName);                                    // @ 0x8215BC80
    static grcImage* MakeChecker(int size, uint32_t colorA, uint32_t colorB);       // @ 0x8215C9C8

    int  Release();                                                                 // @ 0x82151268
    int  GetExtraMipCount() const;                                                  // @ 0x8215B7E8
    void SetPixel(int x, int y, uint32_t argb);                           // @ 0x8215BA38
};

/** Filled in by grcTexture::LockRect. */
struct grcTextureLock {
    uint32_t  m_mipLevel;       // +0x00
    void*     m_pBits;          // +0x04
    uint32_t  m_pitch;          // +0x08
    uint32_t  m_bitsPerPixel;   // +0x0C  4 for DXT1, otherwise 8
    uint32_t  m_width;          // +0x10
    uint32_t  m_height;         // +0x14
    D3DFORMAT m_format;         // +0x18
    uint32_t  m_layer;          // +0x1C
};

using grcResourceMap = rage::ResourceMap;

/** Follows the fields of a structure while a file for the other byte order is written. */
struct grcStructDeclaration {
    const char* m_pName;  // +0x00
    uint32_t    m_size;   // +0x04  bytes declared so far
};

namespace rage {

/** Common interface of textures, render targets and references. 27 virtual slots. */
class grcTexture : public pgBase {
public:
    enum ResourceType : uint8_t { kStandard = 0, kRenderTarget = 1, kReference = 2 };

    explicit grcTexture(ResourceType type)
        : m_resourceType(type), m_extraLayers(0), m_refCount(1), m_lastUsedFrame(0) {}
    /** For an object that a resource file already filled in. */
    explicit grcTexture(const grcResourceMap&) {}

    ~grcTexture() override {}                                     // [0]
    virtual void OnReservedAtStart() {}                           // [1] no caller found, purpose unknown
    virtual void OnSecondReservedAtStart() {}                     // [2] no caller found, purpose unknown
    virtual bool GetReservedBeforeName() const { return true; }   // [3] no caller found, purpose unknown
    virtual const char* GetName() const = 0;                      // [4]
    virtual void OnReservedAfterName() {}                         // [5]  empty; only a reference passes it on; purpose unknown
    virtual int  GetReservedAfterName() const { return 0; }       // [6]  always 0; only a reference passes it on; purpose unknown
    virtual void Bind(int sampler) = 0;                           // [7]
    virtual int  GetWidth() const = 0;                            // [8]
    virtual int  GetHeight() const = 0;                           // [9]
    virtual bool GetReservedAfterHeight() const { return true; }  // [10] no caller found, purpose unknown
    /** The texture itself, or what a reference refers to. The original has the same function twice. */
    virtual grcTexture* GetReference() const { return const_cast<grcTexture*>(this); }         // [11]
    virtual grcTexture* GetReferenceNonConst() { return this; }   // [12]
    virtual void SetWrap(bool wrapU, bool wrapV) {}               // [13]
    virtual void GetWrap(bool& wrapU, bool& wrapV) const = 0;     // [14]
    virtual int  GetFilter() const = 0;                           // [15]
    virtual void SetFilter(int filter) {}                         // [16]
    virtual void SetLodBias(float bias) {}                        // [17]
    virtual void GetLodBias(float& bias, int& reserved) const;         // [18]
    virtual void OnReservedAfterLodBias() {}                      // [19] no caller found, purpose unknown
    virtual D3DResource* GetTexturePtr() = 0;                     // [20]  also notes that it was used this frame
    virtual bool LockRect(int layer, int mipLevel, grcTextureLock& lock) { return false; }  // [21]
    virtual void UnlockRect(const grcTextureLock& lock) {}        // [22]
    virtual void OnReservedAfterUnlockRect() {}                   // [23] no caller found, purpose unknown
    virtual void OnSecondReservedAfterUnlockRect() {}             // [24] no caller found, purpose unknown
    /** Empty in the game; named after its only caller, grcEffect::SetVar, which has stored the texture then. */
    virtual void OnSetAsEffectVar() {}                            // [25]
    virtual void DeclareStruct(grcStructDeclaration& declaration);  // [26] @ 0x82151B38

    void AddRef() { ++m_refCount; }
    /** Deletes the object when no reference is left. @ 0x820C2E18, shared with other classes */
    int Release() { return ReleaseInPlace(); }
    /** The same, for places where the original has the function expanded. */
    int ReleaseInPlace() {
        if (--m_refCount == 0) {
            delete this;
            return 0;
        }
        return m_refCount;
    }

    uint8_t  m_resourceType;        // +0x04
    uint8_t  m_extraLayers;     // +0x05  6 - 1 for a cube map, depth - 1 for a volume
    uint16_t m_refCount;        // +0x06
    uint32_t m_lastUsedFrame;   // +0x08
};

/** Passes everything on to another texture. [vtable @ 0x8203508C] */
class grcTextureReferenceBase : public grcTexture {
public:
    explicit grcTextureReferenceBase(const char* pName);
    explicit grcTextureReferenceBase(const grcResourceMap& map);

    ~grcTextureReferenceBase() override;                                              // [0]  @ 0x8215D580
    const char* GetName() const override;                                             // [4]  @ 0x8215D6A8
    void OnReservedAfterName() override;                                              // [5]  @ 0x8215D8A0
    int  GetReservedAfterName() const override;                                       // [6]  @ 0x8215D8E8
    void Bind(int sampler) override;                                                  // [7]  @ 0x8215D6B0
    int  GetWidth() const override;                                                   // [8]  @ 0x8215D720
    int  GetHeight() const override;                                                  // [9]  @ 0x8215D778
    grcTexture* GetReference() const override = 0;                                    // [11]
    grcTexture* GetReferenceNonConst() override = 0;                                  // [12]
    void SetWrap(bool wrapU, bool wrapV) override;                                    // [13] @ 0x8215D7D0
    void GetWrap(bool& wrapU, bool& wrapV) const override;                            // [14] @ 0x8215D838
    int  GetFilter() const override;                                                  // [15] @ 0x8215D998
    void SetFilter(int filter) override;                                              // [16] @ 0x8215D940
    void SetLodBias(float bias) override;                                             // [17] @ 0x8215D9F0
    void GetLodBias(float& bias, int& reserved) const override;                            // [18] @ 0x8215DA58
    D3DResource* GetTexturePtr() override;                                            // [20] @ 0x8215D510
    bool LockRect(int layer, int mipLevel, grcTextureLock& lock) override;            // [21] @ 0x8215D458
    void UnlockRect(const grcTextureLock& lock) override;                             // [22] @ 0x8215D4B8

    char* m_pName;  // +0x0C
};

/** Holds a reference on its texture. [vtable @ 0x82035104] */
class grcTextureReference : public grcTextureReferenceBase {
public:
    grcTextureReference(const char* pName, grcTexture* pTexture);                     // @ 0x8215DB70
    explicit grcTextureReference(const grcResourceMap& map);                          // @ 0x8215DC00

    ~grcTextureReference() override;                                                  // [0]  @ 0x8215D658
    grcTexture* GetReference() const override;                                        // [11] @ 0x8215DAC0
    grcTexture* GetReferenceNonConst() override;                                      // [12] @ 0x8215DAC0
    void OnSetAsEffectVar() override;                                                 // [25] @ 0x8215DB48

    void SetReference(grcTexture* pTexture);                                          // @ 0x8215DAE8

    grcTexture* m_pTexture;  // +0x10
};

}  // namespace rage

using rage::grcTexture;
using rage::grcTextureReferenceBase;
using rage::grcTextureReference;

namespace rage {

/**
 * Objects of a resource file, sorted by the hash of their names. The game has dictionaries of textures only.
 * The members are in grc_texture_dictionary.cpp. [vtable @ 0x82027824]
 */
template <class T> class pgDictionary : public datBase {
public:
    explicit pgDictionary(uint32_t capacity);                                         // @ 0x820C32B8
    explicit pgDictionary(const grcResourceMap& map);                                 // @ 0x820C39D8
    ~pgDictionary() override;                                                         // [0] @ 0x820C3658

    pgDictionary* m_pParent;         // +0x04  searched next
    int32_t       m_refCount;        // +0x08
    uint32_t*     m_pHashes;         // +0x0C
    uint16_t      m_count;           // +0x10
    uint16_t      m_capacity;        // +0x12
    T**           m_ppEntries;       // +0x14
    uint16_t      m_entryCount;      // +0x18
    uint16_t      m_entryCapacity;   // +0x1A

    void AddRef() { ++m_refCount; }
    /** Returns the references that are left. @ 0x820C36A8 */
    int Release() {
        if (--m_refCount == 0) {
            delete this;
            return 0;
        }
        return m_refCount;
    }
    int  Find(uint32_t hash) const;      // -1 = not there
    /** Returns false if there is an entry with this name, or the same hash. There must be room. @ 0x820C3540 */
    bool Add(const char* pName, T* pEntry);
    /** Changes the current dictionary. Returns the previous one, which may be deleted by then. @ 0x820C34E8 */
    static pgDictionary* SetCurrent(pgDictionary* pDictionary);
};
extern template class pgDictionary<grcTexture>;

}  // namespace rage

/** The name is ours, after the original's grcTextureDictionaryReference. */
using grcTextureDictionary = rage::pgDictionary<rage::grcTexture>;

namespace rage {

/** Also keeps the dictionary that the texture came from. [vtable @ 0x8203517C] */
class grcTextureDictionaryReference : public grcTextureReference {
public:
    grcTextureDictionaryReference(const char* pName, grcTexture* pTexture, grcTextureDictionary* pDictionary);
    ~grcTextureDictionaryReference() override;                                        // [0]  @ 0x8215DCF0

    grcTextureDictionary* m_pDictionary;  // +0x14
};

/** Only a name, for tools that do not draw. [vtable @ 0x8203548C] */
class grcTextureString : public grcTexture {
public:
    explicit grcTextureString(const char* pName);                                     // @ 0x8215FF68

    ~grcTextureString() override;                                                     // [0]  @ 0x8215FFC8
    const char* GetName() const override { return m_pName; }                          // [4]  @ 0x8215D6A8
    void Bind(int sampler) override {}                                                // [7]
    int  GetWidth() const override { return 0; }                                      // [8]
    int  GetHeight() const override { return 0; }                                     // [9]
    void GetWrap(bool& wrapU, bool& wrapV) const override;                            // [14] @ 0x8215FE70
    int  GetFilter() const override { return 0; }                                     // [15]
    D3DResource* GetTexturePtr() override { return nullptr; }                         // [20]

    char* m_pName;  // +0x0C
};

}  // namespace rage

using rage::grcTextureDictionaryReference;
using rage::grcTextureString;

/** What a surface is cleared to when its render target is unlocked. */
struct grcResolveFlags {
    bool     m_bClearColor;  // +0x00
    bool     m_bClearDepth;  // +0x01
    uint32_t m_color;        // +0x04  0xAARRGGBB
    float    m_depth;        // +0x08
    uint32_t m_stencil;      // +0x0C
};

namespace rage {

/** A surface to draw on, and the texture that its contents are copied to. Adds slots 27-30. */
class grcRenderTarget : public grcTexture {
public:
    enum Type : uint32_t { kFrontBuffer = 1, kDepthBuffer = 2, kPermanent = 3, kCubeMap = 4 };

    explicit grcRenderTarget(Type type) : grcTexture(kRenderTarget), m_type(type) {}
    grcRenderTarget() : grcTexture(kRenderTarget) {}

    virtual void OnReservedBeforeResolve() {}                                         // [27] no caller found, purpose unknown
    virtual void OnSecondReservedBeforeResolve() {}                                   // [28] no caller found, purpose unknown
    virtual void Resolve(const grcResolveFlags* pFlags, int index) = 0;               // [29]
    virtual void OnReservedAfterResolve() {}                                          // [30] no caller found, purpose unknown

    uint32_t m_type;  // +0x0C
};

}  // namespace rage

using rage::grcRenderTarget;

/** Optional settings of a new render target. */
struct grcRenderTargetParams {
    bool     m_bFloat;           // +0x00
    uint8_t  m_multiSample;      // +0x01  2 or 4, otherwise off
    bool     m_bHasTexture;      // +0x02  has a texture that the surface can be copied to
    bool     m_bHasSurface;      // +0x03
    bool     m_bHierarchicalZ;   // +0x04  only for depth buffers
    bool     m_bPlaceAfter;      // +0x05  put the surface behind m_pPrevious in the fast memory
    rage::grcRenderTargetXenon* m_pPrevious;  // +0x08  null = the depth buffer of the screen
    uint32_t m_format;           // +0x0C  index in the format tables, 0 = from the depth
};

namespace rage {
class grcTextureFactory;
}
using rage::grcTextureFactory;
extern "C" grcTextureFactory* g_pGrcTextureFactory;  // @ 0x82606404

namespace rage {

/** Creates textures. The vtable is that of a factory without a device. [vtable @ 0x82034B8C] */
class grcTextureFactory {
public:
    /** [0] @ 0x82151338 | size: 0x64 */
    virtual ~grcTextureFactory() {
        if (g_pGrcTextureFactory == this) {
            g_pGrcTextureFactory = nullptr;
        }
    }
    // Overloads stand in the reverse order of their slots: the original compiler laid them out that way.
    virtual grcTexture* Create(const char* pName) = 0;                                // [2]
    virtual grcTexture* Create(const grcImage* pImage) = 0;                           // [1]
    virtual const grcTexture* GetBackBuffer(bool resolve) = 0;                        // [3]
    virtual const grcTexture* GetFrontBuffer() = 0;                                   // [4]
    virtual const grcTexture* GetBackBufferDepth(bool resolve) = 0;                   // [5]
    virtual grcRenderTarget* CreateRenderTarget(const char* pName, uint32_t type, int width, int height,
                                                int bitsPerPixel, const grcRenderTargetParams* pParams) = 0;  // [6]
    virtual void LockRenderTarget(int index, grcRenderTarget* pColor, grcRenderTarget* pDepth, uint32_t layer,
                                  bool lockDepth) = 0;                                // [7]
    virtual void UnlockRenderTarget(int index, const grcResolveFlags* pFlags) = 0;    // [8]
    virtual void OnReservedAfterUnlockRenderTarget() {}                               // [9] no caller found, purpose unknown
    virtual void PlaceTexture(const grcResourceMap& map, grcTexture** ppTextures, int count) = 0;  // [10]
    virtual void OnReservedAfterPlaceTexture() = 0;                                   // [11] no caller found, purpose unknown
    virtual int  GetReservedBeforeFindTune() { return 0; }                            // [12] no caller found, purpose unknown
    virtual const grcTextureTune* FindTune(const char* pName) const;                  // [13] @ 0x821514E8
    virtual bool LoadTune(const char* pFileName);                                     // [14] @ 0x821515A0
    virtual void ShutdownTune();                                                      // [15] @ 0x821518E8

    grcTexture* LookupReference(const char* pName);                                   // @ 0x82151990

    bool m_bDepthLocked = false;                                                      // +0x04  see LockRenderTarget
};

/** Factory of grcTextureString. [vtable @ 0x82035504] */
class grcTextureFactoryString : public grcTextureFactory {
public:
    grcTexture* Create(const grcImage* pImage) override;                              // [1]  @ 0x8215FEF8
    grcTexture* Create(const char* pName) override;                                   // [2]  @ 0x8215FE80
    const grcTexture* GetBackBuffer(bool resolve) override;                           // [3]  @ 0x82160038
    const grcTexture* GetFrontBuffer() override;                                      // [4]  @ 0x82160038
    const grcTexture* GetBackBufferDepth(bool resolve) override;                      // [5]  @ 0x82160038
    grcRenderTarget* CreateRenderTarget(const char* /*pName*/, uint32_t /*type*/, int /*width*/, int /*height*/,
                                        int /*bitsPerPixel*/, const grcRenderTargetParams* /*pParams*/) override {
        return nullptr;
    }                                                                                 // [6]
    void LockRenderTarget(int /*index*/, grcRenderTarget* /*pColor*/, grcRenderTarget* /*pDepth*/, uint32_t /*layer*/,
                          bool /*lockDepth*/) override {}                             // [7]
    void UnlockRenderTarget(int /*index*/, const grcResolveFlags* /*pFlags*/) override {}  // [8]
    void PlaceTexture(const grcResourceMap& /*map*/, grcTexture** /*ppTextures*/, int /*count*/) override {}  // [10]
    void OnReservedAfterPlaceTexture() override {}                                    // [11]
};

}  // namespace rage

using rage::grcTextureFactory;
using rage::grcTextureFactoryString;

/** Hash map from a string to a value. */
template <class T>
struct grcNameMap {
    struct Node {
        Node(const char* pName, const T& value, Node* pNext);

        char* m_pName;
        T     m_value;
        Node* m_pNext;
    };

    Node**   m_ppBuckets = nullptr;  // +0x00
    uint16_t m_bucketCount = 0;      // +0x04
    uint16_t m_count = 0;            // +0x06

    T*    Lookup(const char* pName) const;              // null if there is no entry
    Node* Insert(const char* pName, const T& value);    // always makes a new entry
    T*    LookupOrInsert(const char* pName);
    void  Clear();

private:
    uint32_t GetBucket(const char* pName) const;
    Node* Find(const char* pName, uint32_t bucket) const;
    Node* AddFirst(const char* pName, const T& value, uint32_t bucket);
    bool  CountOneMore();                               // true if the table got a new size
    void  CreateBuckets();
    void  Rehash(uint16_t bucketCount);
};

extern "C" {
extern grcTexture*        g_pNoneTexture;       // @ 0x825EBA20  used where a texture is missing
extern grcTexture*        g_pStringTexture;     // @ 0x82606400  the only texture of the string factory's screen
extern grcTextureDictionary* g_pTextureDictionary;  // @ 0x8271A378  the current one
extern grcNameMap<grcTexture*>    g_textureRegistry;  // @ 0x82617E78  textures that references can name
extern grcNameMap<grcTextureTune> g_textureTunes;     // @ 0x82617E80
extern int32_t            g_grcFrameCounter;    // @ 0x825C9010
extern int32_t            g_screenWidth;        // @ 0x825C9014
extern int32_t            g_screenHeight;       // @ 0x825C9018
}
