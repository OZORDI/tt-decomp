/**
 * metal_textures.mm — textures and samplers of the Metal renderer
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. A texture of the game is a description with the bit fields of the console and memory that
 * the converter (tools/assets) has put in rows and in the byte order of the host. The first use copies it to a Metal
 * texture. The texture stays until the game writes to the memory or gives it to another resource.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/block_pictures.hpp"
#include "platform/apple/metal_objects.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <unordered_map>
#include <vector>

#include "platform/host_address.h"
#include "platform/host_log.h"
#include "platform/xenon_format.hpp"

namespace metal {

namespace {

constexpr uint32_t kHeapSize = 4096;
constexpr uint32_t kColorFormat = 0x06;    // 8 bits for each part

/** A format of the console. Its components are counted from the lowest bit; m_channels: where Metal has each of them. */
struct Format {
    uint8_t        m_dataFormat;
    MTLPixelFormat m_pixelFormat;
    int8_t         m_channels[4];
};
const Format kFormats[] = {
    {0x02, MTLPixelFormatR8Unorm, {0, 1, 2, 3}},
    {0x04, MTLPixelFormatB5G6R5Unorm, {2, 1, 0, 3}},
    {0x06, MTLPixelFormatRGBA8Unorm, {0, 1, 2, 3}},
    {0x07, MTLPixelFormatRGB10A2Unorm, {0, 1, 2, 3}},
    {0x0A, MTLPixelFormatRG8Unorm, {0, 1, 2, 3}},
    {0x12, MTLPixelFormatBC1_RGBA, {0, 1, 2, 3}},
    {0x13, MTLPixelFormatBC2_RGBA, {0, 1, 2, 3}},
    {0x14, MTLPixelFormatBC3_RGBA, {0, 1, 2, 3}},
    {0x16, MTLPixelFormatR32Float, {0, 1, 2, 3}},        // depth, only as the destination of a resolve
    {0x17, MTLPixelFormatR32Float, {0, 1, 2, 3}},        // the same with floating point
    {0x18, MTLPixelFormatR16Unorm, {0, 1, 2, 3}},
    {0x19, MTLPixelFormatRG16Unorm, {0, 1, 2, 3}},
    {0x1A, MTLPixelFormatRGBA16Unorm, {0, 1, 2, 3}},
    {0x1D, MTLPixelFormatRGBA16Float, {0, 1, 2, 3}},
    {0x1E, MTLPixelFormatR16Float, {0, 1, 2, 3}},
    {0x1F, MTLPixelFormatRG16Float, {0, 1, 2, 3}},
    {0x20, MTLPixelFormatRGBA16Float, {0, 1, 2, 3}},
    {0x24, MTLPixelFormatR32Float, {0, 1, 2, 3}},
    {0x25, MTLPixelFormatRG32Float, {0, 1, 2, 3}},
    {0x26, MTLPixelFormatRGBA32Float, {0, 1, 2, 3}},
    {0x31, MTLPixelFormatBC5_RGUnorm, {0, 1, 2, 3}},
    {0x3B, MTLPixelFormatBC4_RUnorm, {0, 1, 2, 3}},
};

/** What the program has to decode itself on this device. */
BlockFormat GetDecodedFormat(const Format& format) {
    static const bool s_readsBlocks = [] {
        if (@available(iOS 16.4, *)) {
            return static_cast<bool>(GetDevice().supportsBCTextureCompression);
        }
        return false;
    }();
    if (s_readsBlocks) {
        return BlockFormat::None;
    }
    switch (format.m_pixelFormat) {
    case MTLPixelFormatBC1_RGBA:   return BlockFormat::Bc1;
    case MTLPixelFormatBC2_RGBA:   return BlockFormat::Bc2;
    case MTLPixelFormatBC3_RGBA:   return BlockFormat::Bc3;
    case MTLPixelFormatBC4_RUnorm: return BlockFormat::Bc4;
    case MTLPixelFormatBC5_RGUnorm: return BlockFormat::Bc5;
    default:                       return BlockFormat::None;
    }
}

MTLPixelFormat GetPixelFormat(const Format& format) {
    switch (GetDecodedFormat(format)) {
    case BlockFormat::None: return format.m_pixelFormat;
    case BlockFormat::Bc4:  return MTLPixelFormatR8Unorm;
    case BlockFormat::Bc5:  return MTLPixelFormatRG8Unorm;
    default:                return MTLPixelFormatRGBA8Unorm;
    }
}

