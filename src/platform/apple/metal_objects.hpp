/**
 * metal_objects.hpp — what the parts of the Metal renderer share
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. metal_renderer.mm: commands, targets and drawing; metal_textures.mm: textures and samplers;
 * metal_pipelines.mm: shaders and pipeline states. Only for files in src/platform/apple.
 */
#pragma once

#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

#include <cstdint>

#include "platform/host_renderer.hpp"

namespace metal {

/** The only device. Created at the first call; null if the system has none that fits. */
id<MTLDevice> GetDevice();
/** Where the picture is shown. Main thread. */
void SetLayer(CAMetalLayer* pLayer);

// ── Textures (metal_textures.mm) ─────────────────────────────────────────────────────────────────────────────────────

/** Lists of textures and samplers that the shaders read. The numbers are the indices of the buffers in the shaders. */
enum Heap : uint32_t { kHeap2D, kHeap2DArray, kHeap3D, kHeapCube, kHeapSampler, kHeapCount };

struct Texture {
    id<MTLTexture> m_storage;             // to write to
    id<MTLTexture> m_view;                // to read from, in the order red, green, blue, alpha
    Heap           m_heap;
    uint32_t       m_index;               // in the heap
    uint32_t       m_words[6];            // of the console's description, see host::TextureWords
    bool           m_isTarget;            // written by a resolve; the memory of the game has nothing
    int32_t        m_targetChannels[4];   // for HostCopy
    uint64_t       m_usedByEncoder;       // see UseTexture in metal_renderer.mm
};

id<MTLBuffer> GetHeapBuffer(Heap heap);
/** Index 0 of the heap: nothing but zeros. */
const Texture& GetEmptyTexture(Heap heap);
/** For reading. Null if the format is not known. */
Texture* GetTexture(D3DResource* pResource);
/** As the destination of a resolve. */
Texture* GetTargetTexture(D3DResource* pResource);
/** states: 20 values, by D3DSAMPLERSTATETYPE / 4. Returns the index in the heap. */
uint32_t GetSampler(const uint32_t* states);
void     ForgetTexture(const D3DResource* pResource);
/** Places in the heaps can be used again when the commands up to this fence are finished. */
void     ReleaseTextures(uint32_t finishedFence);

// ── Shaders and pipelines (metal_pipelines.mm) ───────────────────────────────────────────────────────────────────────

struct TargetFormats {
    MTLPixelFormat m_colors[4];
    MTLPixelFormat m_depthStencil;
    NSUInteger     m_sampleCount;
};

/** Buffers 0 to 4 are the heaps. */
constexpr NSUInteger kAddressesBuffer = 8;
constexpr NSUInteger kFirstStreamBuffer = 16;     // and the 15 after it; the last one is for inputs without data
constexpr NSUInteger kMissingInputsBuffer = 30;

/** Vertex inputs of 10 bits, which Metal can only read divided by 511: one bit by usage index for each usage. */
struct IntegerInputs {
    uint32_t m_texCoords, m_normals, m_binormals, m_tangents, m_blendWeights;
};

struct Pipeline {
    id<MTLRenderPipelineState> m_state;    // null if it cannot be made
    IntegerInputs              m_integerInputs;
};

uint32_t AddShader(const void* pContainer, size_t size);
/** For the state of a drawing call. vertexStride: of stream 0 if it is not that of the state, or 0. */
const Pipeline& GetPipeline(const hostDrawState& state, const TargetFormats& formats, uint32_t vertexStride);
/** Null: no tests, nothing is written. */
id<MTLDepthStencilState> GetDepthStencilState(const uint32_t* renderStates);
/** For the renderer's own shaders. writeMask: only of the first colour. */
id<MTLRenderPipelineState> GetHostPipeline(NSString* pFragmentName, const TargetFormats& formats, uint32_t colorMask);

}  // namespace metal
