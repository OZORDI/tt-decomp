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

/** Settings of one texture in a .textune file. */
struct grcTextureTune {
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

extern "C" void* KeTlsGetValue(uint32_t dwTlsIndex);         // @ 0x8258621C
extern "C" uint32_t KeTlsAlloc();                            // @ 0x8258623C
extern "C" uint32_t g_currentResourceMapSlot;                // @ 0x825F5AA8  0 = not allocated yet

/** Moves pointers when a resource is loaded. The part of datResource that the graphics code uses. */
struct grcResourceMap {
    uint32_t m_begin;        // +0x00
    uint32_t m_fileBase;     // +0x04  address the file was saved for
    uint32_t m_offsets[16];  // +0x08  per segment: what to add to a pointer
    uint32_t m_size;         // +0x48
    uint32_t m_segmentSize;  // +0x4C

    /** The resource that this thread is loading, or null. */
    static const grcResourceMap* GetCurrent() {
        if (g_currentResourceMapSlot == 0) {
            g_currentResourceMapSlot = KeTlsAlloc();
        }
        return static_cast<const grcResourceMap*>(KeTlsGetValue(g_currentResourceMapSlot));
    }

    bool Contains(const void* pointer) const {
        const uint32_t address = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
        return address >= m_begin && address <= m_begin + m_size;
    }

    /** Whether a pointer is a part of the resource that this thread is loading, and not null. */
    template <class T>
    static bool IsLoading(T* const& pointer) {
        return GetCurrent() != nullptr && pointer != nullptr && GetCurrent()->Contains(&pointer);
    }

    /** Constructor of a pointer in a file. Null in any object that is not a part of it. @ 0x82121B00 */
    template <class T>
    static void PlacePointer(T*& pointer) {
        if (GetCurrent() != nullptr && GetCurrent()->Contains(&pointer)) {
            GetCurrent()->Fixup(pointer);
        } else {
            pointer = nullptr;
        }
    }
    /** The same for a pointer to an object, whose constructor for objects in a file is called. */
    template <class T>
    static void PlaceObject(T*& pointer) {
        if (!IsLoading(pointer)) {
            pointer = nullptr;
            return;
        }
        GetCurrent()->Fixup(pointer);
        if (pointer != nullptr) {
            new (pointer) T(*GetCurrent());
        }
    }

    uint32_t GetOffset(uint32_t address) const { return m_offsets[(address - m_fileBase) / m_segmentSize]; }
    template <class T>
    void Fixup(T*& pointer) const {
        if (pointer != nullptr) {
            const uint32_t address = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
            pointer = reinterpret_cast<T*>(static_cast<uintptr_t>(address + GetOffset(address)));
        }
    }
};

/** Follows the fields of a structure while a file for the other byte order is written. */
struct grcStructDeclaration {
    const char* m_pName;  // +0x00
    uint32_t    m_size;   // +0x04  bytes declared so far
};

/** Common interface of textures, render targets and references. 27 virtual slots. */
class grcTexture {
public:
    enum ResourceType : uint8_t { kStandard = 0, kRenderTarget = 1, kReference = 2 };

    explicit grcTexture(ResourceType type)
        : m_resourceType(type), m_extraLayers(0), m_refCount(1), m_lastUsedFrame(0) {}
    /** For an object that a resource file already filled in. */
    explicit grcTexture(const grcResourceMap&) {}

    virtual ~grcTexture() {}                                      // [0]
    virtual void vfn_1() {}                                       // [1]
    virtual void vfn_2() {}                                       // [2]
    virtual bool vfn_3() const { return true; }                   // [3]
    virtual const char* GetName() const = 0;                      // [4]
    virtual void vfn_5() {}                                       // [5]
    virtual int  vfn_6() const { return 0; }                      // [6]
    virtual void Bind(int sampler) = 0;                           // [7]
    virtual int  GetWidth() const = 0;                            // [8]
    virtual int  GetHeight() const = 0;                           // [9]
    virtual bool vfn_10() const { return true; }                  // [10]
    /** The texture itself, or what a reference refers to. The original has the same function twice. */
    virtual grcTexture* GetReference() const { return const_cast<grcTexture*>(this); }         // [11]
    virtual grcTexture* GetReferenceNonConst() { return this; }   // [12]
    virtual void SetWrap(bool wrapU, bool wrapV) {}               // [13]
    virtual void GetWrap(bool& wrapU, bool& wrapV) const = 0;     // [14]
    virtual int  GetFilter() const = 0;                           // [15]
    virtual void SetFilter(int filter) {}                         // [16]
    virtual void SetLodBias(float bias) {}                        // [17]
    virtual void GetLodBias(float& bias, int& unk) const;         // [18]
    virtual void vfn_19() {}                                      // [19]
    virtual D3DResource* GetTexturePtr() = 0;                     // [20]  also notes that it was used this frame
    virtual bool LockRect(int layer, int mipLevel, grcTextureLock& lock) { return false; }  // [21]
    virtual void UnlockRect(const grcTextureLock& lock) {}        // [22]
    virtual void vfn_23() {}                                      // [23]
    virtual void vfn_24() {}                                      // [24]
    virtual void vfn_25() {}                                      // [25]  called before a texture is given to an effect
    virtual void DeclareStruct(grcStructDeclaration& declaration);  // [26] @ 0x82151B38

