/**
 * metal_renderer.mm — commands, targets and drawing of the Metal renderer
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The console draws into 10 MB of fast memory and copies the result to textures ("resolve").
 * Here each surface is a Metal texture of its own that only the graphics chip sees, and a resolve is a copy to the texture
 * of the game. Clears become the load action of the next pass where that is possible.
 *
 * Vertices and indices are read from the heap of the game without a copy. The constants of the shaders, the vertices that
 * are written during the frame and the indices for shapes that Metal does not have come from buffers that belong to one
 * command buffer and are used again when it is finished.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/metal_objects.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <tuple>
#include <vector>

#include "platform/apple/host_shader_types.h"
#include "platform/host_address.h"
#include "platform/host_heap.h"
#include "platform/host_log.h"
#include "platform/xenon_format.hpp"

namespace metal {

namespace {

constexpr int kFrameCount = 3;                      // command buffers that can be on their way
constexpr size_t kUploadBlock = 8 << 20;
constexpr size_t kWindowStep = 16 << 20;            // parts of the heap that are given to Metal, see FindInHeap
constexpr size_t kWindowSize = 32 << 20;
constexpr NSUInteger kSamplerSlots = 16;

/** What the shaders of the game find behind the third address; shader_common.h of XenosRecomp with xenos_recomp.patch. */
struct SharedConstants {
    struct IndexedVertices {
        uint64_t m_address;
        uint32_t m_stride;
        uint32_t m_offset;
    };
    uint32_t        m_textures[4][kSamplerSlots];    // by Heap
    uint32_t        m_samplers[kSamplerSlots];
    uint32_t        m_booleans;
    IntegerInputs   m_integerInputs;
    float           m_positionOffset[2];             // times w
    float           m_clipPlane[4];
    uint32_t        m_isClipPlaneEnabled;
    float           m_alphaThreshold;
    uint32_t        m_reserved[2];
    IndexedVertices m_indexedVertices[8];            // by usage index of the position
    float           m_positionScale[2];
};
static_assert(offsetof(SharedConstants, m_booleans) == 320 && offsetof(SharedConstants, m_positionOffset) == 344 &&
              offsetof(SharedConstants, m_clipPlane) == 352 && offsetof(SharedConstants, m_indexedVertices) == 384 &&
              offsetof(SharedConstants, m_positionScale) == 512, "the layout in the shaders");

struct Addresses {
    uint64_t m_vertexConstants, m_pixelConstants, m_sharedConstants;
};

struct Upload {
    id<MTLBuffer> m_buffer;
    size_t        m_offset;
    void*         m_pMemory;

    uint64_t GetAddress() const { return m_buffer.gpuAddress + m_offset; }
};

/** What one command buffer needs. */
struct Frame {
    struct Block {
        id<MTLBuffer> m_buffer;
        size_t        m_used;
    };
    std::vector<Block> m_blocks;
    uint32_t           m_fence = 0;
};

/** A surface in the fast memory. */
struct Target {
    id<MTLTexture> m_texture;
    bool           m_hasPendingClear;
    float          m_clearColor[4];
    float          m_clearDepth;
    uint32_t       m_clearStencil;
};
/** Place, format, width, height, multisampling */
typedef std::tuple<uint32_t, uint32_t, uint32_t, uint32_t, uint32_t> TargetKey;

/** The fourth corner of a rectangle, to be computed when the game has written the three others. */
struct Rectangles {
    uint8_t*                       m_pVertices;
    uint32_t                       m_count, m_stride;    // count of corners from the game
    std::vector<D3DVERTEXELEMENT9> m_elements;
};

struct Attachments {
    Target* m_pColors[4];
    Target* m_pDepthStencil;

    bool operator==(const Attachments& other) const {
        return std::equal(m_pColors, m_pColors + 4, other.m_pColors) && m_pDepthStencil == other.m_pDepthStencil;
    }
};

struct State {
    std::recursive_mutex         m_mutex;
    id<MTLCommandQueue>          m_queue;
    id<MTLCommandBuffer>         m_commands;
    id<MTLRenderCommandEncoder>  m_encoder;
    uint64_t                     m_encoderNumber = 0;
    Attachments                  m_attachments{};
    TargetFormats                m_formats{};
    NSUInteger                   m_width = 0, m_height = 0;    // of the pass
    std::map<TargetKey, Target>  m_targets;
    uint32_t                     m_tiledWidth = 0, m_tiledHeight = 0;

    Frame                        m_frames[kFrameCount];
    int                          m_frame = 0;
    uint32_t                     m_fence = 1;                  // of the commands that are being written
    std::vector<Rectangles>      m_rectangles;
    uint64_t                     m_vertexConstants = 0;        // addresses of the last copies in this command buffer
    uint64_t                     m_pixelConstants = 0;
    id<MTLBuffer>                m_missingInputs;

    uint8_t*                     m_pHeap = nullptr;
    size_t                       m_heapSize = 0;
    std::vector<id<MTLBuffer>>   m_windows;
    std::vector<uint64_t>        m_windowUsedByEncoder;

    CAMetalLayer*                m_layer;
    std::atomic<uint32_t>        m_pictureCount = 0;
    uint32_t                     m_drawCount = 0, m_skippedCount = 0;    // in this picture
};

// Never destroyed: at the end of the program other threads can still draw while the static objects go away.
State& s_state = *new State();

std::mutex&              s_fenceMutex = *new std::mutex;
std::condition_variable& s_fenceReached = *new std::condition_variable;
uint32_t                 s_finishedFence = 0;

uint32_t GetFinishedFence() {
    std::lock_guard<std::mutex> lock(s_fenceMutex);
    return s_finishedFence;
}

void WaitUntilFinished(uint32_t fence) {
    std::unique_lock<std::mutex> lock(s_fenceMutex);
    if (!s_fenceReached.wait_for(lock, std::chrono::seconds(5), [fence] { return s_finishedFence >= fence; })) {
        std::fprintf(stderr, "[metal] the graphics chip has not finished its work after 5 seconds\n");
    }
}

// ── Command buffers ──────────────────────────────────────────────────────────────────────────────────────────────────