struct Retired {
    uint32_t                 m_fence;
    std::unique_ptr<Texture> m_pTexture;
};

struct State {
    id<MTLBuffer>                                                    m_heaps[kHeapCount];
    std::vector<uint32_t>                                            m_free[kHeapCount];
    uint32_t                                                         m_next[kHeapCount];
    Texture                                                          m_empty[kHeapSampler];
    std::unordered_map<const D3DResource*, std::unique_ptr<Texture>> m_textures;
    std::vector<Retired>                                             m_retired;
    std::unordered_map<uint64_t, uint32_t>                           m_samplers;
    std::vector<id<MTLSamplerState>>                                 m_samplerStates;    // keeps them alive
    bool                                                             m_isReady;
};

// Never destroyed: at the end of the program other threads can still draw while the static objects go away.
State& s_state = *new State();

void WriteHeap(Heap heap, uint32_t index, MTLResourceID resource) {
    static_cast<MTLResourceID*>(s_state.m_heaps[heap].contents)[index] = resource;
}

/** Returns 0, the empty texture, if the heap is full. */
uint32_t TakePlace(Heap heap) {
    std::vector<uint32_t>& free = s_state.m_free[heap];
    if (!free.empty()) {
        const uint32_t index = free.back();
        free.pop_back();
        return index;
    }
    if (s_state.m_next[heap] == kHeapSize) {
        HOST_NOT_IMPLEMENTED("more than 4095 textures or samplers of one kind");
        return 0;
    }
    return s_state.m_next[heap]++;
}

void Prepare() {
    if (s_state.m_isReady) {
        return;
    }
    s_state.m_isReady = true;
    id<MTLDevice> const device = GetDevice();
    for (uint32_t heap = 0; heap < kHeapCount; ++heap) {
        s_state.m_heaps[heap] = [device newBufferWithLength:kHeapSize * sizeof(MTLResourceID)
                                                    options:MTLResourceStorageModeShared];
    }
    static const MTLTextureType kTypes[kHeapSampler] = {MTLTextureType2D, MTLTextureType2DArray, MTLTextureType3D,
                                                        MTLTextureTypeCube};
    const uint32_t kZero = 0;
    for (uint32_t heap = 0; heap < kHeapSampler; ++heap) {
        MTLTextureDescriptor* const descriptor = [MTLTextureDescriptor new];
        descriptor.textureType = kTypes[heap];
        descriptor.pixelFormat = MTLPixelFormatRGBA8Unorm;
        descriptor.storageMode = MTLStorageModeShared;
        id<MTLTexture> const texture = [device newTextureWithDescriptor:descriptor];
        for (NSUInteger slice = 0; slice < (heap == kHeapCube ? 6 : 1); ++slice) {
            [texture replaceRegion:MTLRegionMake3D(0, 0, 0, 1, 1, 1) mipmapLevel:0 slice:slice withBytes:&kZero
                       bytesPerRow:4 bytesPerImage:4];
        }
        Texture& empty = s_state.m_empty[heap];
        empty.m_storage = texture;
        empty.m_view = texture;
        empty.m_heap = static_cast<Heap>(heap);
        for (uint32_t i = 0; i < kHeapSize; ++i) {
            WriteHeap(static_cast<Heap>(heap), i, texture.gpuResourceID);
        }
        s_state.m_next[heap] = 1;
    }
}

const Format* FindFormat(uint32_t dataFormat) {
    for (const Format& format : kFormats) {
        if (format.m_dataFormat == dataFormat) {
            return &format;
        }
    }
    static uint64_t s_reported = 0;
    if ((s_reported >> dataFormat & 1) == 0) {
        s_reported |= 1ull << dataFormat;
        std::fprintf(stderr, "[metal] textures of the format 0x%02X are not known\n", dataFormat);
    }
    return nullptr;
}

/** The swizzle of the console: 3 bits for each part of the colour; 0-3 a component, 4 zero, 5 one. */
uint32_t GetSwizzle(D3DResource& resource, int part) {
    return host::Field(resource.m_swizzle, 1 + part * 3, 3);
}

