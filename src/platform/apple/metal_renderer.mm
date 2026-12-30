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

#include <TargetConditionals.h>
#import <QuartzCore/QuartzCore.h>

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
#include <utility>
#include <vector>

#include "platform/apple/graphics_settings.hpp"
#include "platform/apple/host_shader_types.h"
#include "platform/apple/metal_effects.hpp"
#include "platform/apple/picture_times.hpp"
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
    SoftShadows     m_softShadows;
};
static_assert(offsetof(SharedConstants, m_booleans) == 320 && offsetof(SharedConstants, m_positionOffset) == 344 &&
              offsetof(SharedConstants, m_clipPlane) == 352 && offsetof(SharedConstants, m_indexedVertices) == 384 &&
              offsetof(SharedConstants, m_positionScale) == 512 && offsetof(SharedConstants, m_softShadows) == 528, "the layout in the shaders");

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

constexpr size_t kRenderStateCount = 97;    // see hostDrawState
constexpr uint32_t kLessOrEqual = 3;        // D3DCMPFUNC
constexpr uint32_t kAlways = 7;

/** A surface in the fast memory. */
struct Target {
    id<MTLTexture> m_texture;
    uint32_t       m_width, m_height;    // for the game
    bool           m_hasPendingClear;
    float          m_clearColor[4];
    float          m_clearDepth;
    uint32_t       m_clearStencil;
    id<MTLTexture> m_lateDepth;          // its contents are those of this scene, but nobody has needed them yet
    std::unique_ptr<Texture> m_pPlain;   // m_texture for the shaders of the game, see Exchange
};
/** Place, format, width, height, and the width and height of the texture */
typedef std::tuple<uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t> TargetKey;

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

/** Between BeginScene and EndScene. */
struct Scene {
    bool           m_isActive = false, m_isSteady = false, m_isMirrored = false;
    bool           m_hasSolids = false;    // something was drawn that hides what is behind it
    bool           m_isEmpty = true;       // nothing was drawn but the mirrored scenes: all pixels are those of the clear
    PictureSize    m_size{};
    float          m_jitter[2] = {};
    id<MTLTexture> m_color, m_depth;    // what was copied from last
};

/**
 * A clear of one tile. The console draws the scene once for each tile, copies the tile and clears it; here all tiles are
 * drawn at once. The clear waits for the next use, because the effects read the whole target after the last copy.
 */
struct TileClear {
    Attachments m_attachments;
    hostRect    m_rect;
    uint32_t    m_colorMask;
    bool        m_clearsDepth, m_clearsStencil;
    float       m_color[4];
    float       m_depth;
    uint32_t    m_stencil;
};

/**
 * A copy of a whole target that is not made yet. Many are overwritten before anybody reads them, because the effects of the
 * host stand in for those of the game. It is made when the texture is read or before the source changes.
 */
struct LateCopy {
    Texture*       m_pTexture;
    id<MTLTexture> m_source;
    HostCopy       m_copy;
    bool           m_isDepth;
};

/** The vertices of a cloth in the last pictures. When a buffer is written again, the graphics chip has done with it. */
struct KeptCloth {
    static constexpr uint32_t kCount = 4;
    id<MTLBuffer> m_vertices[kCount];
    uint32_t      m_picture = 0;    // the last one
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
    uint32_t                     m_gameWidth = 0, m_gameHeight = 0;    // the same for the game
    std::map<TargetKey, Target>  m_targets;
    uint32_t                     m_tiledWidth = 0, m_tiledHeight = 0;

    Frame                        m_frames[kFrameCount];
    int                          m_frame = 0;
    uint32_t                     m_fence = 1;                  // of the commands that are being written
    uint32_t                     m_endedPicture = 0;           // the commands are the last ones of this picture; 0: not the last
    uint32_t                     m_pictureFences[2] = {};      // of the last two pictures, the older one first
    std::vector<Rectangles>      m_rectangles;
    uint64_t                     m_vertexConstants = 0;        // addresses of the last copies in this command buffer
    uint64_t                     m_pixelConstants = 0;
    id<MTLBuffer>                m_missingInputs;

    uint8_t*                     m_pHeap = nullptr;
    size_t                       m_heapSize = 0;
    std::vector<id<MTLBuffer>>   m_windows;
    std::vector<uint64_t>        m_windowUsedByEncoder;

    PictureSize                  m_pictureSize = {kScreenWidth, kScreenHeight};
    hostPictureFit               m_fit = kHostFitStretch;
    std::atomic<bool>            m_hasScene{false};    // the last picture; see effects::IsKept
    Scene                        m_scene;
    std::vector<TileClear>       m_tileClears;
    std::vector<LateCopy>        m_lateCopies;
    bool                         m_coversNextPass = false;    // see CoverNextPass
    id<MTLTexture>               m_gammaRamp;            // one row, for Show
    bool                         m_hasVelocityPass = false;
    bool                         m_isHairBehind = false;
    VelocityPass                 m_velocityPass;
    SceneCloth                   m_cloth{};
    const void*                  m_pCloth = nullptr;
    uint32_t                     m_clothVertexCount = 0;
    std::unordered_map<const void*, KeptCloth> m_keptCloths;
    std::vector<uint32_t>        m_clothVertices;    // what kHostMovingCloth has drawn in this picture
    Target                       m_velocity{}, m_velocityDepth{};
    float                        m_ball[2] = {}, m_lastBall[2] = {};    // its centre, after the projection
    uint32_t                     m_ballPicture = 0, m_lastBallPicture = 0;

    id<MTLTexture>               m_trailPicture;

    CAMetalLayer*                m_layer;
    graphics::Hdr                m_layerHdr = graphics::kHdrOff;
    float                        m_layerPeak = 0.0f;
    Headroom                     m_headroom = {1.0f, 1.0f, 0.0f};
    float                        m_sceneHeadroom = 0.0f;    // see GetSceneHeadroom
    double                       m_headroomTime = 0.0;
    std::atomic<uint32_t>        m_pictureCount = 0;
    uint32_t                     m_drawCount = 0, m_skippedCount = 0;    // in this picture
};

// Never destroyed: at the end of the program other threads can still draw while the static objects go away.
State& s_state = *new State();

std::mutex&              s_fenceMutex = *new std::mutex;
std::condition_variable& s_fenceReached = *new std::condition_variable;
uint32_t                 s_finishedFence = 0;
double                   s_lastEnd = 0.0, s_workTime = 0.0;    // of finished commands, in seconds
double                   s_pictureWorkTime = 0.0;              // s_workTime after the last picture

}  // namespace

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

double GetWorkTime() {
    std::lock_guard<std::mutex> lock(s_fenceMutex);
    return s_workTime;
}

namespace {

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

}  // namespace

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

void EndEncoder(bool needsDepth) {
    if (s_state.m_encoder != nil) {
        if (Target* const pDepth = s_state.m_attachments.m_pDepthStencil) {
            // What was never put into the pass, see NeedDepth, does not come out of it either.
            const bool isStored = needsDepth && pDepth->m_lateDepth == nil;
            const MTLStoreAction store = isStored ? MTLStoreActionStore : MTLStoreActionDontCare;
            [s_state.m_encoder setDepthStoreAction:store];
            if (HasStencil(pDepth->m_texture.pixelFormat)) {
                [s_state.m_encoder setStencilStoreAction:store];
            }
            if (!isStored && pDepth->m_lateDepth == nil) {
                pDepth->m_hasPendingClear = true;    // nothing is left, but no pass may load that
            }
        }
        [s_state.m_encoder endEncoding];
        s_state.m_encoder = nil;
    }
}