void Prepare() {
    if (s_state.m_queue != nil) {
        return;
    }
    id<MTLDevice> const device = GetDevice();
    s_state.m_queue = [device newCommandQueueWithMaxCommandBufferCount:kFrameCount + 1];
    static const float kMissing[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    s_state.m_missingInputs = [device newBufferWithBytes:kMissing length:sizeof(kMissing)
                                                 options:MTLResourceStorageModeShared];
    void* pHeap = nullptr;
    hostHeap_GetRange(&pHeap, &s_state.m_heapSize);
    s_state.m_pHeap = static_cast<uint8_t*>(pHeap);
    s_state.m_windows.resize((s_state.m_heapSize + kWindowStep - 1) / kWindowStep);
    s_state.m_windowUsedByEncoder.resize(s_state.m_windows.size());
}

id<MTLCommandBuffer> GetCommands() {
    if (s_state.m_commands == nil) {
        Prepare();
        Frame& frame = s_state.m_frames[s_state.m_frame];
        WaitUntilFinished(frame.m_fence);
        for (Frame::Block& block : frame.m_blocks) {
            block.m_used = 0;
        }
        frame.m_fence = s_state.m_fence;
        s_state.m_vertexConstants = 0;
        s_state.m_pixelConstants = 0;
        MTLCommandBufferDescriptor* const descriptor = [MTLCommandBufferDescriptor new];
        descriptor.errorOptions = MTLCommandBufferErrorOptionEncoderExecutionStatus;
        s_state.m_commands = [s_state.m_queue commandBufferWithDescriptor:descriptor];
        ReleaseTextures(GetFinishedFence());
    }
    return s_state.m_commands;
}

void EndEncoder() {
    if (s_state.m_encoder != nil) {
        [s_state.m_encoder endEncoding];
        s_state.m_encoder = nil;
    }
}

/** The position is a sum of the others because a rectangle on the screen is meant. */
void CompleteRectangles() {
    for (const Rectangles& rectangles : s_state.m_rectangles) {
        const uint32_t stride = rectangles.m_stride;
        for (uint32_t i = 0; i < rectangles.m_count / 3; ++i) {
            const uint8_t* const pCorners = rectangles.m_pVertices + static_cast<size_t>(i) * 3 * stride;
            uint8_t* const pFourth = rectangles.m_pVertices + static_cast<size_t>(rectangles.m_count + i) * stride;
            std::memcpy(pFourth, pCorners + stride, stride);
            for (const D3DVERTEXELEMENT9& element : rectangles.m_elements) {
                const uint32_t partCount = element.m_type == 0x2C83A4   ? 1
                                           : element.m_type == 0x2C23A5 ? 2
                                           : element.m_type == 0x2A23B9 ? 3
                                           : element.m_type == 0x1A23A6 ? 4 : 0;
                for (uint32_t part = 0; part < partCount; ++part) {
                    float corners[3];
                    for (uint32_t corner = 0; corner < 3; ++corner) {
                        std::memcpy(&corners[corner], pCorners + corner * stride + element.m_offset + part * 4, 4);
                    }
                    const float fourth = corners[1] + corners[2] - corners[0];
                    std::memcpy(pFourth + element.m_offset + part * 4, &fourth, 4);
                }
            }
        }
    }
    s_state.m_rectangles.clear();
}

/** Sends the commands to the graphics chip; the next ones get a new fence. */
void Commit() {
    if (s_state.m_commands == nil) {
        return;
    }
    EndEncoder();
    CompleteRectangles();
    const uint32_t fence = s_state.m_fence;
    [s_state.m_commands addCompletedHandler:^(id<MTLCommandBuffer> commands) {
        if (commands.status == MTLCommandBufferStatusError) {
            std::fprintf(stderr, "[metal] commands %u: %s\n", fence, commands.error.localizedDescription.UTF8String);
        }
        std::lock_guard<std::mutex> lock(s_fenceMutex);
        s_finishedFence = std::max(s_finishedFence, fence);
        s_fenceReached.notify_all();
    }];
    [s_state.m_commands commit];
    s_state.m_commands = nil;
    ++s_state.m_fence;
    s_state.m_frame = (s_state.m_frame + 1) % kFrameCount;
}

Upload TakeUpload(size_t size, size_t alignment = 256) {
    GetCommands();
    Frame& frame = s_state.m_frames[s_state.m_frame];
    for (Frame::Block& block : frame.m_blocks) {
        const size_t offset = (block.m_used + alignment - 1) / alignment * alignment;
        if (offset + size <= block.m_buffer.length) {
            block.m_used = offset + size;
            return {block.m_buffer, offset, static_cast<uint8_t*>(block.m_buffer.contents) + offset};
        }
    }
    id<MTLBuffer> const buffer = [GetDevice() newBufferWithLength:std::max(size, kUploadBlock)
                                                          options:MTLResourceStorageModeShared |
                                                                  MTLResourceCPUCacheModeWriteCombined |
                                                                  MTLResourceHazardTrackingModeUntracked];
    frame.m_blocks.push_back({buffer, size});
    if (s_state.m_encoder != nil) {
        [s_state.m_encoder useResource:buffer usage:MTLResourceUsageRead
                                stages:MTLRenderStageVertex | MTLRenderStageFragment];
    }
    return {buffer, 0, buffer.contents};
}

/**
 * The part of a Metal buffer that is this memory of the game. The heap is given to Metal in overlapping windows, because a
 * buffer keeps all its memory in use while the graphics chip works.
 */
bool FindInHeap(uint32_t address, id<MTLBuffer> __strong& buffer, size_t& offset) {
    const uint8_t* const pMemory = HostPointerTo<const uint8_t>(address);
    if (pMemory < s_state.m_pHeap || pMemory >= s_state.m_pHeap + s_state.m_heapSize) {
        return false;
    }
    const size_t place = static_cast<size_t>(pMemory - s_state.m_pHeap);
    const size_t index = place / kWindowStep;
    id<MTLBuffer> __strong& window = s_state.m_windows[index];
    if (window == nil) {
        const size_t start = index * kWindowStep;
        window = [GetDevice() newBufferWithBytesNoCopy:s_state.m_pHeap + start
                                                length:std::min(kWindowSize, s_state.m_heapSize - start)
                                               options:MTLResourceStorageModeShared | MTLResourceHazardTrackingModeUntracked
                                           deallocator:nil];
        if (window == nil) {
            std::fprintf(stderr, "[metal] the heap cannot be given to the graphics chip\n");
            return false;
        }
    }
    if (s_state.m_encoder != nil && s_state.m_windowUsedByEncoder[index] != s_state.m_encoderNumber) {
        s_state.m_windowUsedByEncoder[index] = s_state.m_encoderNumber;
        [s_state.m_encoder useResource:window usage:MTLResourceUsageRead stages:MTLRenderStageVertex];
    }
    buffer = window;
    offset = place - index * kWindowStep;
    return true;
}

// ── Targets ──────────────────────────────────────────────────────────────────────────────────────────────────────────

MTLPixelFormat GetTargetFormat(uint32_t dataFormat) {
    switch (dataFormat) {
    case 0x04:                                                    // 5, 6, 5 bits
    case 0x06: return MTLPixelFormatRGBA8Unorm;
    case 0x07: case 0x36: case 0x3F:                              // 10 bits, integer or floating point
    case 0x1D: case 0x20: return MTLPixelFormatRGBA16Float;
    case 0x0D: case 0x1F: return MTLPixelFormatRG16Float;         // the first one has numbers from -32 to 32
    case 0x1E: return MTLPixelFormatR16Float;
    case 0x24: return MTLPixelFormatR32Float;
    case 0x26: return MTLPixelFormatRGBA32Float;
    default:
        std::fprintf(stderr, "[metal] targets of the format 0x%02X are not known\n", dataFormat);
        return MTLPixelFormatRGBA8Unorm;
    }
}

Target* GetTarget(D3DResource* pSurface, bool isDepthStencil) {
    if (pSurface == nullptr) {
        return nullptr;
    }
    host::Size size = host::GetSize(*pSurface);
    if (s_state.m_tiledWidth != 0) {
        size.m_width = s_state.m_tiledWidth;
        size.m_height = s_state.m_tiledHeight;
    }
    const uint32_t dataFormat = host::Field(pSurface->m_address, 0, 6);
    const uint32_t multiSample = pSurface->m_surfaceInfo >> 16 & 3;
    const TargetKey key(pSurface->m_base & 0xFFF, dataFormat, size.m_width, size.m_height, multiSample);
    const auto found = s_state.m_targets.find(key);
    if (found != s_state.m_targets.end()) {
        return &found->second;
    }
    MTLTextureDescriptor* const descriptor = [MTLTextureDescriptor new];
    descriptor.textureType = multiSample != 0 ? MTLTextureType2DMultisample : MTLTextureType2D;
    descriptor.sampleCount = 1u << multiSample;
    descriptor.pixelFormat = isDepthStencil ? MTLPixelFormatDepth32Float_Stencil8 : GetTargetFormat(dataFormat);
    descriptor.width = size.m_width;
    descriptor.height = size.m_height;
    descriptor.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
    descriptor.storageMode = MTLStorageModePrivate;
    Target& target = s_state.m_targets[key];
    target = {};
    target.m_texture = [GetDevice() newTextureWithDescriptor:descriptor];
    target.m_hasPendingClear = true;
    target.m_clearDepth = 1.0f;
    return &target;
}

/** Begins a pass with these targets if there is none. */
id<MTLRenderCommandEncoder> GetEncoder(const Attachments& attachments) {
    if (s_state.m_encoder != nil && s_state.m_attachments == attachments) {
        return s_state.m_encoder;
    }
    EndEncoder();
    MTLRenderPassDescriptor* const pass = [MTLRenderPassDescriptor renderPassDescriptor];
    s_state.m_formats = {};
    s_state.m_formats.m_sampleCount = 1;
    NSUInteger width = 0x4000;
    NSUInteger height = 0x4000;
    bool hasTarget = false;
    const auto add = [&](const Target& target) {
        width = std::min(width, target.m_texture.width);
        height = std::min(height, target.m_texture.height);
        s_state.m_formats.m_sampleCount = target.m_texture.sampleCount;
        hasTarget = true;
    };
    for (int i = 0; i < 4; ++i) {
        Target* const pTarget = attachments.m_pColors[i];
        if (pTarget == nullptr) {
            continue;
        }
        add(*pTarget);
        s_state.m_formats.m_colors[i] = pTarget->m_texture.pixelFormat;
        MTLRenderPassColorAttachmentDescriptor* const color = pass.colorAttachments[i];
        color.texture = pTarget->m_texture;
        color.loadAction = pTarget->m_hasPendingClear ? MTLLoadActionClear : MTLLoadActionLoad;
        color.storeAction = MTLStoreActionStore;
        color.clearColor = MTLClearColorMake(pTarget->m_clearColor[0], pTarget->m_clearColor[1],
                                             pTarget->m_clearColor[2], pTarget->m_clearColor[3]);
        pTarget->m_hasPendingClear = false;
    }
    if (Target* const pTarget = attachments.m_pDepthStencil) {
        add(*pTarget);
        s_state.m_formats.m_depthStencil = pTarget->m_texture.pixelFormat;
        const MTLLoadAction load = pTarget->m_hasPendingClear ? MTLLoadActionClear : MTLLoadActionLoad;
        pass.depthAttachment.texture = pTarget->m_texture;
        pass.depthAttachment.loadAction = load;
        pass.depthAttachment.storeAction = MTLStoreActionStore;
        pass.depthAttachment.clearDepth = pTarget->m_clearDepth;
        pass.stencilAttachment.texture = pTarget->m_texture;
        pass.stencilAttachment.loadAction = load;
        pass.stencilAttachment.storeAction = MTLStoreActionStore;
        pass.stencilAttachment.clearStencil = pTarget->m_clearStencil;
        pTarget->m_hasPendingClear = false;
    }
    if (!hasTarget) {
        return nil;
    }
    pass.renderTargetWidth = width;
    pass.renderTargetHeight = height;
    s_state.m_width = width;
    s_state.m_height = height;
    s_state.m_attachments = attachments;
    s_state.m_encoder = [GetCommands() renderCommandEncoderWithDescriptor:pass];
    ++s_state.m_encoderNumber;
    for (uint32_t heap = 0; heap < kHeapCount; ++heap) {
        id<MTLBuffer> const buffer = GetHeapBuffer(static_cast<Heap>(heap));
        [s_state.m_encoder setVertexBuffer:buffer offset:0 atIndex:heap];
        [s_state.m_encoder setFragmentBuffer:buffer offset:0 atIndex:heap];
        if (heap < kHeapSampler) {
            [s_state.m_encoder useResource:GetEmptyTexture(static_cast<Heap>(heap)).m_view usage:MTLResourceUsageRead
                                    stages:MTLRenderStageVertex | MTLRenderStageFragment];
        }
    }
    [s_state.m_encoder setVertexBuffer:s_state.m_missingInputs offset:0 atIndex:kMissingInputsBuffer];
    for (const Frame::Block& block : s_state.m_frames[s_state.m_frame].m_blocks) {
        [s_state.m_encoder useResource:block.m_buffer usage:MTLResourceUsageRead
                                stages:MTLRenderStageVertex | MTLRenderStageFragment];
    }
    return s_state.m_encoder;
}

Attachments GetAttachments(const hostDrawState& state) {
    Attachments attachments{};
    for (int i = 0; i < 4; ++i) {
        attachments.m_pColors[i] = GetTarget(state.m_ppRenderTargets[i], false);
    }
    attachments.m_pDepthStencil = GetTarget(state.m_pDepthStencil, true);
    return attachments;
}

// ── A log of the commands, for checks ────────────────────────────────────────────────────────────────────────────────

/** Whether the number is in a list like "2,60,300". */
bool IsInList(const char* pList, uint32_t number) {
    return pList != nullptr && (',' + std::string(pList) + ',').find(',' + std::to_string(number) + ',') != std::string::npos;
}

/** TT_TRACE has the numbers of the pictures whose commands are written to the log. */
bool IsTraced() {
    static const char* const s_pNumbers = std::getenv("TT_TRACE");
    return s_pNumbers != nullptr && IsInList(s_pNumbers, s_state.m_pictureCount + 1);
}

/** The game writes the vertices after the call, so they are shown with the next command. */
struct TracedVertices {
    const uint8_t* m_pVertices = nullptr;
    uint32_t       m_count = 0, m_stride = 0;
};
TracedVertices& GetTracedVertices() {
    static TracedVertices s_vertices;
    return s_vertices;
}

void TraceVertices() {
    TracedVertices& vertices = GetTracedVertices();
    for (uint32_t i = 0; i < std::min(vertices.m_count, 4u); ++i) {
        std::string line;
        for (uint32_t k = 0; k + 4 <= std::min(vertices.m_stride, 48u); k += 4) {
            float value;
            std::memcpy(&value, vertices.m_pVertices + i * vertices.m_stride + k, 4);
            char text[32];
            std::snprintf(text, sizeof(text), " %g", static_cast<double>(value));
            line += text;
        }
        std::fprintf(stderr, "[trace]     vertex %u:%s\n", i, line.c_str());
    }
    vertices = {};
}

void TraceDraw(const hostDrawState& state, NSString* pPipeline, uint32_t vertexStride) {
    const auto get = [&state](uint32_t renderState) { return state.m_pRenderStates[renderState / 4]; };
    TraceVertices();
    std::fprintf(stderr, "[trace] draw %u: %s, stride %u, target %lu x %lu, viewport %u %u %u %u (used: %u), color mask %x, "
                 "blend %u (%u %u), alpha test %u (%u, %u), depth %u (%u), cull %u\n", s_state.m_drawCount,
                 pPipeline != nil ? pPipeline.UTF8String : "no pipeline", vertexStride, s_state.m_width, s_state.m_height,
                 state.m_viewport.m_x, state.m_viewport.m_y, state.m_viewport.m_width, state.m_viewport.m_height,
                 get(D3DRS_VIEWPORTENABLE), get(D3DRS_COLORWRITEENABLE), get(D3DRS_ALPHABLENDENABLE), get(D3DRS_SRCBLEND),
                 get(D3DRS_DESTBLEND), get(D3DRS_ALPHATESTENABLE), get(D3DRS_ALPHAFUNC), get(D3DRS_ALPHAREF),
                 get(D3DRS_ZENABLE), get(D3DRS_ZFUNC), get(D3DRS_CULLMODE));
    for (uint32_t slot = 0; slot < kSamplerSlots; ++slot) {
        if (state.m_ppTextures[slot] != nullptr) {
            const Texture* const pTexture = GetTexture(state.m_ppTextures[slot]);
            std::fprintf(stderr, "[trace]     texture %u: %lu x %lu\n", slot, pTexture != nullptr ? pTexture->m_view.width : 0,
                         pTexture != nullptr ? pTexture->m_view.height : 0);
        }
    }
    const auto show = [](const char* pKind, const float (*pConstants)[4], int first, int count) {
        for (int i = first; i < first + count; ++i) {
            const float* const c = pConstants[i];
            std::fprintf(stderr, "[trace]     %s constant %d: %g %g %g %g\n", pKind, i, static_cast<double>(c[0]),
                         static_cast<double>(c[1]), static_cast<double>(c[2]), static_cast<double>(c[3]));
        }
    };
    show("vertex", state.m_pVertexConstants, 0, 20);    // the five matrices of every effect
    show("pixel", state.m_pPixelConstants, 110, 1);     // the ambient light in rage_im
}

// ── Drawing ──────────────────────────────────────────────────────────────────────────────────────────────────────────

/** Puts pixels and the two conventions for the centre of a pixel right. */
void SetPosition(const hostDrawState& state, SharedConstants& constants, id<MTLRenderCommandEncoder> encoder) {
    const auto get = [&state](uint32_t renderState) { return state.m_pRenderStates[renderState / 4]; };
    const float targetWidth = static_cast<float>(s_state.m_width);
    const float targetHeight = static_cast<float>(s_state.m_height);
    D3DVIEWPORT9 area = state.m_viewport;
    const bool hasViewport = get(D3DRS_VIEWPORTENABLE) != 0;
    area.m_x = std::min(area.m_x, static_cast<uint32_t>(s_state.m_width));
    area.m_y = std::min(area.m_y, static_cast<uint32_t>(s_state.m_height));
    area.m_width = std::min(area.m_width, static_cast<uint32_t>(s_state.m_width) - area.m_x);
    area.m_height = std::min(area.m_height, static_cast<uint32_t>(s_state.m_height) - area.m_y);
    // Without D3DRS_HALFPIXELOFFSET a pixel has its centre at a whole number; in Metal it is half a pixel further.
    const float half = get(D3DRS_HALFPIXELOFFSET) == 0 ? 1.0f : 0.0f;
    if (hasViewport) {
        const float width = static_cast<float>(std::max(area.m_width, 1u));
        const float height = static_cast<float>(std::max(area.m_height, 1u));
        constants.m_positionScale[0] = 1.0f;
        constants.m_positionScale[1] = 1.0f;
        constants.m_positionOffset[0] = half / width;
        constants.m_positionOffset[1] = -half / height;
        [encoder setViewport:{static_cast<double>(area.m_x), static_cast<double>(area.m_y), width, height,
                              area.m_minZ, area.m_maxZ}];
    } else {
        constants.m_positionScale[0] = 2.0f / targetWidth;
        constants.m_positionScale[1] = -2.0f / targetHeight;
        constants.m_positionOffset[0] = -1.0f + half / targetWidth;
        constants.m_positionOffset[1] = 1.0f - half / targetHeight;
        [encoder setViewport:{0.0, 0.0, targetWidth, targetHeight, 0.0, 1.0}];
    }
    const MTLScissorRect scissor = hasViewport && area.m_width != 0 && area.m_height != 0
        ? MTLScissorRect{area.m_x, area.m_y, area.m_width, area.m_height}
        : MTLScissorRect{0, 0, s_state.m_width, s_state.m_height};
    [encoder setScissorRect:scissor];
}

/** Also tells Metal that the pass reads them. */
void SetTextures(const hostDrawState& state, SharedConstants& constants, id<MTLRenderCommandEncoder> encoder) {
    for (uint32_t slot = 0; slot < kSamplerSlots; ++slot) {
        D3DResource* const pResource = state.m_ppTextures[slot];
        if (pResource == nullptr) {
            continue;
        }
        Texture* const pTexture = GetTexture(pResource);
        if (pTexture == nullptr) {
            continue;
        }
        constants.m_textures[pTexture->m_heap][slot] = pTexture->m_index;
        constants.m_samplers[slot] = GetSampler(state.m_pSamplerStates[slot]);
        if (pTexture->m_usedByEncoder != s_state.m_encoderNumber) {
            pTexture->m_usedByEncoder = s_state.m_encoderNumber;
            [encoder useResource:pTexture->m_view usage:MTLResourceUsageRead
                          stages:MTLRenderStageVertex | MTLRenderStageFragment];
        }
    }
}

void SetStreams(const hostDrawState& state, const Upload* pVertices, uint32_t vertexStride, SharedConstants& constants,
                id<MTLRenderCommandEncoder> encoder) {
    for (uint32_t i = 0; i < 14; ++i) {
        id<MTLBuffer> buffer = nil;
        size_t offset = 0;
        uint32_t stride = state.m_streams[i].m_stride;
        if (i == 0 && pVertices != nullptr) {
            buffer = pVertices->m_buffer;
            offset = pVertices->m_offset;
            stride = vertexStride;
        } else if (state.m_streams[i].m_address == 0 || stride == 0 ||
                   !FindInHeap(state.m_streams[i].m_address, buffer, offset)) {
            continue;
        }
        [encoder setVertexBuffer:buffer offset:offset atIndex:kFirstStreamBuffer + i];
        for (uint32_t element = 0; element < state.m_vertexElementCount; ++element) {
            const D3DVERTEXELEMENT9& input = state.m_pVertexElements[element];
            if (input.m_usage == 0 && input.m_stream == i && input.m_usageIndex < 8) {
                constants.m_indexedVertices[input.m_usageIndex] = {buffer.gpuAddress + offset, stride, input.m_offset};
            }
        }
    }
}

/** Everything but the drawing call. Null if nothing can be drawn. */
id<MTLRenderCommandEncoder> PrepareToDraw(const hostDrawState& state, const Upload* pVertices, uint32_t vertexStride) {
    const auto get = [&state](uint32_t renderState) { return state.m_pRenderStates[renderState / 4]; };
    ++s_state.m_drawCount;
    id<MTLRenderCommandEncoder> const encoder = GetEncoder(GetAttachments(state));
    if (encoder == nil) {
        ++s_state.m_skippedCount;
        return nil;
    }
    const Pipeline& pipeline = GetPipeline(state, s_state.m_formats, vertexStride);
    if (pipeline.m_state == nil) {
        ++s_state.m_skippedCount;
        return nil;
    }
    if (IsTraced()) {
        TraceDraw(state, pipeline.m_state.label, vertexStride);
    }
    [encoder setRenderPipelineState:pipeline.m_state];
    [encoder setDepthStencilState:GetDepthStencilState(s_state.m_attachments.m_pDepthStencil != nullptr
                                                           ? state.m_pRenderStates : nullptr)];
    [encoder setStencilReferenceValue:get(D3DRS_STENCILREF) & 0xFF];
    const uint32_t cullMode = get(D3DRS_CULLMODE);    // bit 0 the front, 1 the back, 2 clockwise is the front
    [encoder setFrontFacingWinding:(cullMode & 4) != 0 ? MTLWindingClockwise : MTLWindingCounterClockwise];
    [encoder setCullMode:(cullMode & 2) != 0 ? MTLCullModeBack : (cullMode & 1) != 0 ? MTLCullModeFront : MTLCullModeNone];
    const uint32_t kLines = 0x25;
    [encoder setTriangleFillMode:get(D3DRS_FILLMODE) == kLines ? MTLTriangleFillModeLines : MTLTriangleFillModeFill];

    const Upload shared = TakeUpload(sizeof(SharedConstants));
    SharedConstants constants{};
    constants.m_booleans = state.m_booleans;
    constants.m_integerInputs = pipeline.m_integerInputs;
    constants.m_alphaThreshold = static_cast<float>(get(D3DRS_ALPHAREF) & 0xFF) / 255.0f;
    if (const uint32_t planes = get(D3DRS_CLIPPLANEENABLE) & 0x3F) {
        constants.m_isClipPlaneEnabled = 1;    // the shaders know one plane, and the game never uses more
        std::memcpy(constants.m_clipPlane, state.m_pClipPlanes[__builtin_ctz(planes)], sizeof(constants.m_clipPlane));
    }
    SetPosition(state, constants, encoder);
    SetTextures(state, constants, encoder);
    SetStreams(state, pVertices, vertexStride, constants, encoder);
    std::memcpy(shared.m_pMemory, &constants, sizeof(constants));

    const size_t kConstantsSize = 256 * sizeof(float[4]);
    if (s_state.m_vertexConstants == 0 || state.m_hasNewVertexConstants) {
        const Upload upload = TakeUpload(kConstantsSize);
        std::memcpy(upload.m_pMemory, state.m_pVertexConstants, kConstantsSize);
        s_state.m_vertexConstants = upload.GetAddress();
    }
    if (s_state.m_pixelConstants == 0 || state.m_hasNewPixelConstants) {
        const Upload upload = TakeUpload(kConstantsSize);
        std::memcpy(upload.m_pMemory, state.m_pPixelConstants, kConstantsSize);
        s_state.m_pixelConstants = upload.GetAddress();
    }
    const Addresses addresses = {s_state.m_vertexConstants, s_state.m_pixelConstants, shared.GetAddress()};
    [encoder setVertexBytes:&addresses length:sizeof(addresses) atIndex:kAddressesBuffer];
    [encoder setFragmentBytes:&addresses length:sizeof(addresses) atIndex:kAddressesBuffer];
    return encoder;
}

/** The primitive types of the console. */
enum Primitive : uint32_t {
    kPoints = 1, kLines = 2, kLineStrip = 3, kTriangles = 4, kTriangleFan = 5, kTriangleStrip = 6, kRectangles = 8,
    kQuads = 13
};

/** False if Metal does not have it; see MakeTriangles. */
bool GetPrimitiveType(uint32_t primitive, MTLPrimitiveType& type) {
    switch (primitive) {
    case kPoints:        type = MTLPrimitiveTypePoint; return true;
    case kLines:         type = MTLPrimitiveTypeLine; return true;
    case kLineStrip:     type = MTLPrimitiveTypeLineStrip; return true;
    case kTriangleStrip: type = MTLPrimitiveTypeTriangleStrip; return true;
    case kTriangles:     type = MTLPrimitiveTypeTriangle; return true;
    default:             type = MTLPrimitiveTypeTriangle; return false;
    }
}

/** Indices of triangles for a fan, for quads, or for rectangles with their fourth corners behind the others. */
template <typename GetIndex>
uint32_t MakeTriangles(uint32_t primitive, uint32_t count, GetIndex getIndex, Upload& indices) {
    std::vector<uint32_t> triangles;
    const auto add = [&triangles](uint32_t a, uint32_t b, uint32_t c) { triangles.insert(triangles.end(), {a, b, c}); };
    switch (primitive) {
    case kTriangleFan:
        for (uint32_t i = 2; i < count; ++i) {
            add(getIndex(0), getIndex(i - 1), getIndex(i));
        }
        break;
    case kQuads:
        for (uint32_t i = 0; i + 3 < count; i += 4) {
            add(getIndex(i), getIndex(i + 1), getIndex(i + 2));
            add(getIndex(i), getIndex(i + 2), getIndex(i + 3));
        }
        break;
    case kRectangles:
        for (uint32_t i = 0; i < count / 3; ++i) {
            add(i * 3, i * 3 + 1, i * 3 + 2);
            add(i * 3 + 2, i * 3 + 1, count + i);
        }
        break;
    default:
        std::fprintf(stderr, "[metal] primitives of the type %u are not known\n", primitive);
        break;
    }
    if (!triangles.empty()) {
        indices = TakeUpload(triangles.size() * sizeof(uint32_t));
        std::memcpy(indices.m_pMemory, triangles.data(), triangles.size() * sizeof(uint32_t));
    }
    return static_cast<uint32_t>(triangles.size());
}

// ── Copies and clears ────────────────────────────────────────────────────────────────────────────────────────────────

void SetArea(id<MTLRenderCommandEncoder> encoder, const hostRect& rect) {
    [encoder setViewport:{static_cast<double>(rect.m_left), static_cast<double>(rect.m_top),
                          static_cast<double>(rect.m_right - rect.m_left),
                          static_cast<double>(rect.m_bottom - rect.m_top), 0.0, 1.0}];
    [encoder setScissorRect:{static_cast<NSUInteger>(rect.m_left), static_cast<NSUInteger>(rect.m_top),
                             static_cast<NSUInteger>(rect.m_right - rect.m_left),
                             static_cast<NSUInteger>(rect.m_bottom - rect.m_top)}];
}

void Cover(id<MTLRenderCommandEncoder> encoder, float depth) {
    [encoder setCullMode:MTLCullModeNone];
    [encoder setTriangleFillMode:MTLTriangleFillModeFill];
    [encoder setVertexBytes:&depth length:sizeof(depth) atIndex:0];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
}

/** A clear that is not the whole target, or not all of its parts: a triangle. */
void ClearByDrawing(const Attachments& attachments, const hostRect& rect, uint32_t colorMask, bool clearsDepth,
                    bool clearsStencil, const float* pColor, float depth, uint32_t stencil) {
    id<MTLRenderCommandEncoder> const encoder = GetEncoder(attachments);
    if (encoder == nil) {
        return;
    }
    const bool hasColor = attachments.m_pColors[0] != nullptr;
    id<MTLRenderPipelineState> const pipeline =
        GetHostPipeline(hasColor ? @"hostFill" : nil, s_state.m_formats, colorMask);
    if (pipeline == nil) {
        return;
    }
    uint32_t states[97] = {};
    states[D3DRS_ZENABLE / 4] = clearsDepth ? 1 : 0;
    states[D3DRS_ZFUNC / 4] = 7;
    states[D3DRS_ZWRITEENABLE / 4] = 1;
    states[D3DRS_STENCILENABLE / 4] = clearsStencil ? 1 : 0;
    states[D3DRS_STENCILFUNC / 4] = 7;
    states[D3DRS_STENCILPASS / 4] = 2;
    states[0x88 / 4] = 0xFF;
    states[0x8C / 4] = 0xFF;
    [encoder setRenderPipelineState:pipeline];
    [encoder setDepthStencilState:GetDepthStencilState(attachments.m_pDepthStencil != nullptr ? states : nullptr)];
    [encoder setStencilReferenceValue:stencil & 0xFF];
    SetArea(encoder, rect);
    [encoder setFragmentBytes:pColor length:sizeof(float[4]) atIndex:0];
    Cover(encoder, depth);
    // The texture heaps have to be back in their place for the next drawing call.
    [encoder setVertexBuffer:GetHeapBuffer(kHeap2D) offset:0 atIndex:0];
    [encoder setFragmentBuffer:GetHeapBuffer(kHeap2D) offset:0 atIndex:0];
}

/** Carries out a clear that no pass has done yet. */
void FinishClear(Target* pTarget, bool isDepthStencil) {
    if (!pTarget->m_hasPendingClear) {
        return;
    }
    Attachments attachments{};
    (isDepthStencil ? attachments.m_pDepthStencil : attachments.m_pColors[0]) = pTarget;
    GetEncoder(attachments);
    EndEncoder();
}

/** For checks: writes the pictures with the numbers in TT_PICTURES ("60,300") to the folder TT_PICTURE_PATH. */
void SavePicture(id<MTLTexture> picture, uint32_t number) {
    static const char* const s_pNumbers = std::getenv("TT_PICTURES");
    static const char* const s_pFolder = std::getenv("TT_PICTURE_PATH");
    if (s_pFolder == nullptr || !IsInList(s_pNumbers, number)) {
        return;
    }
    const uint32_t width = static_cast<uint32_t>(picture.width);
    const uint32_t height = static_cast<uint32_t>(picture.height);
    id<MTLBuffer> const buffer = [GetDevice() newBufferWithLength:static_cast<NSUInteger>(width) * height * 4
                                                          options:MTLResourceStorageModeShared];
    id<MTLBlitCommandEncoder> const encoder = [GetCommands() blitCommandEncoder];
    [encoder copyFromTexture:picture sourceSlice:0 sourceLevel:0 sourceOrigin:{0, 0, 0} sourceSize:{width, height, 1}
                    toBuffer:buffer destinationOffset:0 destinationBytesPerRow:width * 4
      destinationBytesPerImage:0];
    [encoder endEncoding];
    const std::string path = std::string(s_pFolder) + "/picture" + std::to_string(number) + ".bmp";
    [GetCommands() addCompletedHandler:^(id<MTLCommandBuffer>) {
        std::FILE* const pFile = std::fopen(path.c_str(), "wb");
        if (pFile == nullptr) {
            return;
        }
        // A bitmap with 32 bits for a pixel, first row on top
        const uint32_t size = width * height * 4;
        const int32_t rows = -static_cast<int32_t>(height);
        const uint8_t mark[2] = {'B', 'M'};
        const uint32_t header[3] = {54 + size, 0, 54};
        const uint32_t info[3] = {40, width, static_cast<uint32_t>(rows)};
        const uint16_t planes[2] = {1, 32};
        const uint32_t rest[6] = {0, size, 2835, 2835, 0, 0};
        std::fwrite(mark, 1, sizeof(mark), pFile);
        std::fwrite(header, 1, sizeof(header), pFile);
        std::fwrite(info, 1, sizeof(info), pFile);
        std::fwrite(planes, 1, sizeof(planes), pFile);
        std::fwrite(rest, 1, sizeof(rest), pFile);
        std::fwrite(buffer.contents, 1, size, pFile);    // the front buffer has blue in the first byte
        std::fclose(pFile);
    }];
}

}  // namespace