MTLTextureSwizzle GetChannel(const Format& format, uint32_t component) {
    if (component >= 4) {
        return component == 5 ? MTLTextureSwizzleOne : MTLTextureSwizzleZero;
    }
    return static_cast<MTLTextureSwizzle>(MTLTextureSwizzleRed + format.m_channels[component]);
}

void CopyWords(D3DResource& resource, uint32_t (&words)[6]) {
    const host::TextureWords source(resource);
    const uint32_t values[6] = {source.m_word0, source.m_word1, source.m_word2, source.m_word3, source.m_word4,
                                source.m_word5};
    std::memcpy(words, values, sizeof(words));
}

void Retire(std::unique_ptr<Texture> pTexture) {
    DropCopy(*pTexture);
    if (pTexture->m_pReplacement != nullptr) {
        Retire(std::move(pTexture->m_pReplacement));
    }
    s_state.m_retired.push_back({hostRenderer_GetCurrentFence(), std::move(pTexture)});
}

/** What the game draws in the size of the screen has the size of the picture in the window. */
PictureSize GetTargetSize(const host::Size& size) {
    return size.m_width == kScreenWidth && size.m_height == kScreenHeight ? GetPictureSize()
                                                                          : PictureSize{size.m_width, size.m_height};
}

}  // namespace

bool HasShadowPlanes(const host::Size& size) {
    return GetSoftShadows().m_hasPlanes != 0 && size.m_width == kScreenWidth / 2 && size.m_height == kScreenHeight / 2;
}

bool KeepsLight(uint32_t dataFormat, const host::Size& size) {
    return dataFormat == kColorFormat && size.m_width == kScreenWidth && size.m_height == kScreenHeight && GetSceneHeadroom() > 0.0f;
}

PictureSize GetShadowPlaneSize() {
    const PictureSize picture = GetPictureSize();
    return {std::max(picture.m_width / 2, 1u), std::max(picture.m_height / 2, 1u)};
}