namespace {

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
    const uint32_t endedPicture = std::exchange(s_state.m_endedPicture, 0);
    [s_state.m_commands addCompletedHandler:^(id<MTLCommandBuffer> commands) {
        if (commands.status == MTLCommandBufferStatusError) {
            std::fprintf(stderr, "[metal] commands %u: %s\n", fence, commands.error.localizedDescription.UTF8String);
        }
        std::lock_guard<std::mutex> lock(s_fenceMutex);
        s_workTime += std::max(commands.GPUEndTime - std::max(commands.GPUStartTime, s_lastEnd), 0.0);
        s_lastEnd = std::max(s_lastEnd, commands.GPUEndTime);
        s_finishedFence = std::max(s_finishedFence, fence);
        s_fenceReached.notify_all();
        if (endedPicture != 0) {
            times::OnDrawn(endedPicture, s_workTime - std::exchange(s_pictureWorkTime, s_workTime));
        }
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

/** One of the game's reflections, while they are drawn. */
bool IsMirroredScene(uint32_t width, uint32_t height) {
    return s_state.m_scene.m_isMirrored && width == kScreenWidth / 4 && height == kScreenHeight / 4;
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
    PictureSize physicalSize = {size.m_width, size.m_height};
    if (size.m_width == kScreenWidth && size.m_height == kScreenHeight) {
        physicalSize = s_state.m_scene.m_isActive ? s_state.m_scene.m_size : s_state.m_pictureSize;
    } else if (IsMirroredScene(size.m_width, size.m_height)) {
        physicalSize = s_state.m_scene.m_size;
    }
    const bool isPlane = !isDepthStencil && HasShadowPlanes(size);
    if (isPlane) {
        physicalSize = GetShadowPlaneSize();
    }
    const bool isLight = !isDepthStencil && !isPlane &&
        (KeepsLight(dataFormat, size) || (IsMirroredScene(size.m_width, size.m_height) && s_state.m_sceneHeadroom > 0.0f));
    const uint32_t kPlaneFormat = 0x100;    // not one of the console's
    const uint32_t kLightKey = 0x200;
    const TargetKey key(pSurface->m_base & 0xFFF, isPlane ? kPlaneFormat : isLight ? kLightKey : dataFormat, size.m_width,
                        size.m_height, physicalSize.m_width, physicalSize.m_height);
    const auto found = s_state.m_targets.find(key);
    if (found != s_state.m_targets.end()) {
        return &found->second;
    }
    MTLTextureDescriptor* const descriptor = [MTLTextureDescriptor new];
    // The game asks for 4 samples for each pixel of the court. They are never made: metal_effects.mm smooths the edges.
    descriptor.textureType = MTLTextureType2D;
    descriptor.pixelFormat = isDepthStencil ? MTLPixelFormatDepth32Float_Stencil8
                             : isPlane ? kShadowPlaneFormat : isLight ? kLightFormat : GetTargetFormat(dataFormat);
    descriptor.width = physicalSize.m_width;
    descriptor.height = physicalSize.m_height;
    descriptor.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
    descriptor.storageMode = MTLStorageModePrivate;
    Target& target = s_state.m_targets[key];
    target = {};
    target.m_texture = [GetDevice() newTextureWithDescriptor:descriptor];
    target.m_width = size.m_width;
    target.m_height = size.m_height;
    target.m_hasPendingClear = true;
    target.m_clearDepth = 1.0f;
    return &target;
}

void NeedDepth(id<MTLRenderCommandEncoder> encoder);

/** Makes the late copies for which this is true. */
template <typename Condition>
void FinishCopies(Condition isWanted) {
    for (size_t i = s_state.m_lateCopies.size(); i-- > 0;) {
        if (i < s_state.m_lateCopies.size() && isWanted(s_state.m_lateCopies[i])) {
            FinishCopy(*s_state.m_lateCopies[i].m_pTexture);
        }
    }
}

/** Before the source changes. */
void FinishCopiesFrom(id<MTLTexture> source) {
    FinishCopies([source](const LateCopy& copy) { return copy.m_source == source; });
}

/** Shadows and mirrored scenes are always read, and that must not interrupt the next pass. */
void FinishSmallCopies() {
    FinishCopies([](const LateCopy& copy) {
        return copy.m_pTexture->m_width != kScreenWidth || copy.m_pTexture->m_height != kScreenHeight;
    });
}

/**
 * Instead of a copy: the texture gets the pixels of the target and the target those of the texture. Only if a clear of the
 * target is waiting, so nobody misses its pixels.
 */
bool Exchange(Texture& texture, const LateCopy& copy) {
    const auto found = std::find_if(s_state.m_targets.begin(), s_state.m_targets.end(),
                                    [&copy](const auto& entry) { return entry.second.m_texture == copy.m_source; });
    if (found == s_state.m_targets.end() || copy.m_isDepth) {
        return false;
    }
    Target& target = found->second;
    id<MTLTexture> const storage = texture.m_storage;
    if (!target.m_hasPendingClear || storage.pixelFormat != copy.m_source.pixelFormat || storage.width != copy.m_source.width ||
        storage.height != copy.m_source.height || storage.usage != copy.m_source.usage) {
        return false;
    }
    const bool isPlain = target.m_pPlain != nullptr && target.m_pPlain->m_storage == target.m_texture &&
                         target.m_pPlain->m_targetChannels[0] == 0 && target.m_pPlain->m_targetChannels[2] == 2;
    if (!isPlain) {
        if (target.m_pPlain != nullptr) {
            RetireTexture(std::move(target.m_pPlain));
        }
        target.m_pPlain = MakePlain(target.m_texture, texture);
    }
    std::swap(texture.m_storage, target.m_pPlain->m_storage);
    std::swap(texture.m_view, target.m_pPlain->m_view);
    std::swap(texture.m_index, target.m_pPlain->m_index);
    std::swap(texture.m_targetChannels, target.m_pPlain->m_targetChannels);
    texture.m_usedByEncoder = target.m_pPlain->m_usedByEncoder = 0;
    EndEncoder();
    target.m_texture = target.m_pPlain->m_storage;
    return true;
}

/** Makes the late copies that a drawing call reads. */
void FinishCopiesFor(const hostDrawState& state) {
    if (s_state.m_lateCopies.empty()) {
        return;
    }
    for (uint32_t slot = 0; slot < kSamplerSlots; ++slot) {
        if (D3DResource* const pResource = state.m_ppTextures[slot]) {
            if (Texture* const pTexture = GetTexture(pResource); pTexture != nullptr && pTexture->m_pReplacement == nullptr) {
                FinishCopy(*pTexture);
            }
        }
    }
}

/** Begins a pass with these targets if there is none. */
id<MTLRenderCommandEncoder> GetEncoder(const Attachments& attachments) {
    for (const Target* const pTarget : attachments.m_pColors) {
        if (pTarget != nullptr) {
            FinishCopiesFrom(pTarget->m_texture);
        }
    }
    if (attachments.m_pDepthStencil != nullptr) {
        FinishCopiesFrom(attachments.m_pDepthStencil->m_texture);
    }
    if (s_state.m_encoder != nil && s_state.m_attachments == attachments) {
        return s_state.m_encoder;
    }
    FinishSmallCopies();
    EndEncoder();
    MTLRenderPassDescriptor* const pass = [MTLRenderPassDescriptor renderPassDescriptor];
    s_state.m_formats = {};
    s_state.m_formats.m_sampleCount = 1;
    NSUInteger width = 0x4000;
    NSUInteger height = 0x4000;
    uint32_t gameWidth = 0x4000;
    uint32_t gameHeight = 0x4000;
    bool hasTarget = false;
    const auto add = [&](const Target& target) {
        gameWidth = std::min(gameWidth, target.m_width);
        gameHeight = std::min(gameHeight, target.m_height);
        width = std::min(width, target.m_texture.width);
        height = std::min(height, target.m_texture.height);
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
        color.loadAction = pTarget->m_hasPendingClear ? MTLLoadActionClear
                           : i == 0 && s_state.m_coversNextPass ? MTLLoadActionDontCare : MTLLoadActionLoad;
        color.storeAction = MTLStoreActionStore;
        color.clearColor = MTLClearColorMake(pTarget->m_clearColor[0], pTarget->m_clearColor[1],
                                             pTarget->m_clearColor[2], pTarget->m_clearColor[3]);
        pTarget->m_hasPendingClear = false;
    }
    if (Target* const pTarget = attachments.m_pDepthStencil) {
        add(*pTarget);
        s_state.m_formats.m_depthStencil = pTarget->m_texture.pixelFormat;
        const MTLLoadAction load =
            pTarget->m_hasPendingClear || pTarget->m_lateDepth != nil ? MTLLoadActionClear : MTLLoadActionLoad;
        pass.depthAttachment.texture = pTarget->m_texture;
        pass.depthAttachment.loadAction = load;
        pass.depthAttachment.storeAction = MTLStoreActionUnknown;    // EndEncoder knows more
        pass.depthAttachment.clearDepth = pTarget->m_clearDepth;
        if (HasStencil(pTarget->m_texture.pixelFormat)) {
            pass.stencilAttachment.texture = pTarget->m_texture;
            pass.stencilAttachment.loadAction = load;
            pass.stencilAttachment.storeAction = MTLStoreActionUnknown;
            pass.stencilAttachment.clearStencil = pTarget->m_clearStencil;
        }
        pTarget->m_hasPendingClear = false;
    }
    if (!hasTarget) {
        return nil;
    }
    s_state.m_coversNextPass = false;
    pass.renderTargetWidth = width;
    pass.renderTargetHeight = height;
    s_state.m_width = width;
    s_state.m_height = height;
    s_state.m_gameWidth = gameWidth;
    s_state.m_gameHeight = gameHeight;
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

/** Pixels of the pass for a rectangle that the game means. */
hostRect ToPixels(const hostRect& rect) {
    const auto scale = [](int32_t value, size_t pixels, uint32_t gamePixels) {
        return static_cast<int32_t>(std::lround(static_cast<double>(value) * static_cast<double>(pixels) / gamePixels));
    };
    return {scale(rect.m_left, s_state.m_width, s_state.m_gameWidth), scale(rect.m_top, s_state.m_height, s_state.m_gameHeight),
            scale(rect.m_right, s_state.m_width, s_state.m_gameWidth),
            scale(rect.m_bottom, s_state.m_height, s_state.m_gameHeight)};
}

/** Puts pixels, the two conventions for the centre of a pixel and the shape of the picture right. */
void SetPosition(const hostDrawState& state, SharedConstants& constants, id<MTLRenderCommandEncoder> encoder) {
    const auto get = [&state](uint32_t renderState) { return state.m_pRenderStates[renderState / 4]; };
    const float gameWidth = static_cast<float>(s_state.m_gameWidth);
    const float gameHeight = static_cast<float>(s_state.m_gameHeight);
    // Without D3DRS_HALFPIXELOFFSET a pixel has its centre at a whole number; in Metal it is half a pixel further.
    const float half = get(D3DRS_HALFPIXELOFFSET) == 0 ? 1.0f : 0.0f;
    const bool isMirrored = IsMirroredScene(s_state.m_gameWidth, s_state.m_gameHeight);
    D3DVIEWPORT9 area = {0, 0, s_state.m_gameWidth, s_state.m_gameHeight, 0.0f, 1.0f};
    if (get(D3DRS_VIEWPORTENABLE) != 0) {
        area = state.m_viewport;
        area.m_x = std::min(area.m_x, s_state.m_gameWidth);
        area.m_y = std::min(area.m_y, s_state.m_gameHeight);
        area.m_width = std::min(area.m_width, s_state.m_gameWidth - area.m_x);
        area.m_height = std::min(area.m_height, s_state.m_gameHeight - area.m_y);
        constants.m_positionScale[0] = 1.0f;
        constants.m_positionScale[1] = 1.0f;
        constants.m_positionOffset[0] = half / static_cast<float>(std::max(area.m_width, 1u));
        constants.m_positionOffset[1] = -half / static_cast<float>(std::max(area.m_height, 1u));
        if (isMirrored) {
            constants.m_positionOffset[0] = half / static_cast<float>(kScreenWidth);
            constants.m_positionOffset[1] = -half / static_cast<float>(kScreenHeight);
        }
    } else {
        constants.m_positionScale[0] = 2.0f / gameWidth;
        constants.m_positionScale[1] = -2.0f / gameHeight;
        constants.m_positionOffset[0] = -1.0f + half / gameWidth;
        constants.m_positionOffset[1] = 1.0f - half / gameHeight;
    }

    const double targetWidth = static_cast<double>(s_state.m_width);
    const double targetHeight = static_cast<double>(s_state.m_height);
    double scaleX = targetWidth / static_cast<double>(gameWidth);
    double scaleY = targetHeight / static_cast<double>(gameHeight);
    const bool isScreen = s_state.m_gameWidth == kScreenWidth && s_state.m_gameHeight == kScreenHeight;
    if (isScreen && s_state.m_fit != kHostFitStretch) {
        scaleX = scaleY = s_state.m_fit == kHostFitCover ? std::max(scaleX, scaleY) : std::min(scaleX, scaleY);
    }
    const double centerX = static_cast<double>(gameWidth) * 0.5;
    const double centerY = static_cast<double>(gameHeight) * 0.5;
    double left = targetWidth * 0.5 + (static_cast<double>(area.m_x) - centerX) * scaleX;
    double top = targetHeight * 0.5 + (static_cast<double>(area.m_y) - centerY) * scaleY;
    double width = std::max(area.m_width, 1u) * scaleX;
    double height = std::max(area.m_height, 1u) * scaleY;
    if (isScreen && s_state.m_fit == kHostFitInside && area.m_width == kScreenWidth && area.m_height == kScreenHeight) {
        // The same place for everything, but with all of the target as the area, so that nothing is cut beside the screen.
        const float partX = static_cast<float>(width / targetWidth);
        const float partY = static_cast<float>(height / targetHeight);
        constants.m_positionScale[0] *= partX;
        constants.m_positionScale[1] *= partY;
        constants.m_positionOffset[0] *= partX;
        constants.m_positionOffset[1] *= partY;
        left = top = 0.0;
        width = targetWidth;
        height = targetHeight;
    }
    const Scene& scene = s_state.m_scene;
    const bool isMoved = scene.m_isActive && !scene.m_isSteady && (isScreen || isMirrored);
    [encoder setViewport:{left + (isMoved ? static_cast<double>(scene.m_jitter[0]) : 0.0),
                          top + (isMoved ? static_cast<double>(scene.m_jitter[1]) : 0.0), width, height,
                          static_cast<double>(area.m_minZ), static_cast<double>(area.m_maxZ)}];
    const auto limit = [](double value, size_t size) {
        return static_cast<NSUInteger>(std::clamp(std::lround(value), 0l, static_cast<long>(size)));
    };
    const NSUInteger x = limit(left, s_state.m_width);
    const NSUInteger y = limit(top, s_state.m_height);
    const NSUInteger right = limit(left + width, s_state.m_width);
    const NSUInteger bottom = limit(top + height, s_state.m_height);
    [encoder setScissorRect:area.m_width != 0 && area.m_height != 0 && right > x && bottom > y
                                ? MTLScissorRect{x, y, right - x, bottom - y}
                                : MTLScissorRect{0, 0, s_state.m_width, s_state.m_height}];
}

/** Also tells Metal that the pass reads them. */
void SetTextures(const hostDrawState& state, SharedConstants& constants, id<MTLRenderCommandEncoder> encoder) {
    for (uint32_t slot = 0; slot < kSamplerSlots; ++slot) {
        D3DResource* const pResource = state.m_ppTextures[slot];
        if (pResource == nullptr) {
            continue;
        }
        Texture* pTexture = GetTexture(pResource);
        if (pTexture == nullptr) {
            continue;
        }
        if (pTexture->m_pReplacement != nullptr) {
            pTexture = pTexture->m_pReplacement.get();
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

/**
 * A further stream with fewer vertices than the first, as Solayman's hair has it: behind its end the console reads zeros
 * (github.com/xenia-canary/xenia-canary, src/xenia/gpu/dxbc_shader_translator_fetch.cc), Metal the next object.
 */
void FillUpStream(const hostDrawState& state, uint32_t number, __strong id<MTLBuffer>& buffer,
                  size_t& offset) {
    const hostDrawState::Stream& first = state.m_streams[0];
    const hostDrawState::Stream& stream = state.m_streams[number];
    if (number == 0 || first.m_stride == 0) {
        return;
    }
    const size_t needed = static_cast<size_t>(first.m_size / first.m_stride) * stream.m_stride;
    if (stream.m_size >= needed) {
        return;
    }
    const Upload upload = TakeUpload(needed);
    uint8_t* const pMemory = static_cast<uint8_t*>(upload.m_pMemory);
    std::memcpy(pMemory, static_cast<const uint8_t*>(buffer.contents) + offset, stream.m_size);
    std::memset(pMemory + stream.m_size, 0, needed - stream.m_size);
    buffer = upload.m_buffer;
    offset = upload.m_offset;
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
        } else {
            FillUpStream(state, i, buffer, offset);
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

/** The movement of the ball is that of its centre. Its first drawing call has the matrix with it. */
HostVelocity GetVelocity(const hostDrawState& state) {
    HostVelocity velocity = {{-s_state.m_velocityPass.m_factor, -s_state.m_velocityPass.m_factor}, {0.0f, 0.0f}};
    if (s_state.m_velocityPass.m_things != kHostMovingBall) {
        return velocity;
    }
    const uint32_t picture = s_state.m_pictureCount;
    if (s_state.m_ballPicture != picture) {
        constexpr int kPlaceOfTheOrigin = 15;    // the last row of gWorldViewProj
        const float* const pPlace = state.m_pVertexConstants[kPlaceOfTheOrigin];
        const float w = std::max(pPlace[3], 0.01f);
        std::copy_n(s_state.m_ball, 2, s_state.m_lastBall);
        s_state.m_lastBallPicture = s_state.m_ballPicture;
        s_state.m_ballPicture = picture;
        s_state.m_ball[0] = pPlace[0] / w;
        s_state.m_ball[1] = pPlace[1] / w;
    }
    if (s_state.m_lastBallPicture + 1 == picture) {
        velocity.m_constant = {(s_state.m_lastBall[0] - s_state.m_ball[0]) * 0.5f,
                               (s_state.m_ball[1] - s_state.m_lastBall[1]) * 0.5f};
    }
    return velocity;
}

/**
 * With alpha to mask, for long hair and the net, the console covers as many of the four samples of a pixel as the alpha says.
 * The scene has one sample here, so a pixel is covered if at least half of them would be.
 */
float GetAlphaThreshold(const hostDrawState& state) {
    constexpr float kHalf = 0.5f;
    const auto get = [&state](uint32_t renderState) { return state.m_pRenderStates[renderState / 4]; };
    const float threshold = static_cast<float>(get(D3DRS_ALPHAREF) & 0xFF) / 255.0f;
    if (get(D3DRS_ALPHATOMASKENABLE) == 0) {
        return threshold;
    }
    return get(D3DRS_ALPHATESTENABLE) != 0 ? std::max(threshold, kHalf) : kHalf;
}

void FinishTileClears();

/**
 * Keeps the vertices of the cloth and returns those of the last picture, or the new ones if there are none. The buffers of the
 * game do not do: while this picture is still drawn, the game may write to that of the last one but two.
 */
id<MTLBuffer> KeepCloth(uint32_t address, uint32_t stride) {
    const uint32_t picture = s_state.m_pictureCount;
    const size_t size = static_cast<size_t>(s_state.m_clothVertexCount) * stride;
    if (s_state.m_keptCloths.find(s_state.m_pCloth) == s_state.m_keptCloths.end()) {
        // Another player: those of players who have left are not needed any more.
        for (auto entry = s_state.m_keptCloths.begin(); entry != s_state.m_keptCloths.end();) {
            entry = entry->second.m_picture + 1 < picture ? s_state.m_keptCloths.erase(entry) : std::next(entry);
        }
    }
    KeptCloth& kept = s_state.m_keptCloths[s_state.m_pCloth];
    id<MTLBuffer> __strong& now = kept.m_vertices[picture % KeptCloth::kCount];
    if (now == nil || now.length != size) {
        now = [GetDevice() newBufferWithLength:size options:MTLResourceStorageModeShared];
    }
    std::memcpy(now.contents, HostPointerTo<const uint8_t>(address), size);
    id<MTLBuffer> const last = kept.m_vertices[(picture + KeptCloth::kCount - 1) % KeptCloth::kCount];
    const bool hasLast = kept.m_picture + 1 == picture && last != nil && last.length == size;
    kept.m_picture = picture;
    return hasLast ? last : now;
}

/** Everything but the drawing call. Null if nothing can be drawn. */
id<MTLRenderCommandEncoder> PrepareToDraw(const hostDrawState& state, const Upload* pVertices, uint32_t vertexStride) {
    const auto get = [&state](uint32_t renderState) { return state.m_pRenderStates[renderState / 4]; };
    ++s_state.m_drawCount;
    FinishTileClears();
    const bool isVelocity = s_state.m_hasVelocityPass;
    const hostMovingThings things = s_state.m_velocityPass.m_things;
    if (isVelocity && things == kHostMovingCloth) {
        s_state.m_clothVertices.push_back(state.m_streams[0].m_address);
    } else if (isVelocity && std::find(s_state.m_clothVertices.begin(), s_state.m_clothVertices.end(),
                                       state.m_streams[0].m_address) != s_state.m_clothVertices.end()) {
        return nil;    // the game's shader knows only the movement of the camera there
    }
    if (!isVelocity) {
        FinishCopiesFor(state);
    }
    id<MTLRenderCommandEncoder> const encoder = GetEncoder(
        isVelocity ? Attachments{{&s_state.m_velocity}, &s_state.m_velocityDepth} : GetAttachments(state));
    if (encoder == nil) {
        ++s_state.m_skippedCount;
        return nil;
    }
    const bool isTrail = s_state.m_trailPicture != nil && !isVelocity;
    const Pipeline& pipeline = isTrail ? GetPipeline(state, s_state.m_formats, vertexStride, @"sceneTrail", 7, true)
        : !isVelocity ? GetPipeline(state, s_state.m_formats, vertexStride)
        : things == kHostMovingCloth
            ? GetPipeline(state, s_state.m_formats, vertexStride, @"sceneClothVelocity", 0xF, false, @"sceneClothVertex")
        : things == kHostUnsteadyEffects ? GetPipeline(state, s_state.m_formats, vertexStride, @"sceneUnsteady", 8)
        : GetPipeline(state, s_state.m_formats, vertexStride,
                      things == kHostMovingBall ? @"sceneBallVelocity" : @"sceneVelocity");
    if (pipeline.m_state == nil) {
        ++s_state.m_skippedCount;
        return nil;
    }
    if (IsTraced()) {
        TraceDraw(state, pipeline.m_state.label, vertexStride);
    }
    if (get(D3DRS_ZENABLE) != 0 || get(D3DRS_STENCILENABLE) != 0) {
        NeedDepth(encoder);
    }
    [encoder setRenderPipelineState:pipeline.m_state];
    if (isVelocity) {
        uint32_t states[kRenderStateCount] = {};
        states[D3DRS_ZENABLE / 4] = 1;
        states[D3DRS_ZFUNC / 4] = kLessOrEqual;
        states[D3DRS_ZWRITEENABLE / 4] = things != kHostUnsteadyEffects ? 1 : 0;
        [encoder setDepthStencilState:GetDepthStencilState(states)];
        const HostVelocity velocity = GetVelocity(state);
        [encoder setFragmentBytes:&velocity length:sizeof(velocity) atIndex:9];
    } else {
        s_state.m_scene.m_isEmpty &= s_state.m_scene.m_isMirrored;
        s_state.m_scene.m_hasSolids |= s_state.m_attachments.m_pDepthStencil != nullptr && get(D3DRS_ZENABLE) != 0 &&
                                       get(D3DRS_ZWRITEENABLE) != 0;
        [encoder setDepthStencilState:GetDepthStencilState(s_state.m_attachments.m_pDepthStencil != nullptr
                                                               ? state.m_pRenderStates : nullptr)];
    }
    if (isTrail) {
        const SceneTrail trail = {{static_cast<float>(s_state.m_width), static_cast<float>(s_state.m_height)}, 0.035f,
                                  s_state.m_sceneHeadroom};
        [encoder setFragmentBytes:&trail length:sizeof(trail) atIndex:9];
        [encoder setFragmentTexture:s_state.m_trailPicture atIndex:0];
    }
    [encoder setStencilReferenceValue:get(D3DRS_STENCILREF) & 0xFF];
    const uint32_t cullMode = get(D3DRS_CULLMODE);    // bit 0 the front, 1 the back, 2 clockwise is the front
    [encoder setFrontFacingWinding:(cullMode & 4) != 0 ? MTLWindingClockwise : MTLWindingCounterClockwise];
    [encoder setCullMode:isVelocity && things == kHostMovingCloth ? MTLCullModeNone
                         : (cullMode & 2) != 0 ? MTLCullModeBack : (cullMode & 1) != 0 ? MTLCullModeFront : MTLCullModeNone];
    const uint32_t kLines = 0x25;
    [encoder setTriangleFillMode:get(D3DRS_FILLMODE) == kLines ? MTLTriangleFillModeLines : MTLTriangleFillModeFill];

    const Upload shared = TakeUpload(sizeof(SharedConstants));
    SharedConstants constants{};
    constants.m_booleans = state.m_booleans;
    constants.m_integerInputs = pipeline.m_integerInputs;
    constants.m_alphaThreshold = GetAlphaThreshold(state);
    if (const uint32_t planes = get(D3DRS_CLIPPLANEENABLE) & 0x3F) {
        constants.m_isClipPlaneEnabled = 1;    // the shaders know one plane, and the game never uses more
        std::memcpy(constants.m_clipPlane, state.m_pClipPlanes[__builtin_ctz(planes)], sizeof(constants.m_clipPlane));
    }
    SetPosition(state, constants, encoder);
    SetTextures(state, constants, encoder);
    SetStreams(state, pVertices, vertexStride, constants, encoder);
    if (isVelocity && things == kHostMovingCloth) {
        SceneCloth cloth = s_state.m_cloth;
        cloth.m_scale = {constants.m_positionScale[0], constants.m_positionScale[1]};
        cloth.m_offset = {constants.m_positionOffset[0], constants.m_positionOffset[1]};
        cloth.m_stride = state.m_streams[0].m_stride;
        [encoder setVertexBytes:&cloth length:sizeof(cloth) atIndex:9];
        [encoder setVertexBuffer:KeepCloth(state.m_streams[0].m_address, cloth.m_stride) offset:0 atIndex:10];
    }
    constants.m_softShadows = GetSoftShadows();
    constants.m_softShadows.m_targetSize[0] = static_cast<float>(s_state.m_width);
    constants.m_softShadows.m_targetSize[1] = static_cast<float>(s_state.m_height);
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
        GetHostPipeline(hasColor ? @"hostFill" : nil, s_state.m_formats, colorMask & 0xF);
    if (pipeline == nil) {
        return;
    }
    uint32_t states[kRenderStateCount] = {};
    states[D3DRS_ZENABLE / 4] = clearsDepth ? 1 : 0;
    states[D3DRS_ZFUNC / 4] = 7;
    states[D3DRS_ZWRITEENABLE / 4] = 1;
    states[D3DRS_STENCILENABLE / 4] = clearsStencil ? 1 : 0;
    states[D3DRS_STENCILFUNC / 4] = 7;
    states[D3DRS_STENCILPASS / 4] = 2;
    states[0x88 / 4] = 0xFF;
    states[0x8C / 4] = 0xFF;
    if (attachments.m_pDepthStencil != nullptr) {
        NeedDepth(encoder);
    }
    [encoder setRenderPipelineState:pipeline];
    [encoder setDepthStencilState:GetDepthStencilState(attachments.m_pDepthStencil != nullptr ? states : nullptr)];
    [encoder setStencilReferenceValue:stencil & 0xFF];
    SetArea(encoder, ToPixels(rect));
    [encoder setFragmentBytes:pColor length:sizeof(float[4]) atIndex:0];
    Cover(encoder, depth);
    // The texture heaps have to be back in their place for the next drawing call.
    [encoder setVertexBuffer:GetHeapBuffer(kHeap2D) offset:0 atIndex:0];
    [encoder setFragmentBuffer:GetHeapBuffer(kHeap2D) offset:0 atIndex:0];
}

/** Before the first command of a pass that reads or writes its depth: brings it in, if RestoreDepth has left it for later. */
void NeedDepth(id<MTLRenderCommandEncoder> encoder) {
    Target* const pTarget = s_state.m_attachments.m_pDepthStencil;
    if (encoder == nil || pTarget == nullptr || pTarget->m_lateDepth == nil) {
        return;
    }
    id<MTLTexture> const depth = std::exchange(pTarget->m_lateDepth, nil);
    id<MTLRenderPipelineState> const pipeline = GetHostPipeline(@"hostRestoreDepth", s_state.m_formats, 0);
    if (pipeline == nil) {
        return;
    }
    uint32_t states[kRenderStateCount] = {};
    states[D3DRS_ZENABLE / 4] = 1;
    states[D3DRS_ZFUNC / 4] = kAlways;
    states[D3DRS_ZWRITEENABLE / 4] = 1;
    [encoder setRenderPipelineState:pipeline];
    [encoder setDepthStencilState:GetDepthStencilState(states)];
    [encoder setFragmentTexture:depth atIndex:0];
    SetArea(encoder, {0, 0, static_cast<int32_t>(s_state.m_width), static_cast<int32_t>(s_state.m_height)});
    Cover(encoder, 0.0f);
    // The texture heaps have to be back in their place for the next drawing call.
    [encoder setVertexBuffer:GetHeapBuffer(kHeap2D) offset:0 atIndex:0];
}

/** Whether these clears of tiles are one clear of all pixels and all parts of their targets. */
bool AreWholeClear(const std::vector<TileClear>& clears) {
    if (clears.empty()) {
        return false;
    }
    const TileClear& first = clears.front();
    const Target* const pColor = first.m_attachments.m_pColors[0];
    const Target* const pDepth = first.m_attachments.m_pDepthStencil;
    if ((pColor != nullptr && first.m_colorMask != 0xF) || (pDepth != nullptr && !(first.m_clearsDepth && first.m_clearsStencil))) {
        return false;
    }
    int32_t bottom = 0;
    for (const TileClear& clear : clears) {
        const hostRect& rect = clear.m_rect;
        if (!(clear.m_attachments == first.m_attachments) || clear.m_colorMask != first.m_colorMask ||
            clear.m_clearsDepth != first.m_clearsDepth || clear.m_clearsStencil != first.m_clearsStencil ||
            !std::equal(clear.m_color, clear.m_color + 4, first.m_color) || clear.m_depth != first.m_depth ||
            clear.m_stencil != first.m_stencil || rect.m_left > 0 || rect.m_top > bottom) {
            return false;
        }
        for (const Target* const pTarget : {pColor, pDepth}) {
            if (pTarget != nullptr && rect.m_right < static_cast<int32_t>(pTarget->m_width)) {
                return false;
            }
        }
        bottom = std::max(bottom, rect.m_bottom);
    }
    return (pColor == nullptr || bottom >= static_cast<int32_t>(pColor->m_height)) &&
           (pDepth == nullptr || bottom >= static_cast<int32_t>(pDepth->m_height));
}

void FinishTileClears() {
    const std::vector<TileClear> clears = std::exchange(s_state.m_tileClears, {});
    if (AreWholeClear(clears)) {
        // The next pass begins with it, so the old pixels are not even read.
        EndEncoder();
        const TileClear& clear = clears.front();
        if (Target* const pTarget = clear.m_attachments.m_pColors[0]) {
            pTarget->m_hasPendingClear = true;
            std::copy_n(clear.m_color, 4, pTarget->m_clearColor);
        }
        if (Target* const pTarget = clear.m_attachments.m_pDepthStencil) {
            pTarget->m_hasPendingClear = true;
            pTarget->m_lateDepth = nil;
            pTarget->m_clearDepth = clear.m_depth;
            pTarget->m_clearStencil = clear.m_stencil & 0xFF;
        }
        return;
    }
    for (const TileClear& clear : clears) {
        ClearByDrawing(clear.m_attachments, clear.m_rect, clear.m_colorMask, clear.m_clearsDepth, clear.m_clearsStencil,
                       clear.m_color, clear.m_depth, clear.m_stencil);
    }
}

/** Carries out a clear that no pass has done yet. */
void FinishClear(Target* pTarget, bool isDepthStencil) {
    if (!pTarget->m_hasPendingClear && pTarget->m_lateDepth == nil) {
        return;
    }
    Attachments attachments{};
    (isDepthStencil ? attachments.m_pDepthStencil : attachments.m_pColors[0]) = pTarget;
    NeedDepth(GetEncoder(attachments));
    EndEncoder();
}

/** For checks: the pictures with the numbers in TT_PICTURES ("60,300") are written to the folder TT_PICTURE_PATH. */
const char* GetPictureFolder(uint32_t number) {
    static const char* const s_pNumbers = std::getenv("TT_PICTURES");
    static const char* const s_pFolder = std::getenv("TT_PICTURE_PATH");
    return IsInList(s_pNumbers, number) ? s_pFolder : nullptr;
}

/** An array for NumPy: rows, columns, and red, green, blue and alpha as half floats. */
void SaveValues(id<MTLTexture> picture, uint32_t number, const char* pName) {
    const char* const pFolder = GetPictureFolder(number);
    if (pFolder == nullptr) {
        return;
    }
    const NSUInteger width = picture.width;
    const NSUInteger height = picture.height;
    MTLTextureDescriptor* const descriptor =
        [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float width:width height:height mipmapped:NO];
    descriptor.usage = MTLTextureUsageRenderTarget;
    descriptor.storageMode = MTLStorageModePrivate;
    id<MTLTexture> const converted = [GetDevice() newTextureWithDescriptor:descriptor];
    const HostCopy copy = {{1.0f, 1.0f}, {0.0f, 0.0f}, {0, 1, 2, 3}};
    Draw(@"hostCopyColor", converted, @[picture], &copy, sizeof(copy));
    const NSUInteger rowSize = width * 4 * sizeof(uint16_t);
    id<MTLBuffer> const buffer = [GetDevice() newBufferWithLength:rowSize * height options:MTLResourceStorageModeShared];
    id<MTLBlitCommandEncoder> const encoder = [GetCommands() blitCommandEncoder];
    [encoder copyFromTexture:converted sourceSlice:0 sourceLevel:0 sourceOrigin:{0, 0, 0} sourceSize:{width, height, 1}
                    toBuffer:buffer destinationOffset:0 destinationBytesPerRow:rowSize destinationBytesPerImage:0];
    [encoder endEncoding];
    const std::string path = std::string(pFolder) + "/" + pName + std::to_string(number) + ".npy";
    [GetCommands() addCompletedHandler:^(id<MTLCommandBuffer>) {
        std::FILE* const pFile = std::fopen(path.c_str(), "wb");
        if (pFile == nullptr) {
            return;
        }
        constexpr int kTextSize = 118;    // so that the numbers begin at 128
        std::fwrite("\x93NUMPY\x01\x00\x76\x00", 1, 10, pFile);
        const std::string text = "{'descr': '<f2', 'fortran_order': False, 'shape': (" + std::to_string(height) + ", " +
                                 std::to_string(width) + ", 4), }";
        std::fprintf(pFile, "%-*s\n", kTextSize - 1, text.c_str());
        std::fwrite(buffer.contents, 1, buffer.length, pFile);
        std::fclose(pFile);
    }];
}

/** With the brightness of the window. */
void SavePicture(id<MTLTexture> picture, uint32_t number, const char* pName) {
    const char* const pFolder = GetPictureFolder(number);
    if (pFolder == nullptr) {
        return;
    }
    const uint32_t width = static_cast<uint32_t>(picture.width);
    const uint32_t height = static_cast<uint32_t>(picture.height);
    if (picture.pixelFormat == MTLPixelFormatRGBA16Float) {    // a generated one or native HDR, which is cut at white here
        MTLTextureDescriptor* const descriptor =
            [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:width height:height
                                                           mipmapped:NO];
        descriptor.usage = MTLTextureUsageRenderTarget;
        descriptor.storageMode = MTLStorageModePrivate;
        id<MTLTexture> const converted = [GetDevice() newTextureWithDescriptor:descriptor];
        const HostCopy copy = {{1.0f, 1.0f}, {0.0f, 0.0f}, {0, 1, 2, 3}};
        Draw(@"hostCopyColor", converted, @[picture], &copy, sizeof(copy));
        picture = converted;
    }
    id<MTLBuffer> const buffer = [GetDevice() newBufferWithLength:static_cast<NSUInteger>(width) * height * 4
                                                          options:MTLResourceStorageModeShared];
    id<MTLBlitCommandEncoder> const encoder = [GetCommands() blitCommandEncoder];
    [encoder copyFromTexture:picture sourceSlice:0 sourceLevel:0 sourceOrigin:{0, 0, 0} sourceSize:{width, height, 1}
                    toBuffer:buffer destinationOffset:0 destinationBytesPerRow:width * 4
      destinationBytesPerImage:0];
    [encoder endEncoding];
    id<MTLTexture> const ramp = s_state.m_gammaRamp;    // never changed, only replaced
    const std::string path = std::string(pFolder) + "/" + pName + std::to_string(number) + ".bmp";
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
        uint8_t* const pPixels = static_cast<uint8_t*>(buffer.contents);
        if (ramp != nil) {
            uint16_t entries[256][4];
            [ramp getBytes:entries bytesPerRow:sizeof(entries) fromRegion:MTLRegionMake2D(0, 0, 256, 1) mipmapLevel:0];
            for (uint32_t i = 0; i < size; ++i) {
                if (i % 4 != 3) {    // the front buffer has blue in the first byte
                    pPixels[i] = static_cast<uint8_t>(entries[pPixels[i]][2 - i % 4] >> 8);
                }
            }
        }
        std::fwrite(pPixels, 1, size, pFile);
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
    FinishPairs();
    s_state.m_layer = pLayer;
    s_state.m_layerHdr = graphics::kHdrOff;    // as the windows make it
}

/** The brightest light that native HDR uses, whatever the screen can show. */
static float GetPeak() {
    // In a dark room some screens show 16 times white. A lamp like that hurts next to the menus.
    constexpr float kPeaks[graphics::kHdrPeakCount] = {8.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f};
    return kPeaks[graphics::Get(graphics::kHdrPeak)];
}

/** Light in linear numbers; the screen gets it as it is. The largest number says what the system has to make room for. */
static void SetNativeHdr(CAMetalLayer* layer, bool isOn, float peak) {
    if (@available(macOS 15.0, iOS 18.0, *)) {
        layer.toneMapMode = isOn ? CAToneMapModeNever : CAToneMapModeAutomatic;
    }
    if (@available(macOS 26.0, iOS 26.0, *)) {
        layer.preferredDynamicRange = isOn ? CADynamicRangeHigh : CADynamicRangeStandard;
        layer.contentsHeadroom = isOn ? static_cast<CGFloat>(peak) : 0.0;
    }
}

void UpdateHdr(const Headroom& headroom) {
    std::lock_guard<std::recursive_mutex> lock(s_state.m_mutex);
    CAMetalLayer* const layer = s_state.m_layer;
    s_state.m_headroom = headroom;
    effects::SetLargestHeadroom(headroom.m_largest);
    const graphics::Hdr hdr = static_cast<graphics::Hdr>(graphics::Get(graphics::kHdr));
    const float peak = std::max(std::min(GetPeak(), headroom.m_largest), 1.0f);
    const bool isNative = hdr == graphics::kHdrNative;
    if (layer == nil || (s_state.m_layerHdr == hdr && (!isNative || s_state.m_layerPeak == peak))) {
        return;
    }
    if (isNative || s_state.m_layerHdr == graphics::kHdrNative) {
        SetNativeHdr(layer, isNative, peak);
        s_state.m_layerPeak = peak;
    }
    if (s_state.m_layerHdr == hdr) {
        return;
    }
    FinishPairs();
    const bool isHdr = hdr != graphics::kHdrOff;
    s_state.m_layerHdr = hdr;
    layer.pixelFormat = isHdr ? MTLPixelFormatRGBA16Float : MTLPixelFormatBGRA8Unorm;
    layer.wantsExtendedDynamicRangeContent = isHdr;
    CGColorSpaceRef const space = isHdr ? CGColorSpaceCreateWithName(isNative ? kCGColorSpaceExtendedLinearDisplayP3
                                                                              : kCGColorSpaceExtendedLinearSRGB) : nullptr;
    layer.colorspace = space;
    CGColorSpaceRelease(space);
    std::fprintf(stderr, "[metal] HDR %d: the screen shows %.2f times white now, %.2f at most, reference %.2f\n", hdr,
                 static_cast<double>(headroom.m_now), static_cast<double>(headroom.m_largest),
                 static_cast<double>(headroom.m_reference));
}

float GetSceneHeadroom() {
    return s_state.m_sceneHeadroom;
}

void SaveValues(id<MTLTexture> picture, const char* pName) {
    SaveValues(picture, s_state.m_pictureCount + 1, pName);
}

// ── The picture and its scene ────────────────────────────────────────────────────────────────────────────────────────

std::recursive_mutex& GetMutex() {
    return s_state.m_mutex;
}

PictureSize GetPictureSize() {
    std::lock_guard<std::recursive_mutex> lock(s_state.m_mutex);
    return s_state.m_pictureSize;
}

void SetFit(hostPictureFit fit) {
    s_state.m_fit = fit;
}

void BeginScene(PictureSize size, float jitterX, float jitterY) {
    EndEncoder();
    s_state.m_scene = {};
    s_state.m_scene.m_isActive = s_state.m_scene.m_isMirrored = true;
    s_state.m_scene.m_size = size;
    s_state.m_scene.m_jitter[0] = jitterX;
    s_state.m_scene.m_jitter[1] = jitterY;
}

void EndMirroredScenes() {
    EndEncoder();
    s_state.m_scene.m_isMirrored = false;
}

void SetSteady(bool isSteady) {
    s_state.m_scene.m_isSteady = isSteady;
}

void EndScene(id<MTLTexture> __strong& color, id<MTLTexture> __strong& depth, bool& hasSolids, bool& isEmpty) {
    EndEncoder(s_state.m_attachments.m_pDepthStencil != &s_state.m_velocityDepth);
    color = s_state.m_scene.m_color;
    depth = s_state.m_scene.m_depth;
    hasSolids = s_state.m_scene.m_hasSolids;
    isEmpty = s_state.m_scene.m_isEmpty;
    if (!isEmpty) {
        for (auto& [key, target] : s_state.m_targets) {
            if (target.m_texture == color || target.m_texture == depth) {
                FinishClear(&target, target.m_texture == depth);    // it was copied before anything was drawn
            }
        }
    }
    s_state.m_scene = {};
}

void RestoreDepth(id<MTLTexture> depth, bool isEmpty) {
    // The game goes on with the target at the same place in the fast memory, but in the size of the picture.
    const Target* pSource = nullptr;
    Target* pTarget = nullptr;
    for (const auto& [key, target] : s_state.m_targets) {
        if (target.m_texture == depth) {
            pSource = &target;
            TargetKey other = key;
            std::get<4>(other) = s_state.m_pictureSize.m_width;
            std::get<5>(other) = s_state.m_pictureSize.m_height;
            const auto found = s_state.m_targets.find(other);
            pTarget = found != s_state.m_targets.end() ? &found->second : nullptr;
            break;
        }
    }
    if (pTarget == nullptr || pTarget->m_texture == depth) {
        return;
    }
    EndEncoder();
    pTarget->m_hasPendingClear = isEmpty;
    pTarget->m_lateDepth = isEmpty ? nil : depth;    // most pictures clear it before they need it
    pTarget->m_clearDepth = isEmpty ? pSource->m_clearDepth : 1.0f;
    pTarget->m_clearStencil = isEmpty ? pSource->m_clearStencil : 0;
}

void SetHairBehind(bool isBehind) {
    s_state.m_isHairBehind = isBehind;
}

bool IsHairBehind() {
    return s_state.m_isHairBehind;
}

void SetVelocityPass(const VelocityPass* pPass) {
    if (pPass == nullptr) {
        s_state.m_hasVelocityPass = false;
        return;
    }
    s_state.m_hasVelocityPass = true;
    s_state.m_velocityPass = *pPass;
    const auto set = [](Target& target, id<MTLTexture> texture) {
        if (target.m_texture != texture) {
            EndEncoder();
            target = {};
            target.m_texture = texture;
            target.m_width = kScreenWidth;
            target.m_height = kScreenHeight;
        }
    };
    set(s_state.m_velocity, pPass->m_velocity);
    set(s_state.m_velocityDepth, pPass->m_depth);
}

void SetCloth(const void* pCloth, uint32_t vertexCount, const SceneCloth& cloth) {
    s_state.m_pCloth = pCloth;
    s_state.m_clothVertexCount = vertexCount;
    s_state.m_cloth = cloth;
}

void ClearVelocities() {
    s_state.m_clothVertices.clear();
    s_state.m_velocity.m_hasPendingClear = true;
    s_state.m_velocityDepth.m_hasPendingClear = true;
    s_state.m_velocityDepth.m_clearDepth = 1.0f;
}

void FinishVelocities() {
    if (s_state.m_velocity.m_texture != nil) {
        FinishClear(&s_state.m_velocity, false);
    }
}

bool GetCurrentTargets(id<MTLTexture> __strong& color, id<MTLTexture> __strong& depth) {
    Target* const pColor = s_state.m_attachments.m_pColors[0];
    Target* const pDepth = s_state.m_attachments.m_pDepthStencil;
    if (pColor == nullptr || pDepth == nullptr) {
        return false;
    }
    EndEncoder();
    FinishClear(pColor, false);
    FinishClear(pDepth, true);
    color = pColor->m_texture;
    depth = pDepth->m_texture;
    return true;
}

void CoverNextPass() {
    EndEncoder();
    s_state.m_coversNextPass = true;
}

uint32_t GetDrawCount() {
    return s_state.m_drawCount;
}

void SetTrailPicture(id<MTLTexture> picture) {
    s_state.m_trailPicture = picture;
}

id<MTLTexture> GetCurrentTarget() {
    const Target* const pTarget = s_state.m_attachments.m_pColors[0];
    return pTarget != nullptr && pTarget->m_width == kScreenWidth && pTarget->m_height == kScreenHeight &&
                   PictureSize{static_cast<uint32_t>(pTarget->m_texture.width),
                               static_cast<uint32_t>(pTarget->m_texture.height)} == s_state.m_pictureSize
        ? pTarget->m_texture : nil;
}

void DrawAll(NSString* pFragmentName, NSArray<id<MTLTexture>>* pDestinations, NSArray<id<MTLTexture>>* pSources,
             const void* pConstants, size_t constantsSize, bool isPart, bool isBlended) {
    MTLRenderPassDescriptor* const pass = [MTLRenderPassDescriptor renderPassDescriptor];
    TargetFormats formats{};
    formats.m_sampleCount = 1;
    for (NSUInteger i = 0; i < pDestinations.count; ++i) {
        FinishCopiesFrom(pDestinations[i]);
        pass.colorAttachments[i].texture = pDestinations[i];
        pass.colorAttachments[i].loadAction = isPart || isBlended ? MTLLoadActionLoad : MTLLoadActionDontCare;
        pass.colorAttachments[i].storeAction = MTLStoreActionStore;
        formats.m_colors[i] = pDestinations[i].pixelFormat;
    }
    EndEncoder();
    id<MTLRenderPipelineState> const pipeline = GetHostPipeline(pFragmentName, formats, 0xFFFF, isBlended);
    if (pipeline == nil) {
        return;
    }
    id<MTLRenderCommandEncoder> const encoder = [GetCommands() renderCommandEncoderWithDescriptor:pass];
    encoder.label = pFragmentName;
    [encoder setRenderPipelineState:pipeline];
    for (NSUInteger i = 0; i < pSources.count; ++i) {
        [encoder setFragmentTexture:pSources[i] atIndex:i];
    }
    if (pConstants != nullptr) {
        [encoder setFragmentBytes:pConstants length:constantsSize atIndex:0];
    }
    Cover(encoder, 0.0f);
    [encoder endEncoding];
}

void Draw(NSString* pFragmentName, id<MTLTexture> destination, NSArray<id<MTLTexture>>* pSources, const void* pConstants,
          size_t constantsSize, bool isBlended) {
    DrawAll(pFragmentName, @[destination], pSources, pConstants, constantsSize, false, isBlended);
}

/** In a pass that is open, with the textures and constants of the fragment shaders set. */
static void EncodeTiles(id<MTLRenderCommandEncoder> encoder, const TilePass& tiles, const TargetFormats& formats) {
    [encoder setVertexBytes:tiles.m_pConstants length:tiles.m_constantsSize atIndex:0];
    [encoder setVertexBytes:&tiles.m_grow length:sizeof(tiles.m_grow) atIndex:2];
    [encoder setVertexTexture:tiles.m_tiles atIndex:0];
    for (int kind = 0; kind < kSceneTileKindCount; ++kind) {
        NSString* const pName = tiles.m_fragmentNames[kind];
        id<MTLRenderPipelineState> const pipeline =
            pName != nil ? GetHostPipeline(pName, formats, 0xF, false, tiles.m_pVertexName) : nil;
        if (pipeline != nil) {
            [encoder setRenderPipelineState:pipeline];
            [encoder setVertexBytes:&kind length:sizeof(kind) atIndex:1];
            [encoder drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4
                      instanceCount:tiles.m_tiles.width * tiles.m_tiles.height];
        }
    }
}

void DrawTiles(const TilePass& tiles, id<MTLTexture> destination, NSArray<id<MTLTexture>>* pSources) {
    FinishCopiesFrom(destination);
    EndEncoder();
    MTLRenderPassDescriptor* const pass = [MTLRenderPassDescriptor renderPassDescriptor];
    pass.colorAttachments[0].texture = destination;
    pass.colorAttachments[0].loadAction = MTLLoadActionDontCare;
    pass.colorAttachments[0].storeAction = MTLStoreActionStore;
    TargetFormats formats{};
    formats.m_colors[0] = destination.pixelFormat;
    formats.m_sampleCount = 1;
    id<MTLRenderCommandEncoder> const encoder = [GetCommands() renderCommandEncoderWithDescriptor:pass];
    encoder.label = tiles.m_pVertexName;
    for (NSUInteger i = 0; i < pSources.count; ++i) {
        [encoder setFragmentTexture:pSources[i] atIndex:i];
    }
    [encoder setFragmentBytes:tiles.m_pConstants length:tiles.m_constantsSize atIndex:0];
    EncodeTiles(encoder, tiles, formats);
    [encoder endEncoding];
}

void DropCopy(const Texture& texture) {
    std::vector<LateCopy>& copies = s_state.m_lateCopies;
    copies.erase(std::remove_if(copies.begin(), copies.end(),
                                [&texture](const LateCopy& copy) { return copy.m_pTexture == &texture; }), copies.end());
}

void FinishCopy(Texture& texture) {
    const auto found = std::find_if(s_state.m_lateCopies.begin(), s_state.m_lateCopies.end(),
                                    [&texture](const LateCopy& copy) { return copy.m_pTexture == &texture; });
    if (found == s_state.m_lateCopies.end()) {
        return;
    }
    const LateCopy copy = *found;
    s_state.m_lateCopies.erase(found);
    if (Exchange(texture, copy)) {
        return;
    }
    Draw(copy.m_isDepth ? @"hostCopyDepth" : @"hostCopyColor", texture.m_storage, @[copy.m_source], &copy.m_copy,
         sizeof(copy.m_copy));
}

id<MTLTexture> GetReadable(Texture& texture) {
    for (const LateCopy& copy : s_state.m_lateCopies) {
        const bool isSame = copy.m_source.width == texture.m_storage.width && copy.m_source.height == texture.m_storage.height &&
                            copy.m_source.pixelFormat == texture.m_storage.pixelFormat && !copy.m_isDepth;
        if (copy.m_pTexture == &texture && isSame) {
            return copy.m_source;
        }
    }
    FinishCopy(texture);
    return texture.m_view;
}

void CopyLate(id<MTLTexture> source, Texture& destination) {
    HostCopy copy{};
    copy.m_scale = {static_cast<float>(source.width) / static_cast<float>(destination.m_storage.width),
                    static_cast<float>(source.height) / static_cast<float>(destination.m_storage.height)};
    std::copy_n(destination.m_targetChannels, 4, copy.m_channels);
    DropCopy(destination);
    s_state.m_lateCopies.push_back({&destination, source, copy, false});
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
        if (cornerCount != 0) {
            [encoder setCullMode:MTLCullModeNone];    // the console does not cull rectangles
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
        if (rect.m_top <= 0) {
            FinishTileClears();    // the first tile, or everything
        }
        Attachments drawn{};
        hostRect drawnRect = rect;
        const auto covers = [&rect](const Target& target) {
            return rect.m_left <= 0 && rect.m_top <= 0 && rect.m_right >= static_cast<int32_t>(target.m_width) &&
                   rect.m_bottom >= static_cast<int32_t>(target.m_height);
        };
        const auto limit = [&drawnRect](const Target& target) {
            drawnRect.m_right = std::min(drawnRect.m_right, static_cast<int32_t>(target.m_width));
            drawnRect.m_bottom = std::min(drawnRect.m_bottom, static_cast<int32_t>(target.m_height));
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
        // The masks of the menus clear the depth while a picture is drawn. A new pass for it would store and load all pixels.
        const bool isInPass = s_state.m_encoder != nil && s_state.m_attachments == attachments && colorMask == 0 &&
                              attachments.m_pColors[0] != nullptr && attachments.m_pColors[1] == nullptr;
        if (Target* const pTarget = attachments.m_pDepthStencil; pTarget != nullptr && (clearsDepth || clearsStencil)) {
            if (isInPass && rect.m_top <= 0) {    // no other clear is waiting then
                limit(*pTarget);
                if (clearsDepth && clearsStencil && covers(*pTarget)) {
                    pTarget->m_lateDepth = nil;
                    pTarget->m_clearDepth = depth;    // for RestoreDepth
                    pTarget->m_clearStencil = stencil & 0xFF;
                }
                ClearByDrawing(attachments, drawnRect, 0, clearsDepth, clearsStencil, pColor, depth, stencil);
            } else if (clearsDepth && clearsStencil && covers(*pTarget)) {
                pTarget->m_hasPendingClear = true;
                pTarget->m_lateDepth = nil;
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
            s_state.m_attachments = attachments;    // for GetCurrentTargets, if nothing is drawn after the clear
        }
        if (drawn.m_pColors[0] != nullptr || drawn.m_pDepthStencil != nullptr) {
            s_state.m_tileClears.push_back({drawn, drawnRect, drawn.m_pColors[0] != nullptr ? colorMask : 0, clearsDepth,
                                            clearsStencil, {pColor[0], pColor[1], pColor[2], pColor[3]}, depth, stencil});
            if (!s_state.m_scene.m_isActive && s_state.m_tiledWidth == 0) {
                FinishTileClears();
            }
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
        // All tiles are drawn at once, so the first copy takes the whole picture and the others have nothing left to do.
        const bool isTile = s_state.m_tiledWidth != 0 && pRect != nullptr && pRect->m_left == destinationX &&
                            pRect->m_top == destinationY;
        if (isTile && pRect->m_top > 0) {
            return;
        }
        FinishTileClears();
        // Nothing was drawn since the clear. In a scene only while it is empty: EndScene gives its targets to the effects.
        const bool isCleared = pTarget->m_hasPendingClear && (!s_state.m_scene.m_isActive || s_state.m_scene.m_isEmpty);
        if (!isCleared) {
            FinishClear(pTarget, isDepth);
        }

        id<MTLTexture> const from = pTarget->m_texture;
        id<MTLTexture> const to = pTexture->m_storage;
        if (s_state.m_scene.m_isActive && pTarget->m_width == kScreenWidth && pTarget->m_height == kScreenHeight) {
            (isDepth ? s_state.m_scene.m_depth : s_state.m_scene.m_color) = from;
        }
        // The rectangle has the pixels of the game; both textures can have other ones.
        const int32_t width = static_cast<int32_t>(std::max(pTexture->m_width >> level, 1u));
        const int32_t height = static_cast<int32_t>(std::max(pTexture->m_height >> level, 1u));
        hostRect rect = {0, 0, static_cast<int32_t>(pTarget->m_width), static_cast<int32_t>(pTarget->m_height)};
        if (pRect != nullptr && !isTile) {
            rect = {std::max(pRect->m_left, 0), std::max(pRect->m_top, 0), std::min(pRect->m_right, rect.m_right),
                    std::min(pRect->m_bottom, rect.m_bottom)};
        }
        const float sourceScaleX = static_cast<float>(from.width) / static_cast<float>(pTarget->m_width);
        const float sourceScaleY = static_cast<float>(from.height) / static_cast<float>(pTarget->m_height);
        const float scaleX = static_cast<float>(std::max<NSUInteger>(to.width >> level, 1)) / static_cast<float>(width);
        const float scaleY = static_cast<float>(std::max<NSUInteger>(to.height >> level, 1)) / static_cast<float>(height);
        HostCopy copy{};
        copy.m_scale = {sourceScaleX / scaleX, sourceScaleY / scaleY};
        copy.m_offset = {static_cast<float>(rect.m_left - destinationX) * sourceScaleX,
                         static_cast<float>(rect.m_top - destinationY) * sourceScaleY};
        std::copy_n(pTexture->m_targetChannels, 4, copy.m_channels);
        hostRect area = {std::max(destinationX, 0), std::max(destinationY, 0),
                         std::min(destinationX + rect.m_right - rect.m_left, width),
                         std::min(destinationY + rect.m_bottom - rect.m_top, height)};
        if (area.m_right <= area.m_left || area.m_bottom <= area.m_top) {
            return;
        }
        const bool isWhole = area.m_left == 0 && area.m_top == 0 && area.m_right == width && area.m_bottom == height;
        area = {static_cast<int32_t>(std::lround(static_cast<float>(area.m_left) * scaleX)),
                static_cast<int32_t>(std::lround(static_cast<float>(area.m_top) * scaleY)),
                static_cast<int32_t>(std::lround(static_cast<float>(area.m_right) * scaleX)),
                static_cast<int32_t>(std::lround(static_cast<float>(area.m_bottom) * scaleY))};

        if (isWhole && level == 0) {
            DropCopy(*pTexture);
        } else {
            FinishCopy(*pTexture);
        }
        if (isWhole && !isCleared && to.mipmapLevelCount == 1 && to.textureType == MTLTextureType2D) {
            // The pass goes on: with the same targets, if nobody needs the copy before they change.
            s_state.m_lateCopies.push_back({pTexture, from, copy, isDepth});
            return;
        }
        EndEncoder();
        MTLRenderPassDescriptor* const pass = [MTLRenderPassDescriptor renderPassDescriptor];
        pass.colorAttachments[0].texture = to;
        pass.colorAttachments[0].level = level;
        pass.colorAttachments[0].slice = face;
        pass.colorAttachments[0].loadAction = isWhole ? MTLLoadActionDontCare : MTLLoadActionLoad;
        pass.colorAttachments[0].storeAction = MTLStoreActionStore;
        if (isCleared && isWhole) {
            // As hostCopyColor and hostCopyDepth do it, but the chip only notes the colour.
            float parts[4];
            for (int i = 0; i < 4; ++i) {
                parts[i] = isDepth ? pTarget->m_clearDepth
                                   : copy.m_channels[i] >= 0 ? pTarget->m_clearColor[copy.m_channels[i]] : 0.0f;
            }
            pass.colorAttachments[0].loadAction = MTLLoadActionClear;
            pass.colorAttachments[0].clearColor = MTLClearColorMake(parts[0], parts[1], parts[2], parts[3]);
            [[GetCommands() renderCommandEncoderWithDescriptor:pass] endEncoding];
            return;
        }
        if (isCleared) {
            FinishClear(pTarget, isDepth);
        }
        TargetFormats formats{};
        formats.m_colors[0] = to.pixelFormat;
        formats.m_sampleCount = 1;
        id<MTLRenderPipelineState> const pipeline =
            GetHostPipeline(isDepth ? @"hostCopyDepth" : @"hostCopyColor", formats, 0xF);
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

/** Where the picture is in the window: as large as possible without a change of its shape. */
static hostRect GetShownArea(double width, double height) {
    const double ratio = effects::GetPictureRatio(width / height);
    const double shownWidth = std::min(width, height * ratio);
    const double shownHeight = std::min(height, width / ratio);
    const int32_t left = static_cast<int32_t>(std::lround((width - shownWidth) * 0.5));
    const int32_t top = static_cast<int32_t>(std::lround((height - shownHeight) * 0.5));
    return {left, top, left + static_cast<int32_t>(std::lround(shownWidth)), top + static_cast<int32_t>(std::lround(shownHeight))};
}

/** As the fit kHostFitInside does it. */
metal::ScreenPlace metal::GetScreenPlace(double width, double height) {
    const hostRect area = GetShownArea(width, height);
    const double shownWidth = area.m_right - area.m_left;
    const double shownHeight = area.m_bottom - area.m_top;
    const double scale = std::min(shownWidth / kScreenWidth, shownHeight / kScreenHeight);
    return {area.m_left + (shownWidth - kScreenWidth * scale) * 0.5, area.m_top + (shownHeight - kScreenHeight * scale) * 0.5,
            scale};
}

static void SetGammaRamp(const uint16_t* pRed, const uint16_t* pGreen, const uint16_t* pBlue) {
    constexpr NSUInteger kEntryCount = 256;
    uint16_t entries[kEntryCount][4];
    for (NSUInteger i = 0; i < kEntryCount; ++i) {
        entries[i][0] = pRed[i];
        entries[i][1] = pGreen[i];
        entries[i][2] = pBlue[i];
        entries[i][3] = 0xFFFF;
    }
    // A new texture each time: the graphics chip can still be reading the old one.
    MTLTextureDescriptor* const descriptor =
        [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Unorm width:kEntryCount height:1
                                                       mipmapped:NO];
    s_state.m_gammaRamp = [GetDevice() newTextureWithDescriptor:descriptor];
    [s_state.m_gammaRamp replaceRegion:MTLRegionMake2D(0, 0, kEntryCount, 1) mipmapLevel:0 withBytes:entries
                           bytesPerRow:sizeof(entries)];
}

/** What the console has before the game sets its own: nothing changes. */
static void SetNeutralGammaRamp() {
    uint16_t entries[256];
    for (int i = 0; i < 256; ++i) {
        entries[i] = static_cast<uint16_t>(i * 0x101);
    }
    SetGammaRamp(entries, entries, entries);
}

void hostRenderer_SetGammaRamp(const uint16_t* pRed, const uint16_t* pGreen, const uint16_t* pBlue) {
    std::lock_guard<std::recursive_mutex> lock(s_state.m_mutex);
    @autoreleasepool {
        SetGammaRamp(pRed, pGreen, pBlue);
    }
}

/** The picture, or the one that is generated between the last one and this. */
static void Show(id<MTLTexture> target, id<MTLTexture> picture, const effects::Generated* pGenerated = nullptr) {
    const hostRect area = GetShownArea(static_cast<double>(target.width), static_cast<double>(target.height));
    const float width = static_cast<float>(area.m_right - area.m_left);
    const float height = static_cast<float>(area.m_bottom - area.m_top);
    // The game moves everything by half a pixel of its own; that leaves an edge empty if the pixels are smaller.
    const effects::Fade& fade = effects::GetFade();
    const HostShow show = {{static_cast<float>(area.m_left), static_cast<float>(area.m_top)}, {width, height},
                           {std::floor(static_cast<float>(picture.width) * 0.5f / kScreenWidth),
                            std::floor(static_cast<float>(picture.height) * 0.5f / kScreenHeight)},
                           s_state.m_layerHdr == graphics::kHdrAuto ? s_state.m_headroom.m_now : 0.0f,
                           s_state.m_layerHdr != graphics::kHdrNative ? 0.0f
                               : effects::IsFinished() ? std::max(s_state.m_sceneHeadroom, 1.0f) : 1.0f,
                           fade.m_now, fade.m_made};
    MTLRenderPassDescriptor* const pass = [MTLRenderPassDescriptor renderPassDescriptor];
    pass.colorAttachments[0].texture = target;
    pass.colorAttachments[0].loadAction = MTLLoadActionClear;
    pass.colorAttachments[0].storeAction = MTLStoreActionStore;
    TargetFormats formats{};
    formats.m_colors[0] = target.pixelFormat;
    formats.m_sampleCount = 1;
    id<MTLRenderCommandEncoder> const encoder = [GetCommands() renderCommandEncoderWithDescriptor:pass];
    [encoder setFragmentTexture:picture atIndex:0];
    if (s_state.m_gammaRamp == nil) {
        SetNeutralGammaRamp();
    }
    constexpr NSUInteger kGammaRampTexture = 3;
    [encoder setFragmentTexture:s_state.m_gammaRamp atIndex:kGammaRampTexture];
    constexpr NSUInteger kCoverTexture = 4;
    [encoder setFragmentTexture:fade.m_cover atIndex:kCoverTexture];
    [encoder setFragmentBytes:&show length:sizeof(show) atIndex:0];
    SetArea(encoder, area);
    if (pGenerated != nullptr) {
        [encoder setFragmentTexture:pGenerated->m_now atIndex:1];
        [encoder setFragmentTexture:pGenerated->m_last atIndex:2];
        [encoder setFragmentTexture:pGenerated->m_motion atIndex:5];
        [encoder setFragmentTexture:pGenerated->m_found atIndex:6];
        [encoder setFragmentBytes:&pGenerated->m_constants length:sizeof(pGenerated->m_constants) atIndex:1];
        EncodeTiles(encoder, {@"interpolateTile", {@"interpolateStill", @"interpolateAlike", @"interpolateMixed"},
                              pGenerated->m_tiles, &pGenerated->m_constants, sizeof(pGenerated->m_constants), 0.0f}, formats);
    } else if (id<MTLRenderPipelineState> const pipeline = GetHostPipeline(@"hostShow", formats, 0xF)) {
        [encoder setRenderPipelineState:pipeline];
        Cover(encoder, 0.0f);
    }
    [encoder endEncoding];
}

/** For checks of HDR: the light that the screen gets, white is 1. */
static void SaveShown(id<MTLTexture> picture, uint32_t number, const char* pName,
                      const effects::Generated* pGenerated = nullptr) {
    if (s_state.m_layerHdr == graphics::kHdrOff || GetPictureFolder(number) == nullptr) {
        return;
    }
    MTLTextureDescriptor* const descriptor =
        [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:s_state.m_layer.pixelFormat width:picture.width
                                                          height:picture.height mipmapped:NO];
    descriptor.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
    descriptor.storageMode = MTLStorageModePrivate;
    id<MTLTexture> const shown = [GetDevice() newTextureWithDescriptor:descriptor];
    Show(shown, picture, pGenerated);
    SaveValues(shown, number, pName);
}

/** The lines that the player has chosen, in the shape of the place in the window. Show makes the picture fit there. */
static PictureSize GetChosenSize(PictureSize place) {
    constexpr uint32_t kLines[graphics::kResolutionCount] = {0, 720, 900, 1080, 1440, 2160};
    constexpr uint32_t kLargestWidth = 8192;
    const uint32_t lines = kLines[graphics::Get(graphics::kResolution)];
    if (lines == 0) {
        return place;
    }
    const uint32_t width = static_cast<uint32_t>(std::lround(static_cast<double>(lines) * place.m_width / place.m_height));
    return {std::clamp(width, 1u, kLargestWidth), lines};
}

/** Towards what the screen can show: never above it, because that is cut off, and slowly up, so that nobody sees it. */
static float FollowHeadroom(float shown, const Headroom& screen, float seconds) {
    constexpr float kTime = 0.5f;
    float target = std::min(screen.m_now, GetPeak());
    if (screen.m_reference > 0.0f) {
        target = std::min(target, screen.m_reference);
    }
    target = std::max(target, 1.0f);
    return std::min(shown * std::pow(target / shown, 1.0f - std::exp(-seconds / kTime)), target);
}

static void ForgetTargets(bool (*pIsForgotten)(const Target&)) {
    s_state.m_attachments = {};
    s_state.m_tileClears.clear();
    for (auto entry = s_state.m_targets.begin(); entry != s_state.m_targets.end();) {
        if (!pIsForgotten(entry->second)) {
            ++entry;
            continue;
        }
        if (entry->second.m_pPlain != nullptr) {
            RetireTexture(std::move(entry->second.m_pPlain));
        }
        entry = s_state.m_targets.erase(entry);
    }
}

/** Between two pictures. The format of the targets follows the layer. */
static void UpdateSceneHeadroom() {
    const bool isNative = s_state.m_layerHdr == graphics::kHdrNative;
    const double time = CACurrentMediaTime();
    if (isNative != (s_state.m_sceneHeadroom > 0.0f)) {
        s_state.m_sceneHeadroom = isNative ? 1.0f : 0.0f;
        ForgetTargets([](const Target& target) {
            return (target.m_width == kScreenWidth && target.m_height == kScreenHeight) || target.m_texture.pixelFormat == kLightFormat;
        });
    } else if (isNative) {
        s_state.m_sceneHeadroom = FollowHeadroom(s_state.m_sceneHeadroom, s_state.m_headroom,
                                                 static_cast<float>(time - s_state.m_headroomTime));
    }
    s_state.m_headroomTime = time;
}

/** The next picture gets the size of its place in the window or the chosen one. Everything of the old size goes away. */
static void UpdatePictureSize() {
    if (s_state.m_layer == nil) {
        return;
    }
    const CGSize window = s_state.m_layer.drawableSize;
    const hostRect area = GetShownArea(window.width, window.height);
    constexpr int32_t kLeast = 64;    // MetalFX fails with a few pixels, and nobody sees more in so small a window
    if (area.m_right - area.m_left < kLeast || area.m_bottom - area.m_top < kLeast) {
        return;
    }
    const PictureSize size = GetChosenSize({static_cast<uint32_t>(area.m_right - area.m_left),
                                            static_cast<uint32_t>(area.m_bottom - area.m_top)});
    if (size == s_state.m_pictureSize) {
        return;
    }
    s_state.m_pictureSize = size;
    ForgetTargets([](const Target& target) { return target.m_width == kScreenWidth && target.m_height == kScreenHeight; });
    std::fprintf(stderr, "[metal] pictures of %u x %u pixels\n", size.m_width, size.m_height);
}

/** 0: the screen does not set the pace. */
static double GetShortestPictureTime() {
    const double refreshRate = effects::GetRefreshRate();
    if (graphics::Get(graphics::kVSync) == 0 || refreshRate <= 0.0) {
        return 0.0;
    }
    return (effects::ShowsPairs() && s_state.m_hasScene ? 2.0 : 1.0) / refreshRate;
}

void hostRenderer_Present(D3DResource* pFrontBuffer) {
    std::lock_guard<std::recursive_mutex> lock(s_state.m_mutex);
    @autoreleasepool {
        EndEncoder(false);    // every picture clears the depth before it needs it
        const uint32_t number = ++s_state.m_pictureCount;
        Texture* const pTexture = pFrontBuffer != nullptr ? GetTargetTexture(pFrontBuffer) : nullptr;
        bool isPair = false;
        s_state.m_hasScene = effects::IsKept();
        if (pTexture != nullptr && GetPictureFolder(number) != nullptr) {
            FinishCopy(*pTexture);
        }
        for (auto& [key, target] : s_state.m_targets) {
            if (target.m_lateDepth != nil) {
                target.m_lateDepth = nil;
                target.m_hasPendingClear = true;
            }
        }
        id<MTLTexture> const shown = pTexture != nullptr ? GetReadable(*pTexture) : nil;
        if (pTexture != nullptr && s_state.m_layer != nil) {
            // A generated picture lies between the last one and this one, so it comes first.
            effects::Generated generated{};
            const bool hasGenerated = effects::Interpolate(generated);
            isPair = effects::ShowsPairs() || graphics::Get(graphics::kVSync) != 0;
            if (isPair) {
                const PicturePair pair = BeginPair(s_state.m_layer, hasGenerated, effects::IsKept());
                if (hasGenerated) {
                    Show(pair.m_generated, shown, &generated);
                }
                Show(pair.m_rendered, shown);
            } else {
                FinishPairs();
                const double start = CACurrentMediaTime();
                id<CAMetalDrawable> const drawable = [s_state.m_layer nextDrawable];
                times::AddWait(CACurrentMediaTime() - start);
                if (drawable != nil) {
                    Show(drawable.texture, shown);
                    [GetCommands() presentDrawable:drawable];
                }
            }
            if (hasGenerated) {
                SaveShown(shown, number, "shown_generated", &generated);
            }
            SaveShown(shown, number, "shown");
        }
        if (pTexture != nullptr) {
            DropCopy(*pTexture);    // the game never reads a picture that was shown
        }
        if (pTexture != nullptr) {
            const bool isLight = pTexture->m_storage.pixelFormat == kLightFormat;    // converted, so in the usual order
            SavePicture(isLight ? pTexture->m_view : pTexture->m_storage, number, "picture");
        }
        if (number <= 3 || number % 600 == 0 || IsInList(std::getenv("TT_PICTURES"), number)) {
            std::fprintf(stderr, "[metal] picture %u: %u drawing calls, %u of them left out\n", number,
                         s_state.m_drawCount, s_state.m_skippedCount);
        }
        s_state.m_drawCount = 0;
        s_state.m_skippedCount = 0;
        GetCommands();    // a picture without commands gets a fence too
        const uint32_t fence = s_state.m_fence;
        s_state.m_endedPicture = number;
        Commit();
        times::OnCommitted(number, GetShortestPictureTime());
        if (isPair) {
            ShowPair(fence, number);
        }
        // While a picture is drawn, the game already computes the clothes of the next one, in the oldest of four buffers. The
        // graphics chip reads them without a copy, so it has to be done with the last but two by now.
        WaitUntilFinished(s_state.m_pictureFences[0]);
        s_state.m_pictureFences[0] = s_state.m_pictureFences[1];
        s_state.m_pictureFences[1] = fence;
        UpdatePictureSize();
        UpdateSceneHeadroom();
        effects::BeginPicture();
        times::OnPresented();
    }
}

double hostRenderer_GetHighestFrameRate() {
    const double refreshRate = effects::GetRefreshRate();
    if (effects::ShowsPairs()) {
        // Every second picture on the screen is a generated one, but not in menus and where the scene stands still.
        return s_state.m_hasScene ? refreshRate / 2.0 : refreshRate;
    }
    // The screen sets the pace. The clock is only there for a window that nobody sees, which does not wait for the screen, and
    // must not be slower than it.
    constexpr double kMargin = 1.1;
    return graphics::Get(graphics::kVSync) != 0 ? refreshRate * kMargin : 0.0;
}

uint32_t hostRenderer_GetPictureNumber() {
    return s_state.m_pictureCount;
}

void hostRenderer_ReleaseThread() {}    // Metal takes commands from every thread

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
