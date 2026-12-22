/**
 * grc_image.cpp — Images in main memory and the DDS file loader
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cmath>
#include <cstring>

#include "graphics/grc_texture.hpp"
#include "rage/fiStreamBuf.h"

extern "C" void rage_free(void* memory);                 // @ 0x820C00C0
extern "C" void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0  debug log, empty in this build

struct fiAssetManager;
extern fiAssetManager g_assetManager;                    // @ 0x825D0080
/** Null if there is no such file. @ 0x822E3040 */
extern "C" fiStreamBuf* fiStreamBuf_OpenAll(void* manager, const char* name, const char* extension, int unk1,
                                            int unk2);

uint8_t g_bConvertHalfFloatImages;                       // @ 0x8260640D  store half float images as RGBE

/** grcImage::Release @ 0x82151268 | size: 0x50 */
int grcImage::Release() {
    if (--m_refCount == 0) {
        delete this;
        return 0;
    }
    return m_refCount;
}

/** grcImage::~grcImage @ 0x821512B8 | size: 0x80 */
grcImage::~grcImage() {
    if (m_pNextLayer != nullptr) {
        m_pNextLayer->Release();
    }
    rage_free(m_pBits);
    // The images of a chain have the same palette; the last one frees it.
    if (m_pNextMip == nullptr && m_pNextLayer == nullptr) {
        rage_free(m_pPalette);
    }
    if (m_pNextMip != nullptr) {
        m_pNextMip->Release();
    }
}

/** grcImage::GetExtraMipCount @ 0x8215B7E8 | size: 0x28 */
int grcImage::GetExtraMipCount() const {
    int count = 0;
    for (const grcImage* pMip = m_pNextMip; pMip != nullptr; pMip = pMip->m_pNextMip) {
        ++count;
    }
    return count;
}

/**
 * grcImage::Create @ 0x8215B810 | size: 0x228
 *
 * Makes an image without contents, with smaller mip levels and further layers (faces of a cube map).
 * Only the mip chain of each layer continues; a mip level has no layers of its own.
 */
grcImage* grcImage::Create(uint32_t width, uint32_t height, uint32_t depth, uint32_t format, uint32_t type,
                           uint32_t extraMips, uint32_t extraLayers) {
    if (width == 0 || height == 0 || depth == 0) {
        return nullptr;
    }
    const bool isBlockFormat = format == kDXT1 || format == kDXT3 || format == kDXT5 || format == kDXN;
    if (isBlockFormat && ((width & 3) != 0 || (height & 3) != 0)) {
        return nullptr;
    }

    uint32_t stride;
    switch (format) {
    case kA8R8G8B8:
    case kRGBE8:
    case kR32F:
    case kG16R16F:
    case kG16R16:
        stride = width * 4;
        break;
    case kDXT1:
        stride = width / 2;
        break;
    case kDXT3:
    case kDXT5:
    case kDXN:
    case kA8:
    case kL8:
    case kL8Linear:
        stride = width;
        break;
    case kA16B16G16R16F:
        stride = width * 8;
        break;
    case kA32B32G32R32FLinear:
        stride = width * 16;
        break;
    default:
        nop_8240E6D0("Unknown format %x", format);
        return nullptr;
    }

    grcImage* const pImage = new grcImage;
    pImage->m_format = format;
    pImage->m_type = type;
    pImage->m_width = static_cast<uint16_t>(width);
    pImage->m_height = static_cast<uint16_t>(height);
    pImage->m_depth = static_cast<uint16_t>(depth);
    pImage->m_stride = static_cast<uint16_t>(stride);
    pImage->m_pBits = new uint8_t[stride * height * depth];
    pImage->m_pNextMip = extraMips != 0 ? Create(width >> 1, height >> 1, type == kVolume ? depth >> 1 : depth,
                                                 format, type, extraMips - 1, 0)
                                        : nullptr;
    pImage->m_pNextLayer =
        extraLayers != 0 ? Create(width, height, depth, format, type, extraMips, extraLayers - 1) : nullptr;
    return pImage;
}