namespace {

/** Without contents. */
std::unique_ptr<Texture> CreateTexture(D3DResource& resource, bool isTarget) {
    const host::TextureWords words(resource);
    const Format* const pFormat = FindFormat(host::Field(words.m_word1, 0, 6));
    if (pFormat == nullptr) {
        return nullptr;
    }
    const host::Size size = host::GetSize(resource);
    const host::ResourceType type = host::GetType(resource);
    MTLTextureDescriptor* const descriptor = [MTLTextureDescriptor new];
    descriptor.textureType = type == host::kTypeCube ? MTLTextureTypeCube
                             : type == host::kTypeVolume ? MTLTextureType3D : MTLTextureType2D;
    const bool isPlane = isTarget && HasShadowPlanes(size);
    descriptor.pixelFormat = isPlane ? kShadowPlaneFormat
                             : isTarget && KeepsLight(pFormat->m_dataFormat, size) ? kLightFormat : GetPixelFormat(*pFormat);
    const PictureSize physicalSize = isPlane ? GetShadowPlaneSize()
                                     : isTarget ? GetTargetSize(size) : PictureSize{size.m_width, size.m_height};
    descriptor.width = physicalSize.m_width;
    descriptor.height = physicalSize.m_height;
    descriptor.depth = size.m_depth;
    descriptor.mipmapLevelCount = host::Field(words.m_word4, 6, 4) + 1;
    descriptor.usage = MTLTextureUsageShaderRead | (isTarget ? MTLTextureUsageRenderTarget : 0);
    descriptor.storageMode = isTarget ? MTLStorageModePrivate : MTLStorageModeShared;

    auto pTexture = std::make_unique<Texture>();
    pTexture->m_storage = [GetDevice() newTextureWithDescriptor:descriptor];
    if (pTexture->m_storage == nil) {
        return nullptr;
    }
    const MTLTextureSwizzleChannels swizzle = MTLTextureSwizzleChannelsMake(
        GetChannel(*pFormat, GetSwizzle(resource, 0)), GetChannel(*pFormat, GetSwizzle(resource, 1)),
        GetChannel(*pFormat, GetSwizzle(resource, 2)), GetChannel(*pFormat, GetSwizzle(resource, 3)));
    pTexture->m_view = [pTexture->m_storage
        newTextureViewWithPixelFormat:descriptor.pixelFormat
                          textureType:descriptor.textureType
                               levels:NSMakeRange(0, descriptor.mipmapLevelCount)
                               slices:NSMakeRange(0, type == host::kTypeCube ? 6 : 1)
                              swizzle:swizzle];
    pTexture->m_heap = type == host::kTypeCube ? kHeapCube : type == host::kTypeVolume ? kHeap3D : kHeap2D;
    pTexture->m_index = TakePlace(pTexture->m_heap);
    if (pTexture->m_index != 0) {
        WriteHeap(pTexture->m_heap, pTexture->m_index, pTexture->m_view.gpuResourceID);
    }
    pTexture->m_isTarget = isTarget;
    pTexture->m_width = size.m_width;
    pTexture->m_height = size.m_height;
    std::fill_n(pTexture->m_targetChannels, 4, -1);
    for (int part = 3; part >= 0; --part) {
        const uint32_t component = GetSwizzle(resource, part);
        if (component < 4) {
            pTexture->m_targetChannels[pFormat->m_channels[component]] = part;
        }
    }
    CopyWords(resource, pTexture->m_words);
    return pTexture;
}

/** From the memory of the game. */
void Fill(Texture& texture, D3DResource& resource) {
    const NSUInteger levelCount = texture.m_storage.mipmapLevelCount;
    const uint32_t sliceCount = texture.m_heap == kHeapCube ? 6 : 1;
    const Format* const pFormat = FindFormat(host::Field(host::TextureWords(resource).m_word1, 0, 6));
    const BlockFormat decoded = pFormat != nullptr ? GetDecodedFormat(*pFormat) : BlockFormat::None;
    std::vector<uint8_t> pixels;
    for (uint32_t level = 0; level < levelCount; ++level) {
        const uint32_t start = level == 0 ? resource.GetAddress() : resource.GetMipAddress();
        if (start == 0) {
            return;
        }
        const host::LevelLayout layout = host::GetLevelLayout(resource, level);
        const uint8_t* const pLevel = HostPointerTo<const uint8_t>(start) + layout.m_offset;
        const MTLRegion region = MTLRegionMake3D(0, 0, 0, layout.m_size.m_width, layout.m_size.m_height,
                                                 layout.m_size.m_depth);
        if (decoded != BlockFormat::None) {
            const host::Size& size = layout.m_size;
            const size_t rowSize = static_cast<size_t>(size.m_width) * GetPixelSize(decoded);
            const size_t sliceSize = rowSize * size.m_height;
            pixels.resize(sliceSize * size.m_depth);
            for (uint32_t slice = 0; slice < sliceCount; ++slice) {
                for (uint32_t depth = 0; depth < size.m_depth; ++depth) {
                    DecodeBlocks(decoded, pLevel + (slice + depth) * layout.m_slicePitch, layout.m_rowPitch, size.m_width,
                                 size.m_height, pixels.data() + depth * sliceSize);
                }
                [texture.m_storage replaceRegion:region mipmapLevel:level slice:slice withBytes:pixels.data()
                                     bytesPerRow:rowSize bytesPerImage:sliceSize];
            }
            continue;
        }
        for (uint32_t slice = 0; slice < sliceCount; ++slice) {
            [texture.m_storage replaceRegion:region mipmapLevel:level slice:slice
                                   withBytes:pLevel + slice * layout.m_slicePitch bytesPerRow:layout.m_rowPitch
                               bytesPerImage:layout.m_slicePitch];
        }
    }
}

Texture* Find(D3DResource* pResource) {
    const auto found = s_state.m_textures.find(pResource);
    if (found == s_state.m_textures.end()) {
        return nullptr;
    }
    uint32_t words[6];
    CopyWords(*pResource, words);
    if (std::memcmp(words, found->second->m_words, sizeof(words)) != 0) {
        Retire(std::move(found->second));
        s_state.m_textures.erase(found);
        return nullptr;
    }
    return found->second.get();
}

Texture* Add(D3DResource* pResource, std::unique_ptr<Texture> pTexture) {
    Texture* const pResult = pTexture.get();
    if (pResult != nullptr) {
        s_state.m_textures[pResource] = std::move(pTexture);
    }
    return pResult;
}

MTLSamplerAddressMode GetAddressMode(uint32_t mode) {
    switch (mode) {
    case 0:  return MTLSamplerAddressModeRepeat;
    case 1:  return MTLSamplerAddressModeMirrorRepeat;
    case 3:
    case 5:
    case 7:  return MTLSamplerAddressModeMirrorClampToEdge;
    case 6:  return MTLSamplerAddressModeClampToBorderColor;
    default: return MTLSamplerAddressModeClampToEdge;
    }
}

}  // namespace

