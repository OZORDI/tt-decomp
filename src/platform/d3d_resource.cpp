/**
 * d3d_resource.cpp — textures, surfaces and buffers of Direct3D for the host
 * Rockstar Presents Table Tennis
 *
 * Not decompiled: replaces a library of the console (0x82352298-0x82368158, see docs/LIBRARY_CODE.md). The resources
 * are complete, with the same counters and bit fields as on the console, and textures and buffers have real memory.
 * Surfaces have none: on the console they are in the fast memory of the graphics chip, which the game cannot read.
 */

#include <algorithm>
#include <mutex>

#include "graphics/d3d_device.hpp"
#include "platform/host_address.h"
#include "platform/host_heap.h"
#include "platform/host_renderer.hpp"
#include "platform/xenon_format.hpp"
#include "xam/kernel.h"

using namespace host;

namespace {

constexpr uint32_t kPageSize = 0x1000;

/** Physical memory, because the game asks MmQueryAllocationSize for its size. */
void* AllocateContents(uint32_t size) {
    return MmAllocatePhysicalMemoryEx(0, size, 0, 0, 0xFFFFFFFF, kPageSize);
}

void FreeContents(uint32_t address) {
    if (address != 0) {
        MmFreePhysicalMemory(0, HostPointer(address));
    }
}

// ── The fast memory ──────────────────────────────────────────────────────────────────────────────────────────────────
// 10 MB in 2048 tiles of 80 x 16 samples of 32 bits. Surfaces without a given place get the first free tiles.

constexpr uint32_t kTileCount = 2048;
constexpr uint32_t kTileBytes = 80 * 16 * 4;
constexpr uint32_t kPlacedByLibrary = 0x80000000;    // in m_common

std::mutex& s_tileMutex = *new std::mutex;    // never destroyed, other threads can outlive the static objects
bool s_isTileUsed[kTileCount];

bool TakeTiles(uint32_t count, uint32_t* pFirst) {
    std::lock_guard<std::mutex> lock(s_tileMutex);
    uint32_t free = 0;
    for (uint32_t i = 0; i < kTileCount; ++i) {
        free = s_isTileUsed[i] ? 0 : free + 1;
        if (free == count) {
            *pFirst = i + 1 - count;
            std::fill_n(s_isTileUsed + *pFirst, count, true);
            return true;
        }
    }
    return false;
}

void GiveTiles(uint32_t first, uint32_t count) {
    std::lock_guard<std::mutex> lock(s_tileMutex);
    std::fill_n(s_isTileUsed + first, count, false);
}

D3DBuffer* CreateBuffer(ResourceKind kind, uint32_t size) {
    void* const pMemory = AllocateContents(size != 0 ? size : 1);
    if (pMemory == nullptr) {
        return nullptr;
    }
    D3DBuffer* const pBuffer = static_cast<D3DBuffer*>(hostHeap_AllocateZeroed(sizeof(D3DBuffer), 0));
    pBuffer->m_common = D3DResource::kD3DCreated | kind << 16 | 1;
    pBuffer->m_baseFlush = 0xFFFF0000;
    pBuffer->m_address = HostAddress(pMemory);
    pBuffer->m_size = size;
    return pBuffer;
}

}  // namespace

