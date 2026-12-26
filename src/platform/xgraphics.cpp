/**
 * xgraphics.cpp — the texture functions of XGRAPHICS for the host
 * Rockstar Presents Table Tennis
 *
 * Not decompiled: replaces a library of the console (0x8243EA40-0x82447A68, see docs/LIBRARY_CODE.md). Headers have the
 * console's bit fields. The memory behind them has a layout of its own, see LevelLayout, so textures from the game's
 * resource files, which are stored in the console's tiles, cannot be read yet.
 */

#include <algorithm>
#include <cstring>

#include "graphics/d3d_device.hpp"
#include "platform/host_address.h"
#include "platform/host_log.h"
#include "platform/xenon_format.hpp"

namespace host {

static uint32_t Align(uint32_t value, uint32_t alignment) {
    return (value + alignment - 1) / alignment * alignment;
}

LevelLayout GetLevelLayout(D3DResource& texture, uint32_t level) {
    const TextureWords words(texture);
    const uint32_t dataFormat = Field(words.m_word1, 0, 6);
    const uint32_t blockEdge = IsBlockCompressed(dataFormat) ? 4 : 1;
    const Size full = GetSize(texture);
    const uint32_t faceCount = GetType(texture) == kTypeCube ? 6 : 1;

    LevelLayout layout = {};
    layout.m_blockBytes = std::max(kBitsPerTexel[dataFormat] * blockEdge * blockEdge / 8, 1u);
    uint32_t offset = 0;
    for (uint32_t i = 0; i <= level; ++i) {
        layout.m_size = {std::max(full.m_width >> i, 1u), std::max(full.m_height >> i, 1u),
                         std::max(full.m_depth >> i, 1u)};
        layout.m_blocksWide = (layout.m_size.m_width + blockEdge - 1) / blockEdge;
        layout.m_blocksHigh = (layout.m_size.m_height + blockEdge - 1) / blockEdge;
        layout.m_rowPitch = Align(layout.m_blocksWide, 32) * layout.m_blockBytes;
        layout.m_slicePitch = Align(layout.m_rowPitch * layout.m_blocksHigh, 16);
        layout.m_offset = i <= 1 ? 0 : offset;    // the first level has an address of its own
        offset = layout.m_offset + layout.m_slicePitch * layout.m_size.m_depth * faceCount;
    }
    return layout;
}

void GetTextureMemorySize(D3DResource& texture, uint32_t* pBaseSize, uint32_t* pMipSize) {
    const uint32_t faceCount = GetType(texture) == kTypeCube ? 6 : 1;
    const LevelLayout base = GetLevelLayout(texture, 0);
    *pBaseSize = Align(base.m_slicePitch * base.m_size.m_depth * faceCount, 0x1000);

    const uint32_t lastLevel = Field(texture.m_levels, 6, 4);
    *pMipSize = 0;
    if (lastLevel != 0) {
        const LevelLayout last = GetLevelLayout(texture, lastLevel);
        *pMipSize = Align(last.m_offset + last.m_slicePitch * last.m_size.m_depth * faceCount, 0x1000);
    }
}

void SetTextureHeader(D3DResource& texture, uint32_t width, uint32_t height, uint32_t depth, uint32_t levels,
                      D3DFORMAT format, Dimension dimension) {
    if (levels == 0) {
        levels = 1;
        for (uint32_t size = std::max({width, height, depth}); size > 1; size /= 2) {
            ++levels;
        }
    }
    texture.m_common = kTexture << 16 | 1;
    texture.m_fence = 0;
    texture.m_baseFlush = 0;
    texture.m_mipFlush = 0;
    TextureWords words(texture);
    words.m_word0 = 2;    // this is a texture
    words.m_word1 = 0;
    words.m_word2 = dimension == kDimension3D ? (width - 1) | (height - 1) << 11 | (depth - 1) << 22
                                              : (width - 1) | (height - 1) << 13;
    words.m_word3 = 0;
    words.m_word4 = (levels - 1) << 6;
    words.m_word5 = static_cast<uint32_t>(dimension) << 9;
    SetFormat(texture, format);
    const LevelLayout base = GetLevelLayout(texture, 0);
    words.m_word0 |= (base.m_rowPitch / base.m_blockBytes / 32 & 0x1FF) << 22;
}

/** Copies an image into a level. Only whole levels: nothing in the game passes a place or a rectangle. */
static void CopyLevel(void* pDest, const LevelLayout& layout, const void* pSource, uint32_t rowPitch,
                      uint32_t slicePitch) {
    const uint32_t rowSize = std::min(layout.m_blocksWide * layout.m_blockBytes, rowPitch);
    for (uint32_t slice = 0; slice < layout.m_size.m_depth; ++slice) {
        for (uint32_t row = 0; row < layout.m_blocksHigh; ++row) {
            std::memcpy(static_cast<uint8_t*>(pDest) + slice * layout.m_slicePitch + row * layout.m_rowPitch,
                        static_cast<const uint8_t*>(pSource) + slice * slicePitch + row * rowPitch, rowSize);
        }
    }
}

static void SetHeader(D3DResource* pTexture, uint32_t width, uint32_t height, uint32_t depth, uint32_t levels,
                      D3DFORMAT format, Dimension dimension, uint32_t baseOffset, uint32_t mipOffset,
                      uint32_t* pBaseSize, uint32_t* pMipSize) {
    SetTextureHeader(*pTexture, width, height, depth, levels, format, dimension);
    uint32_t baseSize;
    uint32_t mipSize;
    GetTextureMemorySize(*pTexture, &baseSize, &mipSize);
    if (mipSize != 0 && mipOffset == 0xFFFFFFFF) {
        mipOffset = baseOffset + baseSize;    // behind the first level
    }
    pTexture->m_address |= baseOffset & 0xFFFFF000;
    if (mipSize != 0) {
        pTexture->m_mipAddress |= mipOffset & 0xFFFFF000;
    }
    if (pBaseSize != nullptr) {
        *pBaseSize = baseSize;
    }
    if (pMipSize != nullptr) {
        *pMipSize = mipSize;
    }
}

}  // namespace host