id<MTLBuffer> GetHeapBuffer(Heap heap) {
    Prepare();
    return s_state.m_heaps[heap];
}

const Texture& GetEmptyTexture(Heap heap) {
    Prepare();
    return s_state.m_empty[heap];
}

Texture* GetTexture(D3DResource* pResource) {
    Prepare();
    if (Texture* const pTexture = Find(pResource)) {
        return pTexture;
    }
    std::unique_ptr<Texture> pTexture = CreateTexture(*pResource, false);
    if (pTexture != nullptr) {
        Fill(*pTexture, *pResource);
    }
    return Add(pResource, std::move(pTexture));
}

Texture* GetTargetTexture(D3DResource* pResource) {
    Prepare();
    if (Texture* const pTexture = Find(pResource)) {
        const host::Size gameSize = {pTexture->m_width, pTexture->m_height, 1};
        const PictureSize size = HasShadowPlanes(gameSize) ? GetShadowPlaneSize() : GetTargetSize(gameSize);
        const uint32_t dataFormat = host::Field(host::TextureWords(*pResource).m_word1, 0, 6);
        const bool hasFormat = dataFormat != kColorFormat || HasShadowPlanes(gameSize) ||
                               (pTexture->m_storage.pixelFormat == kLightFormat) == KeepsLight(dataFormat, gameSize);
        if (pTexture->m_isTarget && hasFormat && size == PictureSize{static_cast<uint32_t>(pTexture->m_storage.width),
                                                                     static_cast<uint32_t>(pTexture->m_storage.height)}) {
            return pTexture;
        }
        ForgetTexture(pResource);
    }
    return Add(pResource, CreateTexture(*pResource, true));
}

uint32_t GetSampler(const uint32_t* states) {
    Prepare();
    const auto get = [states](uint32_t state) { return states[state / 4]; };
    const uint32_t kPoint = 0;
    const uint32_t kNoMips = 2;
    const uint32_t kAnisotropic = 4;
    const uint32_t kBorderColor = 0x0C;
    const uint32_t minFilter = get(D3DSAMP_MINFILTER);
    const uint32_t magFilter = get(D3DSAMP_MAGFILTER);
    const uint32_t mipFilter = get(D3DSAMP_MIPFILTER);
    const uint32_t anisotropy =
        minFilter == kAnisotropic ? std::min(std::max(get(D3DSAMP_MAXANISOTROPY), 1u), 16u) : 1;
    const bool hasWhiteBorder = get(kBorderColor) != 0;
    const uint64_t key = (get(D3DSAMP_ADDRESSU) & 7) | (get(D3DSAMP_ADDRESSV) & 7) << 3 |
                         (get(D3DSAMP_ADDRESSW) & 7) << 6 | (minFilter & 7) << 9 | (magFilter & 7) << 12 |
                         (mipFilter & 3) << 15 | anisotropy << 17 | (hasWhiteBorder ? 1u << 22 : 0);
    const auto found = s_state.m_samplers.find(key);
    if (found != s_state.m_samplers.end()) {
        return found->second;
    }
    MTLSamplerDescriptor* const descriptor = [MTLSamplerDescriptor new];
    descriptor.sAddressMode = GetAddressMode(get(D3DSAMP_ADDRESSU));
    descriptor.tAddressMode = GetAddressMode(get(D3DSAMP_ADDRESSV));
    descriptor.rAddressMode = GetAddressMode(get(D3DSAMP_ADDRESSW));
    descriptor.minFilter = minFilter == kPoint ? MTLSamplerMinMagFilterNearest : MTLSamplerMinMagFilterLinear;
    descriptor.magFilter = magFilter == kPoint ? MTLSamplerMinMagFilterNearest : MTLSamplerMinMagFilterLinear;
    descriptor.mipFilter = mipFilter == kNoMips ? MTLSamplerMipFilterNotMipmapped
                           : mipFilter == kPoint ? MTLSamplerMipFilterNearest : MTLSamplerMipFilterLinear;
    descriptor.maxAnisotropy = anisotropy;
    descriptor.borderColor = hasWhiteBorder ? MTLSamplerBorderColorOpaqueWhite : MTLSamplerBorderColorTransparentBlack;
    descriptor.supportArgumentBuffers = YES;
    id<MTLSamplerState> const sampler = [GetDevice() newSamplerStateWithDescriptor:descriptor];
    const uint32_t index = TakePlace(kHeapSampler);
    WriteHeap(kHeapSampler, index, sampler.gpuResourceID);
    s_state.m_samplerStates.push_back(sampler);
    s_state.m_samplers[key] = index;
    return index;
}