extern "C" {

// ── Life ─────────────────────────────────────────────────────────────────────────────────────────────────────────────

/** @ 0x82352E78 — a surface that is a level of a texture keeps the texture alive. */
uint32_t D3DResource_AddRef(D3DResource* pResource) {
    if ((pResource->m_common & D3DResource::kRefCountMask) == 0 && GetKind(*pResource) == kSurface &&
        pResource->m_pParent != nullptr) {
        D3DResource_AddRef(pResource->m_pParent);
    }
    ++pResource->m_common;
    return pResource->m_common & D3DResource::kRefCountMask;
}

/** @ 0x82352EE0 — while the device holds the resource, it is only marked as unused. */
uint32_t D3DResource_Release(D3DResource* pResource) {
    if ((pResource->m_common & D3DResource::kRefCountMask) == 1) {
        if (GetKind(*pResource) == kSurface && pResource->m_pParent != nullptr) {
            D3DResource_Release(pResource->m_pParent);
        }
        if ((pResource->m_common & D3DResource::kGpuBusyMask) == 0) {
            D3DResource_Destroy(pResource);
            return 0;
        }
    }
    --pResource->m_common;
    return pResource->m_common & D3DResource::kRefCountMask;
}

/** @ 0x82352708 — does nothing to a resource that the game has made itself. */
void D3DResource_Destroy(D3DResource* pResource) {
    if ((pResource->m_common & D3DResource::kD3DCreated) == 0) {
        return;
    }
    switch (GetKind(*pResource)) {
    case kVertexBuffer:
    case kIndexBuffer:
        FreeContents(reinterpret_cast<D3DBuffer*>(pResource)->m_address & ~3u);
        break;
    case kTexture:
        hostRenderer_ForgetTexture(pResource);
        FreeContents(pResource->GetAddress());
        FreeContents(pResource->GetMipAddress());
        break;
    case kSurface:
        if ((pResource->m_common & kPlacedByLibrary) != 0) {
            GiveTiles(pResource->m_base & 0xFFF, pResource->m_size / kTileBytes);
        }
        break;
    }
    hostHeap_Free(pResource);
}

// ── Buffers ──────────────────────────────────────────────────────────────────────────────────────────────────────────

/** @ 0x82353010 */
D3DBuffer* D3DDevice_CreateVertexBuffer(uint32_t size, uint32_t /*usage*/) {
    D3DBuffer* const pBuffer = CreateBuffer(kVertexBuffer, size);
    if (pBuffer != nullptr) {
        pBuffer->m_address |= 3;
        pBuffer->m_size = (size & 0x3FFFFFC) | 2;
    }
    return pBuffer;
}

/** `format` 0: indices of 16 bits, 1: of 32 bits. @ 0x82353140 */
D3DBuffer* D3DDevice_CreateIndexBuffer(uint32_t size, uint32_t /*usage*/, uint32_t format) {
    D3DBuffer* const pBuffer = CreateBuffer(kIndexBuffer, size);
    if (pBuffer != nullptr && format != 0) {
        pBuffer->m_common |= 0x80000000;
    }
    return pBuffer;
}

/** @ 0x823529E0 — waits until the graphics chip does not read the buffer any more. */
void* D3DBuffer_Lock(D3DBuffer* pBuffer, uint32_t fence, uint32_t /*reason*/, uint32_t /*flags*/,
                     uint32_t /*address*/, uint32_t /*mipAddress*/, uint32_t firstByte, uint32_t /*size*/,
                     uint32_t /*lockFlags*/, uint32_t /*cacheFlags*/) {
    const bool isBound = (pBuffer->m_common & D3DResource::kGpuBusyMask) != 0;
    hostRenderer_WaitForFence(isBound ? hostRenderer_GetCurrentFence() : fence);
    return HostPointer(firstByte);
}

/** Empties caches on the console. @ 0x82352CC8 */
void D3D_UnlockResource(D3DResource* pResource, uint32_t /*address*/, uint32_t /*mipAddress*/) {
    if (GetKind(*pResource) == kTexture) {
        hostRenderer_ForgetTexture(pResource);
    }
}

// ── Textures and surfaces ────────────────────────────────────────────────────────────────────────────────────────────

/** @ 0x823593C0 */
D3DResource* D3DDevice_CreateTexture(uint32_t width, uint32_t height, uint32_t depth, uint32_t levels,
                                     uint32_t /*usage*/, D3DFORMAT format, uint32_t /*pool*/, uint32_t type) {
    D3DResource* const pTexture = static_cast<D3DResource*>(hostHeap_AllocateZeroed(sizeof(D3DResource), 0));
    const Dimension dimension = type == kTypeCube ? kDimensionCube : type == kTypeVolume ? kDimension3D : kDimension2D;
    SetTextureHeader(*pTexture, width, height, dimension == kDimension3D ? depth : 1, levels, format, dimension);
    pTexture->m_common |= D3DResource::kD3DCreated;

    uint32_t baseSize;
    uint32_t mipSize;
    GetTextureMemorySize(*pTexture, &baseSize, &mipSize);
    void* const pBase = AllocateContents(baseSize);
    void* const pMips = mipSize != 0 ? AllocateContents(mipSize) : nullptr;
    if (pBase == nullptr || (mipSize != 0 && pMips == nullptr)) {
        FreeContents(HostAddress(pBase));
        hostHeap_Free(pTexture);
        return nullptr;
    }
    pTexture->m_address |= HostAddress(pBase);
    pTexture->m_mipAddress |= HostAddress(pMips);
    return pTexture;
}

/** @ 0x823594E0 — the sizes are those of the console, the game computes places from them. */
D3DResource* D3DDevice_CreateSurface(uint32_t width, uint32_t height, D3DFORMAT format, uint32_t multiSample,
                                     const D3DSURFACE_PARAMETERS* pParameters) {
    uint32_t dataFormat = format & 0x3F;
    const uint32_t kBlendable10Bit = 0x36;    // the chip has another number for it
    if (dataFormat == kBlendable10Bit) {
        dataFormat = 7;
    }
    const uint32_t samplesWide = multiSample == 2 ? width * 2 : width;
    const uint32_t samplesHigh = multiSample >= 1 ? height * 2 : height;
    const uint32_t formatBits = format & 0x3F;
    const uint32_t sampleBytes = formatBits == 0x15 || formatBits == 0x20 || formatBits == 0x25 ? 8 : 4;
    const uint32_t tileCount = ((samplesHigh + 15) & ~15u) * ((samplesWide + 79) / 80 * 80) * sampleBytes / kTileBytes;

    uint32_t firstTile = 0;
    uint32_t common = D3DResource::kD3DCreated | kSurface << 16 | 1;
    if (pParameters != nullptr) {
        firstTile = pParameters->m_base;
    } else if (TakeTiles(tileCount, &firstTile)) {
        common |= kPlacedByLibrary;
    } else {
        return nullptr;
    }

    D3DResource* const pSurface = static_cast<D3DResource*>(hostHeap_AllocateZeroed(sizeof(D3DResource), 0));
    TextureWords words(*pSurface);
    words.m_word2 = (width - 1) | (height - 1) << 13;
    words.m_word5 = kDimension2D << 9;
    SetFormat(*pSurface, format);
    words.m_word1 = (words.m_word1 & ~0x3Fu) | dataFormat;
    pSurface->m_common = common;
    pSurface->m_baseFlush = 0xFFFF0000;
    pSurface->m_size = tileCount * kTileBytes;
    pSurface->m_surfaceInfo = multiSample << 16;
    pSurface->m_base = firstTile & 0xFFF;
    return pSurface;
}

/** @ 0x82358928 */
void D3DTexture_GetLevelDesc(D3DResource* pTexture, uint32_t level, D3DSURFACE_DESC* pDesc) {
    const LevelLayout layout = GetLevelLayout(*pTexture, level);
    *pDesc = {};
    pDesc->m_format = GetFormat(*pTexture);
    pDesc->m_type = GetType(*pTexture);
    pDesc->m_multiSampleType = GetKind(*pTexture) == kSurface ? pTexture->m_surfaceInfo >> 16 & 3 : 0;  // multisampling
    pDesc->m_width = layout.m_size.m_width;
    pDesc->m_height = layout.m_size.m_height;
}

/** @ 0x82358E20 */
void D3DTexture_LockLevel(D3DResource* pTexture, uint32_t face, uint32_t level, uint32_t /*flags*/, void** ppBits,
                          uint32_t* pRowPitch, uint32_t* pSlicePitch, uint32_t* pTotalSize) {
    const LevelLayout layout = GetLevelLayout(*pTexture, level);
    const uint32_t start = level == 0 ? pTexture->GetAddress() : pTexture->GetMipAddress();
    *ppBits = HostPointerTo<uint8_t>(start) + layout.m_offset + face * layout.m_slicePitch;
    *pRowPitch = layout.m_rowPitch;
    *pSlicePitch = layout.m_slicePitch;
    *pTotalSize = layout.m_slicePitch * layout.m_size.m_depth;
}

}  // extern "C"