id<MTLDevice> GetDevice() {
    static id<MTLDevice> const s_device = MTLCreateSystemDefaultDevice();
    return s_device;
}

void SetLayer(CAMetalLayer* pLayer) {
    std::lock_guard<std::recursive_mutex> lock(s_state.m_mutex);
    s_state.m_layer = pLayer;
}

}  // namespace metal

using namespace metal;

// ── The interface ────────────────────────────────────────────────────────────────────────────────────────────────────

uint32_t hostRenderer_AddShader(const void* pContainer, size_t size) {
    std::lock_guard<std::recursive_mutex> lock(s_state.m_mutex);
    return AddShader(pContainer, size);
}

void hostRenderer_DrawIndexed(const hostDrawState& state, uint32_t primitiveType, int32_t baseVertex,
                              uint32_t firstIndex, uint32_t indexCount) {
    std::lock_guard<std::recursive_mutex> lock(s_state.m_mutex);
    @autoreleasepool {
        if (state.m_indexAddress == 0 || indexCount == 0) {
            return;
        }
        id<MTLRenderCommandEncoder> const encoder = PrepareToDraw(state, nullptr, 0);
        if (encoder == nil) {
            return;
        }
        const uint32_t indexSize = state.m_hasLongIndices ? 4 : 2;
        const uint32_t address = state.m_indexAddress + firstIndex * indexSize;
        MTLPrimitiveType type;
        MTLIndexType indexType = state.m_hasLongIndices ? MTLIndexTypeUInt32 : MTLIndexTypeUInt16;
        id<MTLBuffer> buffer = nil;
        size_t offset = 0;
        uint32_t count = indexCount;
        if (GetPrimitiveType(primitiveType, type)) {
            if (!FindInHeap(address, buffer, offset)) {
                return;
            }
        } else {
            Upload indices{};
            count = MakeTriangles(primitiveType, indexCount, [address, indexSize](uint32_t i) {
                return indexSize == 4 ? HostPointerTo<const uint32_t>(address)[i]
                                      : HostPointerTo<const uint16_t>(address)[i];
            }, indices);
            if (count == 0) {
                return;
            }
            buffer = indices.m_buffer;
            offset = indices.m_offset;
            indexType = MTLIndexTypeUInt32;
        }
        [encoder drawIndexedPrimitives:type indexCount:count indexType:indexType indexBuffer:buffer
                     indexBufferOffset:offset instanceCount:1 baseVertex:baseVertex baseInstance:0];
    }
}