void ForgetTexture(const D3DResource* pResource) {
    const auto found = s_state.m_textures.find(pResource);
    if (found != s_state.m_textures.end()) {
        Retire(std::move(found->second));
        s_state.m_textures.erase(found);
    }
}

void RetireTexture(std::unique_ptr<Texture> pTexture) {
    Retire(std::move(pTexture));
}

std::unique_ptr<Texture> MakePlain(id<MTLTexture> storage, const Texture& other) {
    const auto pick = [&other](MTLTextureSwizzle old, MTLTextureSwizzle own) {
        return old == MTLTextureSwizzleZero || old == MTLTextureSwizzleOne ? old : own;
    };
    const MTLTextureSwizzleChannels old = other.m_view.swizzle;
    auto pTexture = std::make_unique<Texture>();
    pTexture->m_storage = storage;
    pTexture->m_view = [storage newTextureViewWithPixelFormat:storage.pixelFormat
                                                  textureType:storage.textureType
                                                       levels:NSMakeRange(0, 1)
                                                       slices:NSMakeRange(0, 1)
                                                      swizzle:MTLTextureSwizzleChannelsMake(
                                                                  pick(old.red, MTLTextureSwizzleRed),
                                                                  pick(old.green, MTLTextureSwizzleGreen),
                                                                  pick(old.blue, MTLTextureSwizzleBlue),
                                                                  pick(old.alpha, MTLTextureSwizzleAlpha))];
    pTexture->m_heap = other.m_heap;
    pTexture->m_index = TakePlace(other.m_heap);
    if (pTexture->m_index != 0) {
        WriteHeap(pTexture->m_heap, pTexture->m_index, pTexture->m_view.gpuResourceID);
    }
    for (int i = 0; i < 4; ++i) {
        pTexture->m_targetChannels[i] = i;
    }
    return pTexture;
}

void Replace(Texture& texture, id<MTLTexture> replacement) {
    std::unique_ptr<Texture>& pOld = texture.m_pReplacement;
    if ((pOld != nullptr ? pOld->m_view : nil) == replacement) {
        return;
    }
    if (pOld != nullptr) {
        Retire(std::move(pOld));
    }
    if (replacement == nil) {
        return;
    }
    // A place of its own in the heap: drawing calls that are not finished still need the other one.
    pOld = std::make_unique<Texture>();
    pOld->m_storage = pOld->m_view = replacement;
    pOld->m_heap = kHeap2D;
    pOld->m_index = TakePlace(kHeap2D);
    if (pOld->m_index != 0) {
        WriteHeap(kHeap2D, pOld->m_index, replacement.gpuResourceID);
    }
}

void ReleaseTextures(uint32_t finishedFence) {
    auto& retired = s_state.m_retired;
    for (Retired& entry : retired) {
        if (entry.m_fence > finishedFence) {
            continue;
        }
        const Texture& texture = *entry.m_pTexture;
        if (texture.m_index != 0) {
            WriteHeap(texture.m_heap, texture.m_index, s_state.m_empty[texture.m_heap].m_view.gpuResourceID);
            s_state.m_free[texture.m_heap].push_back(texture.m_index);
        }
        entry.m_pTexture.reset();
    }
    retired.erase(std::remove_if(retired.begin(), retired.end(),
                                 [](const Retired& entry) { return entry.m_pTexture == nullptr; }),
                  retired.end());
}

}  // namespace metal

#endif  // TT_PLATFORM_APPLE