using namespace host;

extern "C" {

/** @ 0x8243F538 */
void XGSetTextureHeader(uint32_t width, uint32_t height, uint32_t levels, uint32_t /*usage*/, D3DFORMAT format,
                        uint32_t /*pool*/, uint32_t baseOffset, uint32_t mipOffset, uint32_t /*pitch*/,
                        D3DResource* pTexture, uint32_t* pBaseSize, uint32_t* pMipSize) {
    SetHeader(pTexture, width, height, 1, levels, format, kDimension2D, baseOffset, mipOffset, pBaseSize, pMipSize);
}

/** @ 0x8243F5A8 */
void XGSetCubeTextureHeader(uint32_t edgeLength, uint32_t levels, uint32_t /*usage*/, D3DFORMAT format,
                            uint32_t /*pool*/, uint32_t baseOffset, uint32_t mipOffset, D3DResource* pTexture,
                            uint32_t* pBaseSize, uint32_t* pMipSize) {
    SetHeader(pTexture, edgeLength, edgeLength, 1, levels, format, kDimensionCube, baseOffset, mipOffset, pBaseSize,
              pMipSize);
}

/** @ 0x8243F620 */
void XGSetVolumeTextureHeader(uint32_t width, uint32_t height, uint32_t depth, uint32_t levels, uint32_t /*usage*/,
                              D3DFORMAT format, uint32_t /*pool*/, uint32_t baseOffset, uint32_t mipOffset,
                              D3DResource* pTexture, uint32_t* pBaseSize, uint32_t* pMipSize) {
    SetHeader(pTexture, width, height, depth, levels, format, kDimension3D, baseOffset, mipOffset, pBaseSize, pMipSize);
}

/** @ 0x8243F2D0 */
void XGSetVertexBufferHeader(uint32_t length, uint32_t usage, uint32_t /*pool*/, uint32_t baseOffset,
                             D3DBuffer* pBuffer) {
    const uint32_t kUsageWithoutLock = 4;    // sets the same mark that the game sets for its own memory
    pBuffer->m_common = kVertexBuffer << 16 | 1 | ((usage & kUsageWithoutLock) != 0 ? 0x40000000u : 0);
    pBuffer->m_fence = 0;
    pBuffer->m_baseFlush = 0xFFFF0000;
    pBuffer->m_address = baseOffset | 3;
    pBuffer->m_size = (length & 0x3FFFFFC) | 2;
}

/** Adds the start of the memory to the offsets in a header. @ 0x8243F700 */
void XGOffsetResourceAddress(D3DResource* pResource, void* pBase) {
    const uint32_t base = HostAddress(pBase);
    switch (GetKind(*pResource)) {
    case kVertexBuffer:
    case kIndexBuffer: {
        uint32_t& address = reinterpret_cast<D3DBuffer*>(pResource)->m_address;
        address = ((address & ~3u) + base) | (address & 3);
        break;
    }
    case kTexture:
    case kSurface:
        if (pResource->GetMipAddress() != 0) {
            pResource->m_mipAddress += base & 0xFFFFF000;
        }
        pResource->m_address += base & 0xFFFFF000;
        break;
    }
}

/** @ 0x8243FD80 */
void XGGetTextureDesc(const D3DResource* pTexture, uint32_t level, XGTEXTURE_DESC* pDesc) {
    D3DResource& texture = const_cast<D3DResource&>(*pTexture);
    const LevelLayout layout = GetLevelLayout(texture, level);
    *pDesc = {};
    pDesc->m_resourceType = GetType(texture);
    pDesc->m_width = layout.m_size.m_width;
    pDesc->m_height = layout.m_size.m_height;
    pDesc->m_depth = layout.m_size.m_depth;
    pDesc->m_format = GetFormat(texture);
    pDesc->m_rowPitch = layout.m_rowPitch;
    pDesc->m_slicePitch = layout.m_slicePitch;
    pDesc->m_bitsPerPixel = kBitsPerTexel[pDesc->m_format & 0x3F];
    pDesc->m_widthInBlocks = layout.m_blocksWide;
}

/** @ 0x8243F118 */
void XGTileTextureLevel(uint32_t width, uint32_t height, uint32_t level, uint32_t gpuFormat, uint32_t /*flags*/,
                        void* pDest, const void* pPoint, const void* pSource, uint32_t rowPitch, const void* pRect) {
    if (pPoint != nullptr || pRect != nullptr) {
        HOST_NOT_IMPLEMENTED("copying a part of a level");
        return;
    }
    D3DResource texture;
    SetTextureHeader(texture, width, height, 1, level + 1, static_cast<D3DFORMAT>(gpuFormat | 0x100), kDimension2D);
    CopyLevel(pDest, GetLevelLayout(texture, level), pSource, rowPitch, 0);
}

/** The box is always the whole level, and the point its corner. @ 0x82447868 */
void XGTileVolumeTextureLevel(uint32_t width, uint32_t height, uint32_t depth, uint32_t level, uint32_t gpuFormat,
                              uint32_t /*flags*/, void* pDest, const XGPOINT3D* /*pPoint*/, const void* pSource,
                              uint32_t rowPitch, uint32_t slicePitch, const D3DBOX* /*pBox*/) {
    D3DResource texture;
    SetTextureHeader(texture, width, height, depth, level + 1, static_cast<D3DFORMAT>(gpuFormat | 0x100),
                     kDimension3D);
    CopyLevel(pDest, GetLevelLayout(texture, level), pSource, rowPitch, slicePitch);
}

}  // extern "C"