void* hostRenderer_DrawVertices(const hostDrawState& state, uint32_t primitiveType, uint32_t count, uint32_t stride) {
    std::lock_guard<std::recursive_mutex> lock(s_state.m_mutex);
    @autoreleasepool {
        const uint32_t cornerCount = primitiveType == kRectangles ? count / 3 : 0;
        const Upload vertices = TakeUpload(static_cast<size_t>(count + cornerCount) * stride + 1);
        id<MTLRenderCommandEncoder> const encoder = PrepareToDraw(state, &vertices, stride);
        if (encoder == nil || count == 0) {
            return vertices.m_pMemory;
        }
        if (IsTraced()) {
            GetTracedVertices() = {static_cast<const uint8_t*>(vertices.m_pMemory), count, stride};
        }
        if (cornerCount != 0) {
            s_state.m_rectangles.push_back({static_cast<uint8_t*>(vertices.m_pMemory), count, stride,
                                            {state.m_pVertexElements,
                                             state.m_pVertexElements + state.m_vertexElementCount}});
        }
        MTLPrimitiveType type;
        if (GetPrimitiveType(primitiveType, type)) {
            [encoder drawPrimitives:type vertexStart:0 vertexCount:count];
        } else {
            Upload indices{};
            const uint32_t indexCount = MakeTriangles(primitiveType, count, [](uint32_t i) { return i; }, indices);
            if (indexCount != 0) {
                [encoder drawIndexedPrimitives:type indexCount:indexCount indexType:MTLIndexTypeUInt32
                                   indexBuffer:indices.m_buffer indexBufferOffset:indices.m_offset];
            }
        }
        return vertices.m_pMemory;
    }
}