/**
 * grcImage::SetPixel @ 0x8215BA38 | size: 0x248
 *
 * In a block format the whole block gets the colours black and white, and the pixel the index that fits.
 * Block words have the byte order of the console, so bytes are swapped in pairs.
 */
void grcImage::SetPixel(int x, int y, uint32_t argb) {
    uint8_t* const pBits = static_cast<uint8_t*>(m_pBits);
    switch (m_format) {
    case kA8R8G8B8:
    case kRGBE8:
    case kR32F:
        *reinterpret_cast<uint32_t*>(pBits + m_stride * y + x * 4) = argb;
        break;
    case kA8:
        pBits[m_stride * y + x] = static_cast<uint8_t>(argb >> 24);
        break;
    case kL8:
        pBits[m_stride * y + x] = static_cast<uint8_t>(argb);
        break;
    case kDXT1: {
        uint8_t* const pBlock = pBits + ((m_width >> 2) * (y / 4) + x / 4) * 8;
        reinterpret_cast<uint16_t*>(pBlock)[1] = 0xFFFF;
        reinterpret_cast<uint16_t*>(pBlock)[0] = 0;
        uint8_t& indices = pBlock[4 + ((y & 3) ^ 1)];
        const int shift = (x & 3) * 2;
        indices &= ~(3 << shift);
        if (argb == 0xFF000000) {
            indices |= 0 << shift;
        } else if (argb == 0xFFFFFFFF) {
            indices |= 1 << shift;
        } else if (argb == 0) {
            indices |= 3 << shift;  // transparent
        } else {
            indices |= 2 << shift;  // grey
        }
        break;
    }
    case kDXT3: {
        uint8_t* const pBlock = pBits + ((m_width >> 2) * (y / 4) + x / 4) * 16;
        reinterpret_cast<uint16_t*>(pBlock)[5] = 0xFFFF;
        reinterpret_cast<uint16_t*>(pBlock)[4] = 0;
        const int column = x & 3;
        const int row = y & 3;
        uint8_t& indices = pBlock[12 + (row ^ 1)];
        indices &= ~(3 << (column * 2));
        indices |= ((argb & 0xFFFFFF) != 0 ? 1 : 0) << (column * 2);
        // The old alpha is not cleared.
        pBlock[(row * 2 + (column >> 1)) ^ 1] |= (argb >> 28) << ((column & 1) != 0 ? 4 : 0);
        break;
    }
    default:
        break;
    }
}

// ── DDS files ────────────────────────────────────────────────────────────────────────────────────

/** File header after the "DDS " mark. Values are little endian and swapped on reading. */
struct DDSHeader {
    enum Flags : uint32_t { kMipMapCount = 0x20000 };
    enum PixelFlags : uint32_t { kAlpha = 0x2, kFourCC = 0x4, kRGB = 0x40, kLuminance = 0x20000 };
    enum Caps2 : uint32_t { kCubeMap = 0x200, kCubeMapFace0 = 0x400, kVolume = 0x200000 };

    uint32_t m_size;               // +0x00  124
    uint32_t m_flags;              // +0x04
    uint32_t m_height;             // +0x08
    uint32_t m_width;              // +0x0C
    uint32_t m_pitch;              // +0x10
    uint32_t m_depth;              // +0x14
    uint32_t m_mipMapCount;        // +0x18
    uint32_t m_reserved[11];       // +0x1C
    uint32_t m_pixelFormatSize;    // +0x48  32
    uint32_t m_pixelFlags;         // +0x4C
    uint32_t m_fourCC;             // +0x50
    uint32_t m_bitCount;           // +0x54
    uint32_t m_redMask;            // +0x58
    uint32_t m_greenMask;          // +0x5C
    uint32_t m_blueMask;           // +0x60
    uint32_t m_alphaMask;          // +0x64
    uint32_t m_caps;               // +0x68
    uint32_t m_caps2;              // +0x6C
    uint32_t m_reserved2[3];       // +0x70
};