    void AddRef() { ++m_refCount; }
    /** Deletes the object when no reference is left. @ 0x820C2E18, shared with other classes */
    int Release() {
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
    void vfn_5() override;                                                            // [5]  @ 0x8215D8A0
    int  vfn_6() const override;                                                      // [6]  @ 0x8215D8E8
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
    void GetLodBias(float& bias, int& unk) const override;                            // [18] @ 0x8215DA58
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
    void vfn_25() override;                                                           // [25] @ 0x8215DB48

    void SetReference(grcTexture* pTexture);                                          // @ 0x8215DAE8

    grcTexture* m_pTexture;  // +0x10
};

/** Textures of a resource file, sorted by the hash of their names. */
struct grcTextureDictionary {
    explicit grcTextureDictionary(uint32_t capacity);                                 // @ 0x820C32B8
    explicit grcTextureDictionary(const grcResourceMap& map);                         // @ 0x820C39D8
    virtual ~grcTextureDictionary();
    grcTextureDictionary* m_pParent;     // +0x04  searched next
    int32_t               m_refCount;    // +0x08
    uint32_t*             m_pHashes;     // +0x0C
    uint16_t              m_count;       // +0x10
    uint16_t              m_capacity;    // +0x12
    grcTexture**          m_ppTextures;  // +0x14
    uint16_t              m_textureCount;     // +0x18
    uint16_t              m_textureCapacity;  // +0x1A

    void AddRef() { ++m_refCount; }
    /** @ 0x820C36A8, shared with other classes */
    int Release() {
        if (--m_refCount == 0) {
            delete this;
            return 0;
        }
        return m_refCount;
    }
    int  Find(uint32_t hash) const;      // -1 = not there
    /** Returns false if there is a texture with this name, or the same hash. There must be room. @ 0x820C3540 */
    bool Add(const char* pName, grcTexture* pTexture);
    /** Changes g_pTextureDictionary. @ 0x820C34E8, shared with other classes */
    static void SetCurrent(grcTextureDictionary* pDictionary);
};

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

/** What a surface is cleared to when its render target is unlocked. */
struct grcResolveFlags {
    bool     m_bClearColor;  // +0x00
    bool     m_bClearDepth;  // +0x01
    uint32_t m_color;        // +0x04  0xAARRGGBB
    float    m_depth;        // +0x08
    uint32_t m_stencil;      // +0x0C
};

/** A surface to draw on, and the texture that its contents are copied to. Adds slots 27-30. */
class grcRenderTarget : public grcTexture {
public:
    enum Type : uint32_t { kFrontBuffer = 1, kDepthBuffer = 2, kPermanent = 3, kCubeMap = 4 };

    explicit grcRenderTarget(Type type) : grcTexture(kRenderTarget), m_type(type) {}
    grcRenderTarget() : grcTexture(kRenderTarget) {}

    virtual void vfn_27() {}                                                          // [27]
    virtual void vfn_28() {}                                                          // [28]
    virtual void Resolve(const grcResolveFlags* pFlags, int index) = 0;               // [29]
    virtual void vfn_30() {}                                                          // [30]

    uint32_t m_type;  // +0x0C
};

/** Optional settings of a new render target. */
struct grcRenderTargetParams {
    bool     m_bFloat;           // +0x00
    uint8_t  m_multiSample;      // +0x01  2 or 4, otherwise off
    bool     m_bHasTexture;      // +0x02  has a texture that the surface can be copied to
    bool     m_bHasSurface;      // +0x03
    bool     m_bHierarchicalZ;   // +0x04  only for depth buffers
    bool     m_bPlaceAfter;      // +0x05  put the surface behind m_pPrevious in the fast memory
    class grcRenderTargetXenon* m_pPrevious;  // +0x08  null = the depth buffer of the screen
    uint32_t m_format;           // +0x0C  index in the format tables, 0 = from the depth
};

class grcTextureFactory;
extern "C" grcTextureFactory* g_pGrcTextureFactory;  // @ 0x82606404

/** Creates textures. The vtable is that of a factory without a device. [vtable @ 0x82034B8C] */
class grcTextureFactory {
public:
    /** [0] @ 0x82151338 | size: 0x64 */
    virtual ~grcTextureFactory() {
        if (g_pGrcTextureFactory == this) {
            g_pGrcTextureFactory = nullptr;
        }
    }
    virtual grcTexture* Create(const grcImage* pImage) = 0;                           // [1]
    virtual grcTexture* Create(const char* pName) = 0;                                // [2]
    virtual const grcTexture* GetBackBuffer(bool resolve) = 0;                        // [3]
    virtual const grcTexture* GetFrontBuffer() = 0;                                   // [4]
    virtual const grcTexture* GetBackBufferDepth(bool resolve) = 0;                   // [5]
    virtual grcRenderTarget* CreateRenderTarget(const char* pName, uint32_t type, int width, int height,
                                                int bitsPerPixel, const grcRenderTargetParams* pParams) {
        return nullptr;
    }                                                                                 // [6]
    virtual void LockRenderTarget(int index, grcRenderTarget* pColor, grcRenderTarget* pDepth, uint32_t layer,
                                  bool lockDepth) {}                                  // [7]
    virtual void UnlockRenderTarget(int index, const grcResolveFlags* pFlags) {}      // [8]
    virtual void vfn_9() {}                                                           // [9]
    virtual void PlaceTexture(const grcResourceMap& map, grcTexture** ppTextures, int count) {}  // [10]
    virtual void vfn_11() {}                                                          // [11]
    virtual int  vfn_12() { return 0; }                                               // [12]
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
};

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
    Node* Find(const char* pName) const;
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

inline void grcTextureDictionary::SetCurrent(grcTextureDictionary* pDictionary) {
    grcTextureDictionary* const pPrevious = g_pTextureDictionary;
    g_pTextureDictionary = pDictionary;
    if (pDictionary != nullptr) {
        pDictionary->AddRef();
    }
    if (pPrevious != nullptr) {
        pPrevious->Release();
    }
}