void hostRenderer_Clear(const hostDrawState& state, const hostRect& rect, uint32_t colorMask, bool clearsDepth,
                        bool clearsStencil, const float* pColor, float depth, uint32_t stencil) {
    std::lock_guard<std::recursive_mutex> lock(s_state.m_mutex);
    @autoreleasepool {
        const Attachments attachments = GetAttachments(state);
        if (IsTraced()) {
            TraceVertices();
            std::fprintf(stderr, "[trace] clear %d %d %d %d, color mask %x, color %g %g %g %g, depth %d\n", rect.m_left, rect.m_top,
                         rect.m_right, rect.m_bottom, colorMask, static_cast<double>(pColor[0]), static_cast<double>(pColor[1]),
                         static_cast<double>(pColor[2]), static_cast<double>(pColor[3]), clearsDepth);
        }
        Attachments drawn{};
        hostRect drawnRect = rect;
        const auto covers = [&rect](const Target& target) {
            return rect.m_left <= 0 && rect.m_top <= 0 && rect.m_right >= static_cast<int32_t>(target.m_texture.width) &&
                   rect.m_bottom >= static_cast<int32_t>(target.m_texture.height);
        };
        const auto limit = [&drawnRect](const Target& target) {
            drawnRect.m_right = std::min(drawnRect.m_right, static_cast<int32_t>(target.m_texture.width));
            drawnRect.m_bottom = std::min(drawnRect.m_bottom, static_cast<int32_t>(target.m_texture.height));
        };
        bool endsPass = false;
        for (Target* const pTarget : attachments.m_pColors) {
            if (pTarget == nullptr || colorMask == 0) {
                continue;
            }
            if (colorMask == 0xF && covers(*pTarget)) {
                pTarget->m_hasPendingClear = true;
                std::copy_n(pColor, 4, pTarget->m_clearColor);
                endsPass = true;
            } else if (drawn.m_pColors[0] == nullptr) {
                drawn.m_pColors[0] = pTarget;    // the game never clears a part of several targets
                limit(*pTarget);
            }
        }
        if (Target* const pTarget = attachments.m_pDepthStencil; pTarget != nullptr && (clearsDepth || clearsStencil)) {
            if (clearsDepth && clearsStencil && covers(*pTarget)) {
                pTarget->m_hasPendingClear = true;
                pTarget->m_clearDepth = depth;
                pTarget->m_clearStencil = stencil & 0xFF;
                endsPass = true;
            } else {
                drawn.m_pDepthStencil = pTarget;
                limit(*pTarget);
            }
        }
        if (endsPass) {
            EndEncoder();    // the next one begins with the clear
        }
        if (drawn.m_pColors[0] != nullptr || drawn.m_pDepthStencil != nullptr) {
            ClearByDrawing(drawn, drawnRect, drawn.m_pColors[0] != nullptr ? colorMask : 0, clearsDepth, clearsStencil,
                           pColor, depth, stencil);
        }
    }
}