constexpr uint32_t MakeFourCC(char a, char b, char c, char d) {
    return static_cast<uint32_t>(a) | static_cast<uint32_t>(b) << 8 | static_cast<uint32_t>(c) << 16 |
           static_cast<uint32_t>(d) << 24;
}
constexpr uint32_t kFourCC_G16R16 = 34;
constexpr uint32_t kFourCC_G16R16F = 112;
constexpr uint32_t kFourCC_A16B16G16R16F = 113;

/** Smallest power of two that is not below a half float; 0 for a negative one. */
static inline int GetHalfExponent(uint16_t half) {
    if ((half & 0x8000) != 0) {
        return 0;
    }
    return ((half >> 10) & 0x1F) - 15 + ((half & 0x3FF) != 0 ? 1 : 0);
}

static inline float HalfToFloat(uint16_t half) {
    if (half == 0) {
        return 0.0f;
    }
    const uint32_t sign = (half & 0x8000u) << 16;
    const uint32_t bits = sign | (((half >> 10) & 0x1Fu) + 112) << 23 | (half & 0x3FFu) << 13;
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static inline uint8_t ToUnitByte(float value) {
    value = value >= 0.0f ? value : 0.0f;
    value = value - 1.0f >= 0.0f ? 1.0f : value;
    return static_cast<uint8_t>(static_cast<int64_t>(value * 255.0f));
}

/** Reads half float pixels and stores them with a common exponent. */
static inline bool ReadHalfFloatsAsRGBE(fiStreamBuf* pStream, grcImage* pImage) {
    uint8_t* pOut = static_cast<uint8_t*>(pImage->m_pBits);
    int count = pImage->m_depth * pImage->m_height * pImage->m_width;
    do {
        uint16_t half[4];
        if (fiStreamBuf_ReadShorts(pStream, half, 4) != 4) {
            return false;
        }
        int exponent = GetHalfExponent(half[2]);
        int other = GetHalfExponent(half[0]);
        const int green = GetHalfExponent(half[1]);
        if (other <= green) {
            other = green;
        }
        if (other > exponent) {
            exponent = other;
        }
        const float scale = 1.0f / static_cast<float>(pow(2.0, static_cast<float>(exponent)));
        pOut[0] = ToUnitByte(HalfToFloat(half[2]) * scale);
        pOut[1] = ToUnitByte(HalfToFloat(half[1]) * scale);
        pOut[2] = ToUnitByte(HalfToFloat(half[0]) * scale);
        pOut[3] = static_cast<uint8_t>(exponent + 0x80);
        pOut += 4;
    } while (--count != 0);
    return true;
}

static inline int GetByteCount(const grcImage* pImage) {
    return pImage->m_depth * pImage->m_stride * pImage->m_height;
}

/** Contents of a file with a FOURCC code: blocks and wide pixels are read as shorts. */
static inline bool ReadFourCCBody(fiStreamBuf* pStream, grcImage* pImage, uint32_t fourCC, uint32_t mipCount) {
    for (grcImage* pLayer = pImage; pLayer != nullptr; pLayer = pLayer->m_pNextLayer) {
        uint32_t missingMips = mipCount;
        for (grcImage* pMip = pLayer; pMip != nullptr; pMip = pMip->m_pNextMip) {
            if (pMip->m_format == grcImage::kRGBE8) {
                if (!ReadHalfFloatsAsRGBE(pStream, pMip)) {
                    return false;
                }
            } else {
                const int count = GetByteCount(pMip) >> 1;
                if (fiStreamBuf_ReadShorts(pStream, static_cast<uint16_t*>(pMip->m_pBits), count) != count) {
                    return false;
                }
            }
            --missingMips;
        }
        // The file has mip levels smaller than a block, which images do not have. Skip one block for each.
        if (missingMips != 0 && pImage->m_type == grcImage::kCube && mipCount > 1 &&
            fourCC != kFourCC_A16B16G16R16F && fourCC != kFourCC_G16R16F) {
            for (uint32_t bytes = pLayer->m_stride * missingMips * 16 / pLayer->m_width; bytes != 0; --bytes) {
                uint8_t skipped;
                fiStreamBuf_Read(pStream, &skipped, 1);
            }
        }
    }
    return true;
}

static inline bool ReadIntBody(fiStreamBuf* pStream, grcImage* pImage) {
    for (grcImage* pLayer = pImage; pLayer != nullptr; pLayer = pLayer->m_pNextLayer) {
        for (grcImage* pMip = pLayer; pMip != nullptr; pMip = pMip->m_pNextMip) {
            const int count = GetByteCount(pMip) >> 2;
            if (fiStreamBuf_ReadInts(pStream, static_cast<uint32_t*>(pMip->m_pBits), count) != count) {
                return false;
            }
        }
    }
    return true;
}

static inline bool ReadByteBody(fiStreamBuf* pStream, grcImage* pImage) {
    for (grcImage* pLayer = pImage; pLayer != nullptr; pLayer = pLayer->m_pNextLayer) {
        for (grcImage* pMip = pLayer; pMip != nullptr; pMip = pMip->m_pNextMip) {
            const int count = GetByteCount(pMip);
            if (fiStreamBuf_Read(pStream, pMip->m_pBits, count) != count) {
                return false;
            }
        }
    }
    return true;
}

/** grcImage::LoadDDS @ 0x8215BC80 | size: 0xD48 */
grcImage* grcImage::LoadDDS(const char* pName) {
    fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, pName, "dds", 1, 1);
    if (pStream == nullptr) {
        return nullptr;
    }

    uint32_t mark;
    fiStreamBuf_ReadInts(pStream, &mark, 1);
    if (mark != MakeFourCC('D', 'D', 'S', ' ')) {
        fiStreamBuf_Close(pStream);
        return nullptr;
    }
    DDSHeader header;
    const int headerWords = sizeof(header) / sizeof(uint32_t);
    if (fiStreamBuf_ReadInts(pStream, &header.m_size, headerWords) != headerWords) {
        nop_8240E6D0("Short read on header for '%s'", pName);
        fiStreamBuf_Close(pStream);
        fiStreamBuf_Close(pStream);  // the original closes twice on this path
        return nullptr;
    }
    if (header.m_size != sizeof(header) || header.m_pixelFormatSize != 32) {
        fiStreamBuf_Close(pStream);
        return nullptr;
    }

    uint32_t mipCount = (header.m_flags & DDSHeader::kMipMapCount) != 0 ? header.m_mipMapCount : 1;
    uint32_t type = kStandard;
    uint32_t depth = 1;
    uint32_t layerCount = 1;
    if ((header.m_caps2 & DDSHeader::kCubeMap) != 0) {
        type = kCube;
        layerCount = 0;
        for (int face = 0; face < 6; ++face) {
            if ((header.m_caps2 & (DDSHeader::kCubeMapFace0 << face)) != 0) {
                ++layerCount;
            }
        }
    } else if ((header.m_caps2 & DDSHeader::kVolume) != 0) {
        type = kVolume;
        depth = header.m_depth;
    }
    if (layerCount == 1 && mipCount == 0) {
        mipCount = 1;
    }

    grcImage* pImage = nullptr;
    bool isComplete;
    if ((header.m_pixelFlags & DDSHeader::kFourCC) != 0) {
        const uint32_t fourCC = header.m_fourCC;
        uint32_t format;
        switch (fourCC) {
        case MakeFourCC('D', 'X', 'T', '1'): format = kDXT1; break;
        case MakeFourCC('D', 'X', 'T', '3'): format = kDXT3; break;
        case MakeFourCC('A', 'T', 'I', '2'): format = kDXN; break;
        case MakeFourCC('D', 'X', 'T', '5'): format = kDXT5; break;
        case kFourCC_A16B16G16R16F: format = g_bConvertHalfFloatImages ? kRGBE8 : kA16B16G16R16F; break;
        case kFourCC_G16R16F: format = kG16R16F; break;
        case kFourCC_G16R16: format = kG16R16; break;
        default:
            nop_8240E6D0("%s - Unrecognized FOURCC code %c%c%c%c", pName, fourCC & 0xFF, (fourCC >> 8) & 0xFF,
                         (fourCC >> 16) & 0xFF, fourCC >> 24);
            fiStreamBuf_Close(pStream);
            return nullptr;
        }
        pImage = Create(header.m_width, header.m_height, depth, format, type, mipCount - 1, layerCount - 1);
        isComplete = ReadFourCCBody(pStream, pImage, fourCC, mipCount);
    } else if ((header.m_pixelFlags & DDSHeader::kRGB) != 0) {
        if (header.m_redMask != 0xFF0000 || header.m_greenMask != 0xFF00 || header.m_blueMask != 0xFF ||
            header.m_bitCount != 32) {
            nop_8240E6D0("%s - Unrecognized RGB format (%d bits total)", pName, header.m_bitCount);
            fiStreamBuf_Close(pStream);
            return nullptr;
        }
        pImage = Create(header.m_width, header.m_height, depth, kA8R8G8B8, type, mipCount - 1, layerCount - 1);
        isComplete = ReadIntBody(pStream, pImage);
    } else if ((header.m_pixelFlags & DDSHeader::kAlpha) != 0) {
        if (header.m_bitCount != 8 || header.m_alphaMask != 0xFF) {
            nop_8240E6D0("%s - Unrecognized alpha format (%d bits total)", pName, header.m_bitCount);
            fiStreamBuf_Close(pStream);
            return nullptr;
        }
        pImage = Create(header.m_width, header.m_height, depth, kA8, type, mipCount - 1, layerCount - 1);
        isComplete = ReadByteBody(pStream, pImage);
    } else if ((header.m_pixelFlags & DDSHeader::kLuminance) != 0) {
        if (header.m_bitCount != 8 || header.m_redMask != 0xFF) {
            nop_8240E6D0("%s - Unrecognized luminance format (%d bits total)", pName, header.m_bitCount);
            fiStreamBuf_Close(pStream);
            return nullptr;
        }
        pImage = Create(header.m_width, header.m_height, depth, kL8, type, mipCount - 1, layerCount - 1);
        isComplete = ReadByteBody(pStream, pImage);
    } else {
        nop_8240E6D0("%s - Neither FOURCC or RGB bits set in pixel format", pName);
        fiStreamBuf_Close(pStream);
        return nullptr;
    }

    if (!isComplete) {
        delete pImage;
        nop_8240E6D0("Short read on body for '%s'", pName);
        pImage = nullptr;
    }
    fiStreamBuf_Close(pStream);
    return pImage;
}

/** grcImage::MakeChecker @ 0x8215C9C8 | size: 0x118 — squares of 4x4 pixels in two colours */
grcImage* grcImage::MakeChecker(int size, uint32_t colorA, uint32_t colorB) {
    grcImage* const pImage = Create(size, size, 1, kA8R8G8B8, kStandard, 0, 0);
    uint32_t* pOut = static_cast<uint32_t*>(pImage->m_pBits);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            *pOut++ = ((x / 4 ^ y / 4) & 1) != 0 ? colorB : colorA;
        }
    }
    return pImage;
}

/** grcImage::Load @ 0x8215CAE0 | size: 0x80 — a file, or a checker pattern if it cannot be loaded */
grcImage* grcImage::Load(const char* pName) {
    grcImage* pImage = LoadDDS(pName);
    if (pImage == nullptr) {
        nop_8240E6D0("[gr-001] Unable to load image '%s'", pName);
        pImage = MakeChecker(32, 0xFFFFFF00, 0xFFFF00FF);
    }
    return pImage;
}