void hostRenderer_Resolve(const hostDrawState& state, uint32_t source, const hostRect* pRect, D3DResource* pResource,
                          int32_t destinationX, int32_t destinationY, uint32_t level, uint32_t face) {
    std::lock_guard<std::recursive_mutex> lock(s_state.m_mutex);
    @autoreleasepool {
        const bool isDepth = source == 4;
        Target* const pTarget = isDepth ? GetTarget(state.m_pDepthStencil, true)
                                        : source < 4 ? GetTarget(state.m_ppRenderTargets[source], false) : nullptr;
        Texture* const pTexture = GetTargetTexture(pResource);
        if (pTarget == nullptr || pTexture == nullptr) {
            return;
        }
        if (IsTraced()) {
            TraceVertices();
            std::fprintf(stderr, "[trace] resolve %u: %lu x %lu to %lu x %lu\n", source, pTarget->m_texture.width,
                         pTarget->m_texture.height, pTexture->m_storage.width, pTexture->m_storage.height);
        }
        FinishClear(pTarget, isDepth);
        EndEncoder();

        id<MTLTexture> const from = pTarget->m_texture;
        id<MTLTexture> const to = pTexture->m_storage;
        const int32_t width = static_cast<int32_t>(std::max<NSUInteger>(to.width >> level, 1));
        const int32_t height = static_cast<int32_t>(std::max<NSUInteger>(to.height >> level, 1));
        hostRect rect = {0, 0, static_cast<int32_t>(from.width), static_cast<int32_t>(from.height)};
        if (pRect != nullptr) {
            rect = {std::max(pRect->m_left, 0), std::max(pRect->m_top, 0), std::min(pRect->m_right, rect.m_right),
                    std::min(pRect->m_bottom, rect.m_bottom)};
        }
        HostCopy copy{};
        copy.m_offsetX = rect.m_left - destinationX;
        copy.m_offsetY = rect.m_top - destinationY;
        std::copy_n(pTexture->m_targetChannels, 4, copy.m_channels);
        const hostRect area = {std::max(destinationX, 0), std::max(destinationY, 0),
                               std::min(destinationX + rect.m_right - rect.m_left, width),
                               std::min(destinationY + rect.m_bottom - rect.m_top, height)};
        if (area.m_right <= area.m_left || area.m_bottom <= area.m_top) {
            return;
        }
        const bool isWhole = area.m_left == 0 && area.m_top == 0 && area.m_right == width && area.m_bottom == height;

        MTLRenderPassDescriptor* const pass = [MTLRenderPassDescriptor renderPassDescriptor];
        pass.colorAttachments[0].texture = to;
        pass.colorAttachments[0].level = level;
        pass.colorAttachments[0].slice = face;
        pass.colorAttachments[0].loadAction = isWhole ? MTLLoadActionDontCare : MTLLoadActionLoad;
        pass.colorAttachments[0].storeAction = MTLStoreActionStore;
        TargetFormats formats{};
        formats.m_colors[0] = to.pixelFormat;
        formats.m_sampleCount = 1;
        const bool hasSamples = from.sampleCount > 1;
        id<MTLRenderPipelineState> const pipeline =
            GetHostPipeline(isDepth ? (hasSamples ? @"hostCopyDepthSamples" : @"hostCopyDepth")
                                    : (hasSamples ? @"hostCopyColorSamples" : @"hostCopyColor"), formats, 0xF);
        if (pipeline == nil) {
            return;
        }
        id<MTLRenderCommandEncoder> const encoder = [GetCommands() renderCommandEncoderWithDescriptor:pass];
        [encoder setRenderPipelineState:pipeline];
        [encoder setFragmentTexture:from atIndex:0];
        [encoder setFragmentBytes:&copy length:sizeof(copy) atIndex:0];
        SetArea(encoder, area);
        Cover(encoder, 0.0f);
        [encoder endEncoding];
    }
}

void hostRenderer_SetTiledSize(uint32_t width, uint32_t height) {
    std::lock_guard<std::recursive_mutex> lock(s_state.m_mutex);
    s_state.m_tiledWidth = width;
    s_state.m_tiledHeight = height;
}

void hostRenderer_Present(D3DResource* pFrontBuffer) {
    std::lock_guard<std::recursive_mutex> lock(s_state.m_mutex);
    @autoreleasepool {
        EndEncoder();
        const uint32_t number = ++s_state.m_pictureCount;
        Texture* const pTexture = pFrontBuffer != nullptr ? GetTargetTexture(pFrontBuffer) : nullptr;
        id<CAMetalDrawable> const drawable =
            pTexture != nullptr && s_state.m_layer != nil ? [s_state.m_layer nextDrawable] : nil;
        if (drawable != nil) {
            MTLRenderPassDescriptor* const pass = [MTLRenderPassDescriptor renderPassDescriptor];
            pass.colorAttachments[0].texture = drawable.texture;
            pass.colorAttachments[0].loadAction = MTLLoadActionClear;
            pass.colorAttachments[0].storeAction = MTLStoreActionStore;
            TargetFormats formats{};
            formats.m_colors[0] = drawable.texture.pixelFormat;
            formats.m_sampleCount = 1;
            if (id<MTLRenderPipelineState> const pipeline = GetHostPipeline(@"hostShow", formats, 0xF)) {
                // As large as possible without a change of the shape
                const double width = static_cast<double>(drawable.texture.width);
                const double height = static_cast<double>(drawable.texture.height);
                const double pictureWidth = static_cast<double>(pTexture->m_view.width);
                const double pictureHeight = static_cast<double>(pTexture->m_view.height);
                const double scale = std::min(width / pictureWidth, height / pictureHeight);
                const int32_t shownWidth = static_cast<int32_t>(std::lround(pictureWidth * scale));
                const int32_t shownHeight = static_cast<int32_t>(std::lround(pictureHeight * scale));
                const int32_t left = (static_cast<int32_t>(width) - shownWidth) / 2;
                const int32_t top = (static_cast<int32_t>(height) - shownHeight) / 2;
                id<MTLRenderCommandEncoder> const encoder = [GetCommands() renderCommandEncoderWithDescriptor:pass];
                [encoder setRenderPipelineState:pipeline];
                [encoder setFragmentTexture:pTexture->m_view atIndex:0];
                SetArea(encoder, {left, top, left + shownWidth, top + shownHeight});
                Cover(encoder, 0.0f);
                [encoder endEncoding];
            }
            [GetCommands() presentDrawable:drawable];
        }
        if (pTexture != nullptr) {
            SavePicture(pTexture->m_storage, number);
        }
        if (number <= 3 || number % 600 == 0 || IsInList(std::getenv("TT_PICTURES"), number)) {
            std::fprintf(stderr, "[metal] picture %u: %u drawing calls, %u of them left out\n", number,
                         s_state.m_drawCount, s_state.m_skippedCount);
        }
        s_state.m_drawCount = 0;
        s_state.m_skippedCount = 0;
        Commit();
    }
}

uint32_t hostRenderer_GetPictureNumber() {
    return s_state.m_pictureCount;
}

void hostRenderer_ForgetTexture(const D3DResource* pTexture) {
    std::lock_guard<std::recursive_mutex> lock(s_state.m_mutex);
    ForgetTexture(pTexture);
}

uint32_t hostRenderer_GetCurrentFence() {
    std::lock_guard<std::recursive_mutex> lock(s_state.m_mutex);
    return s_state.m_fence;
}

void hostRenderer_WaitForFence(uint32_t fence) {
    uint32_t last;
    {
        std::lock_guard<std::recursive_mutex> lock(s_state.m_mutex);
        if (fence >= s_state.m_fence) {
            @autoreleasepool {
                Commit();
            }
        }
        last = s_state.m_fence - 1;
    }
    WaitUntilFinished(std::min(fence, last));
}

#endif  // TT_PLATFORM_APPLE
