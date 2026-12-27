/**
 * metal_effects.mm — anti-aliasing, generated pictures and all effects of the host
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The court is drawn as always, but moved by a part of a pixel that is another one in each
 * picture. At its end the pictures so far are put together, by MetalFX or by a shader. That needs the movement of each
 * pixel, see scene_shaders.metal; the modern motion blur and the generated pictures use the same movement.
 *
 * Before that the scene gets its ambient occlusion and the light of the air. The reflections are pictures that the shaders of
 * the floor and the table read, so they are made before the court is drawn, from the last picture. DrawLens is the end:
 * depth of field, bloom, exposure and colours, all with more than 8 bits up to the last step.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/metal_effects.hpp"

#include <TargetConditionals.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <numeric>
#include <utility>


#include "platform/apple/graphics_settings.hpp"
#include "platform/apple/host_shader_types.h"
#include "platform/apple/metal_objects.hpp"
#include "platform/apple/smaa_tables.hpp"
#include "rage/time_manager.hpp"

#if __has_include(<MetalFX/MetalFX.h>)
#define TT_HAS_METALFX 1
#import <MetalFX/MetalFX.h>
#else
#define TT_HAS_METALFX 0
#endif

namespace metal::effects {

namespace {

constexpr int kGroupSize = 8;    // of the kernels, in both directions
constexpr int kMaxBloomLevels = 8;
constexpr int kDistanceLevels = 4;    // kOcclusionLevels of the shader

/** A picture that is made from the last ones. */
struct Temporal {
    int            m_current = 0;    // of the pairs
    bool           m_hasHistory = false, m_triedScaler = false;
    bool           m_isMakingScaler = false, m_isScalerNew = false;
    id<MTLTexture> m_history[2], m_historyDepth[2], m_lock[2];
    id             m_scaler;         // of MetalFX
    id<MTLTexture> m_edges, m_weights, m_smooth;    // of FXAA and SMAA
};

/** What it is made from. All textures have the size m_from. */
struct TemporalInput {
    id<MTLTexture> m_color, m_depth, m_motion, m_lastDepth, m_unsteady;
    PictureSize    m_from, m_to;
};

/** What stays from picture to picture. */
struct State {
    bool     m_isInScene = false;
    bool     m_hasMotion = false;        // of this picture
    bool     m_hasSolids = false;        // this picture shows more than a movie or a menu
    bool     m_isKept = false;           // KeepPicture was called for this picture
    bool     m_isFinished = false;       // so was DrawLens
    bool     m_isLensKept = false;       // DrawLens has already drawn the picture that KeepPicture keeps
    uint32_t m_lensDrawCount = 0;        // of drawing calls, when it was on the target of the game
    Fade     m_fade{};
    uint32_t m_lastFade = 0;             // the picture of m_fade
    bool     m_hasVelocities = false;    // of this picture
    bool     m_isCut = true;
    uint32_t m_picture = 1;              // the one that is drawn now
    uint32_t m_lastScene = 0, m_lastKept = 0;
    uint32_t m_sceneCount = 0;           // for the jitter
    Camera   m_camera{}, m_lastCamera{};
    float    m_jitter[2] = {};

    PictureSize    m_sceneSize{}, m_pictureSize{};
    id<MTLTexture> m_velocity, m_velocityDepth;
    id<MTLTexture> m_motion, m_depth, m_lastDepth, m_unsteady;    // pixels of the scene
    id<MTLTexture> m_lastMotion;                                  // of the last picture
    Temporal       m_court, m_mirror;
    SceneTiles m_tiles{};
    uint32_t   m_tilesPicture = 0;                              // the one that they are of
    id<MTLTexture> m_tileMovements, m_tileLimits, m_tileBreaks;
    id<MTLTexture> m_tileBlurs, m_tileSpans;                    // see sceneTileNeighbors
    id<MTLTexture> m_blurred;
    id<MTLTexture> m_half[2], m_lens;
    id<MTLTexture> m_bloom[kMaxBloomLevels];
    id<MTLTexture> m_kept[2];
    id<MTLTexture> m_found;                         // the movement through each pixel of it, and the share of the later picture

    id<MTLTexture> m_occlusion, m_air, m_lit;       // half the size of the scene; m_lit all of it
    id<MTLTexture> m_noisyOcclusion;                // before the mean of sixteen pixels
    id<MTLTexture> m_distances;                     // for the occlusion
    id<MTLTexture> m_distanceLevels[kDistanceLevels];
    id<MTLTexture> m_airSums;
    id<MTLTexture> m_finished;                      // the court without loss, for DrawLens
    id<MTLTexture> m_exposure[2], m_neutral;
    int            m_currentExposure = 0;
    bool           m_hasExposure = false;
    id<MTLTexture> m_lastColor;                     // of the last picture, half the size
    id<MTLTexture> m_firstBloom;                    // m_bloom[0] or m_lastColor
    uint32_t       m_lastColorPicture = 0;
    id<MTLTexture> m_mirrored, m_mirroredDepth;     // the mirrored scenes of the floor and the table
    id<MTLTexture> m_reflection, m_reflectionBlur, m_reflectionDepth, m_reflectionLastDepth, m_reflectionMotion;
    id<MTLTexture> m_reflectionUnsteady, m_reflectionResult;
    id<MTLTexture> m_faces;
    Face           m_faceSides[kFaces];
    float          m_probe[3] = {};
    uint32_t       m_facesDrawn = 0;                // one bit for each
    id<MTLTexture> m_menuBlur[4];
    id<MTLTexture> m_smaaAreas, m_smaaLengths;
};

/** Never destroyed: at the end of the program MetalFX cannot take its objects back any more. */
State& s_state = *new State;

std::atomic<int> s_refreshRate{60};
std::atomic<float> s_largestHeadroom{1.0f};

bool IsSetTo(graphics::Setting setting, int value) {
    return graphics::Get(setting) == value;
}

/** The anti-aliasing that needs several pictures, each of them moved by a part of a pixel. */
bool IsTemporal() {
    return IsSetTo(graphics::kAntiAliasing, graphics::kAntiAliasingTemporal) ||
           IsSetTo(graphics::kAntiAliasing, graphics::kAntiAliasingMetalFx);
}

bool NeedsMotion() {
    return IsTemporal() || ShowsPairs() || IsSetTo(graphics::kMotionBlur, graphics::kEffectModern) ||
           GetSceneHeadroom() > 0.0f;    // it needs to know where the ball is
}

/** Pixels of the scene for a pixel of the picture. */
float GetRenderScale() {
    if (!IsSetTo(graphics::kAntiAliasing, graphics::kAntiAliasingMetalFx)) {
        return 1.0f;
    }
    constexpr float kScales[graphics::kUpscalingCount] = {1.0f, 0.67f, 0.58f, 0.5f};
    return kScales[graphics::Get(graphics::kUpscaling)];
}

/** Makes it if there is none of this size yet. */
/** For what kernels and MetalFX write. The graphics chip compresses only textures without it, so large ones are drawn. */
constexpr MTLTextureUsage kWritten = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;

id<MTLTexture> Prepare(id<MTLTexture> __strong& texture, MTLPixelFormat format, uint32_t width, uint32_t height,
                       MTLTextureUsage usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget) {
    width = std::max(width, 1u);
    height = std::max(height, 1u);
    if (texture == nil || texture.width != width || texture.height != height || texture.pixelFormat != format ||
        texture.usage != usage) {
        MTLTextureDescriptor* const descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format
                                                                                                    width:width
                                                                                                   height:height
                                                                                                mipmapped:NO];
        descriptor.storageMode = MTLStorageModePrivate;
        descriptor.usage = usage;
        texture = [GetDevice() newTextureWithDescriptor:descriptor];
    }
    return texture;
}

void Run(NSString* pKernelName, std::initializer_list<id<MTLTexture>> textures, const void* pConstants, size_t constantsSize,
         PictureSize size, uint32_t depth = 1) {
    id<MTLComputePipelineState> const pipeline = GetHostKernel(pKernelName);
    if (pipeline == nil) {
        return;
    }
    id<MTLComputeCommandEncoder> const encoder = [GetCommands() computeCommandEncoder];
    encoder.label = pKernelName;
    [encoder setComputePipelineState:pipeline];
    NSUInteger index = 0;
    for (id<MTLTexture> const texture : textures) {
        [encoder setTexture:texture atIndex:index++];
    }
    if (pConstants != nullptr) {
        [encoder setBytes:pConstants length:constantsSize atIndex:0];
    }
    [encoder dispatchThreadgroups:MTLSizeMake((size.m_width + kGroupSize - 1) / kGroupSize,
                                              (size.m_height + kGroupSize - 1) / kGroupSize, depth)
            threadsPerThreadgroup:MTLSizeMake(kGroupSize, kGroupSize, 1)];
    [encoder endEncoding];
}

simd_float4x4 ToMatrix(const float (&rows)[4][4]) {
    simd_float4x4 matrix;
    for (int i = 0; i < 4; ++i) {
        matrix.columns[i] = simd_make_float4(rows[i][0], rows[i][1], rows[i][2], rows[i][3]);
    }
    return matrix;
}

/** The camera has jumped: nothing of the last picture is of use. */
bool IsCut(const Camera& now, const Camera& last) {
    constexpr float kLongestWay = 1.0f;         // metres in one picture
    constexpr float kLargestTurn = 0.9f;        // cosine
    constexpr float kLargestZoom = 5.0f;        // degrees
    float way = 0.0f;
    float cosine = 0.0f;
    for (int i = 0; i < 3; ++i) {
        const float difference = now.m_position[i] - last.m_position[i];
        way += difference * difference;
        cosine += now.m_direction[i] * last.m_direction[i];
    }
    return way > kLongestWay * kLongestWay || cosine < kLargestTurn ||
           std::fabs(now.m_fieldOfView - last.m_fieldOfView) > kLargestZoom;
}

float GetHalton(uint32_t index, uint32_t base) {
    float value = 0.0f;
    float weight = 1.0f;
    for (; index != 0; index /= base) {
        weight /= static_cast<float>(base);
        value += weight * static_cast<float>(index % base);
    }
    return value - 0.5f;
}

/** How far each pixel of the scene has moved since the last picture. */
void ComputeMotion(id<MTLTexture> depth) {
    const PictureSize size = s_state.m_sceneSize;
    std::swap(s_state.m_motion, s_state.m_lastMotion);
    if (!s_state.m_hasVelocities) {
        const VelocityPass pass = {kHostMovingObjects,
                                   Prepare(s_state.m_velocity, MTLPixelFormatRGBA16Float, size.m_width, size.m_height),
                                   Prepare(s_state.m_velocityDepth, MTLPixelFormatDepth32Float, size.m_width, size.m_height,
                                           MTLTextureUsageRenderTarget), 0.0f};
        SetVelocityPass(&pass);
        ClearVelocities();
        SetVelocityPass(nullptr);
    }
    FinishVelocities();
    EndEncoder();
    const Camera& now = s_state.m_camera;
    const Camera& last = s_state.m_isCut ? now : s_state.m_lastCamera;
    SceneMotion constants{};
    constants.m_reprojection = simd_mul(ToMatrix(last.m_viewProjection), simd_inverse(ToMatrix(now.m_viewProjection)));
    constants.m_extent = {static_cast<float>(size.m_width), static_cast<float>(size.m_height)};
    constants.m_jitter = {s_state.m_jitter[0], s_state.m_jitter[1]};
    constants.m_halfPixel = {1.0f / static_cast<float>(kScreenWidth), -1.0f / static_cast<float>(kScreenHeight)};
    constants.m_depthScale = now.m_depthScale;
    constants.m_depthOffset = now.m_depthOffset;
    Prepare(s_state.m_motion, MTLPixelFormatRG16Float, size.m_width, size.m_height);
    Prepare(s_state.m_depth, MTLPixelFormatR32Float, size.m_width, size.m_height);
    Prepare(s_state.m_lastDepth, MTLPixelFormatR32Float, size.m_width, size.m_height);
    Prepare(s_state.m_unsteady, MTLPixelFormatR8Unorm, size.m_width, size.m_height);
    DrawAll(@"sceneMotion", @[s_state.m_motion, s_state.m_depth, s_state.m_lastDepth, s_state.m_unsteady],
            @[depth, s_state.m_velocity], &constants, sizeof(constants));
    s_state.m_hasMotion = true;
}

#if TT_HAS_METALFX
/** In another thread: it takes 0.1 s, and the first mirror comes in the middle of a fade. */
void MakeScaler(Temporal& temporal, MTLFXTemporalScalerDescriptor* descriptor) {
    temporal.m_isMakingScaler = true;
    Temporal* const pTemporal = &temporal;    // a part of s_state
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        id<MTLFXTemporalScaler> const scaler = [descriptor newTemporalScalerWithDevice:GetDevice()];
        std::fprintf(stderr, "[metal] MetalFX: %lu x %lu to %lu x %lu%s\n", static_cast<unsigned long>(descriptor.inputWidth),
                     static_cast<unsigned long>(descriptor.inputHeight), static_cast<unsigned long>(descriptor.outputWidth),
                     static_cast<unsigned long>(descriptor.outputHeight), scaler == nil ? " is not possible" : "");
        std::lock_guard<std::recursive_mutex> lock(GetMutex());
        pTemporal->m_scaler = scaler;
        pTemporal->m_triedScaler = scaler == nil;
        pTemporal->m_isScalerNew = true;
        pTemporal->m_isMakingScaler = false;
    });
}
#endif

/** Whether the scaler of MetalFX fits. If not, it is made, if that is possible. */
bool PrepareScaler(Temporal& temporal, PictureSize from, PictureSize to, MTLPixelFormat colorFormat) {
#if TT_HAS_METALFX
    id<MTLFXTemporalScaler> const scaler = temporal.m_scaler;
    if (scaler == nil || scaler.inputWidth != from.m_width || scaler.inputHeight != from.m_height ||
        scaler.outputWidth != to.m_width || scaler.outputHeight != to.m_height ||
        scaler.colorTextureFormat != colorFormat) {
        if (temporal.m_triedScaler || temporal.m_isMakingScaler) {
            return false;
        }
        MTLFXTemporalScalerDescriptor* const descriptor = [MTLFXTemporalScalerDescriptor new];
        descriptor.inputWidth = from.m_width;
        descriptor.inputHeight = from.m_height;
        descriptor.outputWidth = to.m_width;
        descriptor.outputHeight = to.m_height;
        descriptor.colorTextureFormat = colorFormat;
        descriptor.depthTextureFormat = MTLPixelFormatR32Float;
        descriptor.motionTextureFormat = MTLPixelFormatRG16Float;
        descriptor.outputTextureFormat = MTLPixelFormatRGBA16Float;
        descriptor.requiresSynchronousInitialization = YES;
        if (@available(macOS 14.4, iOS 17.4, *)) {
            descriptor.reactiveMaskTextureEnabled = YES;
            descriptor.reactiveMaskTextureFormat = MTLPixelFormatR8Unorm;
        }
        MakeScaler(temporal, descriptor);
        return false;
    }
    return true;
#else
    (void)temporal;
    (void)from;
    (void)to;
    (void)colorFormat;
    return false;
#endif
}

/** Null if MetalFX cannot do it, or not yet. */
id<MTLTexture> Scale(Temporal& temporal, const TemporalInput& input, bool isReset) {
#if TT_HAS_METALFX
    const PictureSize from = input.m_from;
    const PictureSize to = input.m_to;
    id<MTLTexture> const color = input.m_color;
    if (!PrepareScaler(temporal, from, to, color.pixelFormat)) {
        return nil;
    }
    id<MTLFXTemporalScaler> const scaler = temporal.m_scaler;
    isReset = isReset || temporal.m_isScalerNew;
    temporal.m_isScalerNew = false;
    id<MTLTexture> const result =
        Prepare(temporal.m_history[0], MTLPixelFormatRGBA16Float, to.m_width, to.m_height, kWritten);
    scaler.colorTexture = color;
    scaler.depthTexture = input.m_depth;
    scaler.motionTexture = input.m_motion;
    scaler.outputTexture = result;
    if (@available(macOS 14.4, iOS 17.4, *)) {
        scaler.reactiveMaskTexture = input.m_unsteady;
    }
    scaler.inputContentWidth = from.m_width;
    scaler.inputContentHeight = from.m_height;
    scaler.jitterOffsetX = s_state.m_jitter[0];
    scaler.jitterOffsetY = s_state.m_jitter[1];
    scaler.motionVectorScaleX = 1.0f;
    scaler.motionVectorScaleY = 1.0f;
    scaler.depthReversed = NO;
    scaler.reset = isReset;
    [scaler encodeToCommandBuffer:GetCommands()];
    return result;
#else
    (void)temporal;
    (void)input;
    (void)isReset;
    return nil;
#endif
}

/** With the shader from LibertyRecomp. Only for a scene of the size of the picture. */
id<MTLTexture> Accumulate(Temporal& temporal, const TemporalInput& input, bool isReset) {
    const PictureSize size = input.m_from;
    const int last = temporal.m_current;
    const int next = 1 - last;
    for (int i = 0; i < 2; ++i) {
        Prepare(temporal.m_history[i], MTLPixelFormatRGBA16Float, size.m_width, size.m_height, kWritten);
        Prepare(temporal.m_historyDepth[i], MTLPixelFormatR32Float, size.m_width, size.m_height, kWritten);
        Prepare(temporal.m_lock[i], MTLPixelFormatR8Unorm, size.m_width, size.m_height, kWritten);
    }
    LibertyTemporal constants{};
    constants.m_extent = {size.m_width, size.m_height};
    constants.m_jitter = {s_state.m_jitter[0], s_state.m_jitter[1]};
    constants.m_historyWeight = 0.9f;
    constants.m_near = s_state.m_camera.m_near;
    constants.m_far = s_state.m_camera.m_far;
    constants.m_isReset = isReset ? 1 : 0;
    Run(@"libertyTemporal", {input.m_color, input.m_depth, input.m_motion, input.m_unsteady, temporal.m_history[last],
                             temporal.m_historyDepth[last], temporal.m_history[next], temporal.m_historyDepth[next],
                             input.m_lastDepth, temporal.m_lock[last], temporal.m_lock[next]},
        &constants, sizeof(constants), size);
    temporal.m_current = next;
    return temporal.m_history[next];
}

id<MTLTexture> MakeTable(MTLPixelFormat format, uint32_t width, uint32_t height, const uint8_t* pBytes, uint32_t rowSize) {
    MTLTextureDescriptor* const descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format
                                                                                                width:width
                                                                                               height:height
                                                                                            mipmapped:NO];
    id<MTLTexture> const table = [GetDevice() newTextureWithDescriptor:descriptor];
    [table replaceRegion:MTLRegionMake2D(0, 0, width, height) mipmapLevel:0 withBytes:pBytes bytesPerRow:rowSize];
    return table;
}

/** With FXAA or SMAA 1x. Needs neither the last pictures nor the movement. */
id<MTLTexture> SmoothEdges(Temporal& temporal, const TemporalInput& input) {
    const PictureSize size = input.m_from;
    const simd_float2 extent = {static_cast<float>(size.m_width), static_cast<float>(size.m_height)};
    const Camera& camera = s_state.m_camera;
    const SceneEdges constants = {1.0f / extent, extent, camera.m_depthScale, camera.m_depthOffset};
    const auto draw = [&](NSString* pName, id<MTLTexture> __strong& result, MTLPixelFormat format, NSArray<id<MTLTexture>>* pFrom) {
        Draw(pName, Prepare(result, format, size.m_width, size.m_height), pFrom, &constants, sizeof(constants));
    };
    if (IsSetTo(graphics::kAntiAliasing, graphics::kAntiAliasingFxaa)) {
        draw(@"libertyFxaa", temporal.m_smooth, MTLPixelFormatRGBA16Float, @[input.m_color]);
        return temporal.m_smooth;
    }
    if (s_state.m_smaaAreas == nil) {
        s_state.m_smaaAreas =
            MakeTable(MTLPixelFormatRG8Unorm, kSmaaAreaWidth, kSmaaAreaHeight, kSmaaAreas, kSmaaAreaWidth * 2);
        s_state.m_smaaLengths =
            MakeTable(MTLPixelFormatR8Unorm, kSmaaLengthWidth, kSmaaLengthHeight, kSmaaLengths, kSmaaLengthWidth);
    }
    draw(@"smaaEdges", temporal.m_edges, MTLPixelFormatRG8Unorm, @[input.m_color, input.m_depth]);
    draw(@"smaaWeights", temporal.m_weights, MTLPixelFormatRGBA8Unorm,
         @[temporal.m_edges, s_state.m_smaaAreas, s_state.m_smaaLengths]);
    draw(@"smaaBlend", temporal.m_smooth, MTLPixelFormatRGBA16Float, @[input.m_color, temporal.m_weights]);
    return temporal.m_smooth;
}

/** With the anti-aliasing of the settings. The same picture if it can do nothing. */
id<MTLTexture> Smooth(Temporal& temporal, const TemporalInput& input) {
    if (!IsTemporal()) {
        temporal.m_hasHistory = false;
        return IsSetTo(graphics::kAntiAliasing, graphics::kAntiAliasingOff) ? input.m_color : SmoothEdges(temporal, input);
    }
    const bool isReset = s_state.m_isCut || !temporal.m_hasHistory;
    temporal.m_hasHistory = true;
    id<MTLTexture> const result = IsSetTo(graphics::kAntiAliasing, graphics::kAntiAliasingMetalFx)
        ? Scale(temporal, input, isReset) : nil;
    if (result != nil || temporal.m_isMakingScaler) {
        return result != nil ? result : input.m_color;
    }
    // The shader has no other size for its result; a smaller picture then stays without smooth edges.
    return input.m_from == input.m_to ? Accumulate(temporal, input, isReset) : input.m_color;
}

/** The movements of this picture in tiles, once for the motion blur and the generated picture. */
void FindTiles() {
    if (s_state.m_tilesPicture == s_state.m_picture) {
        return;
    }
    id<MTLComputePipelineState> const pipeline = GetHostKernel(@"sceneTiles");
    if (pipeline == nil) {
        return;
    }
    s_state.m_tilesPicture = s_state.m_picture;
    const PictureSize size = s_state.m_sceneSize;
    SceneTiles& tiles = s_state.m_tiles;
    tiles.m_motionExtent = {static_cast<float>(size.m_width), static_cast<float>(size.m_height)};
    tiles.m_halfShutter = 0.25f;    // open for half of the time
    tiles.m_tileSize = static_cast<int>(std::max(size.m_height / 36, 8u));
    const uint32_t tileSize = static_cast<uint32_t>(tiles.m_tileSize);
    const PictureSize count = {(size.m_width + tileSize - 1) / tileSize, (size.m_height + tileSize - 1) / tileSize};
    const auto prepare = [&count](id<MTLTexture> __strong& texture, MTLPixelFormat format) {
        return Prepare(texture, format, count.m_width, count.m_height, kWritten);
    };
    EndEncoder();
    id<MTLComputeCommandEncoder> const encoder = [GetCommands() computeCommandEncoder];
    encoder.label = @"sceneTiles";
    [encoder setComputePipelineState:pipeline];
    [encoder setTexture:s_state.m_motion atIndex:0];
    [encoder setTexture:prepare(s_state.m_tileMovements, MTLPixelFormatRGBA16Float) atIndex:1];
    [encoder setTexture:prepare(s_state.m_tileLimits, MTLPixelFormatRGBA16Float) atIndex:2];
    [encoder setTexture:prepare(s_state.m_tileBreaks, MTLPixelFormatR16Float) atIndex:3];
    [encoder setBytes:&tiles length:sizeof(tiles) atIndex:0];
    [encoder setThreadgroupMemoryLength:sizeof(SceneMovements) * kGroupSize * kGroupSize atIndex:0];
    [encoder dispatchThreadgroups:MTLSizeMake(count.m_width, count.m_height, 1)
            threadsPerThreadgroup:MTLSizeMake(kGroupSize, kGroupSize, 1)];
    [encoder endEncoding];
    Run(@"sceneTileNeighbors", {s_state.m_tileMovements, s_state.m_tileLimits, s_state.m_tileBreaks,
                                prepare(s_state.m_tileBlurs, MTLPixelFormatRGBA16Float),
                                prepare(s_state.m_tileSpans, MTLPixelFormatRGBA16Float)}, &tiles, sizeof(tiles), count);
}

id<MTLTexture> BlurMotion(id<MTLTexture> color) {
    FindTiles();
    const PictureSize size = s_state.m_pictureSize;
    SceneBlur constants{};
    constants.m_motionExtent = s_state.m_tiles.m_motionExtent;
    constants.m_extent = {static_cast<float>(size.m_width), static_cast<float>(size.m_height)};
    constants.m_halfShutter = s_state.m_tiles.m_halfShutter;
    constants.m_depthScale = s_state.m_camera.m_depthScale;
    constants.m_depthOffset = s_state.m_camera.m_depthOffset;
    constants.m_tileSize = s_state.m_tiles.m_tileSize;
    DrawTiles({@"sceneBlurTile", {@"sceneBlurStill", @"sceneBlurAlike", @"sceneBlurMixed"}, s_state.m_tileBlurs, &constants,
               sizeof(constants), 0.0f},
              Prepare(s_state.m_blurred, MTLPixelFormatRGBA16Float, size.m_width, size.m_height),
              @[color, s_state.m_depth, s_state.m_motion, s_state.m_tileBlurs]);
    return s_state.m_blurred;
}

id<MTLTexture> BlurDepth(id<MTLTexture> color, id<MTLTexture> depth, const Camera& camera, const DepthOfField& depthOfField) {
    const uint32_t width = static_cast<uint32_t>(color.width);
    const uint32_t height = static_cast<uint32_t>(color.height);
    const LibertyDepthOfField constants = {{static_cast<float>(width), static_cast<float>(height)},
                                           depthOfField.m_focus, depthOfField.m_inverseRange, depthOfField.m_largest,
                                           camera.m_depthScale, camera.m_depthOffset};
    for (id<MTLTexture> __strong& half : s_state.m_half) {
        Prepare(half, MTLPixelFormatRGBA16Float, (width + 1) / 2, (height + 1) / 2);
    }
    Prepare(s_state.m_lens, MTLPixelFormatRGBA16Float, width, height);
    Draw(@"libertyDepthOfFieldGather", s_state.m_half[0], @[color, depth], &constants, sizeof(constants));
    Draw(@"libertyDepthOfFieldTent", s_state.m_half[1], @[s_state.m_half[0]], &constants, sizeof(constants));
    Draw(@"libertyDepthOfFieldCombine", s_state.m_lens, @[color, depth, s_state.m_half[1]], &constants, sizeof(constants));
    return s_state.m_lens;
}

/** Half the size of the last level each time, with the filter of LibertyRecomp. Returns the count. */
int ShrinkPicture(id<MTLTexture> color, id<MTLTexture> __strong* pLevels, int levelLimit, id<MTLTexture> first = nil) {
    uint32_t width = static_cast<uint32_t>(color.width);
    uint32_t height = static_cast<uint32_t>(color.height);
    for (int i = 0; i < levelLimit; ++i) {
        width = (width + 1) / 2;
        height = (height + 1) / 2;
        if (std::min(width, height) < 2) {
            return i;
        }
        if (i == 0 && first != nil) {
            continue;
        }
        Prepare(pLevels[i], MTLPixelFormatRGBA16Float, width, height);
        const LibertyBloom constants = {{1.0f / static_cast<float>(width), 1.0f / static_cast<float>(height)}, 0.0f};
        Draw(i == 0 ? @"libertyBloomDownScene" : @"libertyBloomDown", pLevels[i], @[i == 0 ? color : i == 1 && first != nil ? first : pLevels[i - 1]],
             &constants, sizeof(constants));
    }
    return levelLimit;
}

/** Back to the first level. coarseMix: how much of the smaller level each one gets. */
void WidenPicture(id<MTLTexture> __strong* pLevels, int levelCount, float coarseMix) {
    for (int i = levelCount - 2; i >= 0; --i) {
        const LibertyBloom constants = {{1.0f / static_cast<float>(pLevels[i].width),
                                         1.0f / static_cast<float>(pLevels[i].height)}, coarseMix};
        Draw(@"libertyBloomUp", pLevels[i], @[pLevels[i + 1]], &constants, sizeof(constants), true);
    }
}

/**
 * Light that the lens scatters, in m_bloom[0]; returns how much of it the picture gets. The plan of the sizes is that of
 * LibertyRecomp, photoreal_bloom.mm.
 */
float DrawBloom(id<MTLTexture> color, bool isScene) {
    constexpr float kScatter = 0.04f;      // part of the light, for a picture of 1080 lines
    constexpr float kCoarseMix = 0.5f;
    constexpr float kCoarsestHeight = 16.0f;
    const float height = static_cast<float>(color.height);
    const int wanted = static_cast<int>(std::lround(std::log2(height / kCoarsestHeight)));
    // The reflections have the first level already, without the depth of field, which nobody sees in the bloom.
    const bool isShared = isScene && s_state.m_lastColorPicture == s_state.m_picture;
    s_state.m_firstBloom = isShared ? s_state.m_lastColor : nil;
    const int levelCount = ShrinkPicture(color, s_state.m_bloom, std::clamp(wanted, 2, kMaxBloomLevels), s_state.m_firstBloom);
    if (!isShared) {
        s_state.m_firstBloom = s_state.m_bloom[0];
    }
    // sceneFinish itself puts the second level on the first one.
    WidenPicture(s_state.m_bloom + 1, levelCount - 1, kCoarseMix);
    // More lines have more levels, and each of them takes its part of the light.
    return levelCount > 0 ? std::clamp(kScatter * std::pow(kCoarseMix, -std::log2(height / 1080.0f)), 0.0f, 1.0f) : 0.0f;
}

simd_float4 ToVector(const float (&values)[3], float last = 0.0f) {
    return {values[0], values[1], values[2], last};
}

constexpr simd_float2 kHalfPixel = {1.0f / static_cast<float>(kScreenWidth), -1.0f / static_cast<float>(kScreenHeight)};

/** For noise that the anti-aliasing takes away again; without it the noise has to stand still. */
float GetPhase() {
    return IsTemporal() ? static_cast<float>(s_state.m_picture % 32) : 0.0f;
}

constexpr uint32_t kAirWidth = 160;
constexpr uint32_t kAirHeight = 90;
constexpr uint32_t kAirDepth = 64;

id<MTLTexture> MakeVoxels() {
    MTLTextureDescriptor* const descriptor = [MTLTextureDescriptor new];
    descriptor.textureType = MTLTextureType3D;
    descriptor.pixelFormat = MTLPixelFormatRGBA16Float;
    descriptor.width = kAirWidth;
    descriptor.height = kAirHeight;
    descriptor.depth = kAirDepth;
    descriptor.storageMode = MTLStorageModePrivate;
    descriptor.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
    return [GetDevice() newTextureWithDescriptor:descriptor];
}

/** The distances in half the size of the scene, with smaller levels, for the ambient occlusion. */
void PrepareDistances(const PictureSize& half) {
    if (s_state.m_distances != nil && s_state.m_distances.width == half.m_width && s_state.m_distances.height == half.m_height) {
        return;
    }
    MTLTextureDescriptor* const descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
                                                                                               width:half.m_width
                                                                                              height:half.m_height
                                                                                           mipmapped:YES];
    descriptor.mipmapLevelCount = kDistanceLevels;
    descriptor.storageMode = MTLStorageModePrivate;
    descriptor.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
    s_state.m_distances = [GetDevice() newTextureWithDescriptor:descriptor];
    for (NSUInteger i = 0; i < kDistanceLevels; ++i) {
        s_state.m_distanceLevels[i] = [s_state.m_distances newTextureViewWithPixelFormat:MTLPixelFormatR32Float
                                                                             textureType:MTLTextureType2D
                                                                                  levels:NSMakeRange(i, 1)
                                                                                  slices:NSMakeRange(0, 1)];
    }
}

/** The scene with ambient occlusion and the light of the air. */
id<MTLTexture> LightScene(id<MTLTexture> color, const Air* pAir) {
    const bool hasOcclusion = graphics::Get(graphics::kAmbientOcclusion) != 0;
    // With native HDR this is also where colours that no screen can show are removed.
    const bool isHdr = GetSceneHeadroom() > 0.0f;
    if (!hasOcclusion && pAir == nullptr && !isHdr) {
        return color;
    }
    const PictureSize size = s_state.m_sceneSize;
    const PictureSize half = {(size.m_width + 1) / 2, (size.m_height + 1) / 2};
    const Camera& camera = s_state.m_camera;
    const simd_float2 extent = {static_cast<float>(size.m_width), static_cast<float>(size.m_height)};
    Prepare(s_state.m_occlusion, MTLPixelFormatR8Unorm, half.m_width, half.m_height, kWritten);
    Prepare(s_state.m_air, MTLPixelFormatRGBA16Float, half.m_width, half.m_height, kWritten);
    Prepare(s_state.m_lit, MTLPixelFormatRGBA16Float, size.m_width, size.m_height);
    if (hasOcclusion) {
        constexpr float kHalfDegree = 3.14159265f / 360.0f;
        constexpr float kGolden = 0.61803399f;
        const float tangent = std::tan(camera.m_fieldOfView * kHalfDegree);
        LibertyOcclusion constants{};
        constants.m_extent = extent;
        constants.m_tangents = {tangent * camera.m_aspectRatio, tangent};
        constants.m_depthScale = camera.m_depthScale;
        constants.m_depthOffset = camera.m_depthOffset;
        constants.m_radius = 1.0f;
        constants.m_strength = 1.2f;
        constants.m_farthest = 40.0f;
        constants.m_phase = GetPhase() * kGolden;
        PrepareDistances(half);
        Prepare(s_state.m_noisyOcclusion, MTLPixelFormatR8Unorm, half.m_width, half.m_height, kWritten);
        id<MTLTexture> __strong* const pLevels = s_state.m_distanceLevels;
        Run(@"libertyOcclusionDepth", {s_state.m_depth, pLevels[0], pLevels[1], pLevels[2], pLevels[3]}, &constants,
            sizeof(constants), half);
        Run(@"libertyOcclusion", {s_state.m_distances, s_state.m_noisyOcclusion}, &constants, sizeof(constants), half);
        Run(@"libertyOcclusionBlur", {s_state.m_noisyOcclusion, s_state.m_distances, s_state.m_occlusion}, nullptr, 0, half);
    }
    if (pAir != nullptr) {
        SceneAir constants{};
        constants.m_toWorld = simd_inverse(ToMatrix(camera.m_viewProjection));
        constants.m_camera = ToVector(camera.m_position);
        constants.m_fog = ToVector(pAir->m_fog, pAir->m_density);
        constants.m_extent = extent;
        constants.m_halfPixel = kHalfPixel;
        constants.m_depthScale = camera.m_depthScale;
        constants.m_depthOffset = camera.m_depthOffset;
        constants.m_fogStart = pAir->m_fogStart;
        constants.m_fogHeight = pAir->m_fogHeight;
        constants.m_time = pAir->m_time;
        constants.m_lampGain = isHdr ? std::min(3.0f * (GetSceneHeadroom() - 1.0f), 18.0f) : 0.0f;
        constants.m_shaftCount = std::min(pAir->m_shaftCount, kMaxShafts);
        for (int i = 0; i < constants.m_shaftCount; ++i) {
            const Shaft& from = pAir->m_pShafts[i];
            constants.m_shafts[i] = {ToVector(from.m_position, from.m_length), ToVector(from.m_axis, from.m_falloff),
                                     ToVector(from.m_right), ToVector(from.m_up),
                                     {from.m_near[0], from.m_near[1], from.m_far[0], from.m_far[1]},
                                     ToVector(from.m_color, from.m_hasCorners ? 1.0f : 0.0f), {from.m_dust, 0.0f, 0.0f, 0.0f}};
        }
        constants.m_glowCount = std::min(pAir->m_glowCount, kMaxGlows);
        for (int i = 0; i < constants.m_glowCount; ++i) {
            const Glow& from = pAir->m_pGlows[i];
            const simd_float4 a = ToVector(from.m_a, from.m_size);
            const simd_float4 b = ToVector(from.m_b);
            const float radius = simd_distance(a.xyz, b.xyz) * 0.5f + from.m_size;
            constants.m_glows[i] = {a, simd_make_float4(b.xyz, radius * radius), ToVector(from.m_color)};
        }
        static_assert(sizeof(SceneAir) <= 4096, "more needs a buffer");
        if (s_state.m_airSums == nil) {
            s_state.m_airSums = MakeVoxels();
        }
        Run(@"sceneAirSum", {s_state.m_airSums}, &constants, sizeof(constants), {kAirWidth, kAirHeight});
        Run(@"sceneAir", {s_state.m_depth, s_state.m_airSums, s_state.m_air, color}, &constants, sizeof(constants), half);
    }
    const SceneCompose constants = {camera.m_depthScale, camera.m_depthOffset, hasOcclusion ? 1 : 0, pAir != nullptr ? 1 : 0,
                                    isHdr ? 1.1f : 0.0f};
    Draw(@"sceneCompose", s_state.m_lit, @[color, s_state.m_depth, s_state.m_occlusion, s_state.m_air, s_state.m_velocity],
         &constants, sizeof(constants));
    return s_state.m_lit;
}

/** Between two pictures of a movie or a menu there is nothing to find. */
bool IsKeepingPictures() {
    return ShowsPairs() && s_state.m_hasMotion && s_state.m_hasSolids;
}

/** For the next generated picture. */
id<MTLTexture> GetKept() {
    return s_state.m_kept[s_state.m_picture % 2];
}

id<MTLTexture> PrepareKept(uint32_t width, uint32_t height) {
    return Prepare(s_state.m_kept[s_state.m_picture % 2], MTLPixelFormatRGBA16Float, width, height,
                   MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget);
}

/** One pixel with the factor for the light of the picture. */
id<MTLTexture> GetExposure(id<MTLTexture> color) {
    if (graphics::Get(graphics::kEyeAdaptation) == 0) {
        s_state.m_hasExposure = false;
        if (s_state.m_neutral == nil) {
            MTLTextureDescriptor* const descriptor =
                [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float width:1 height:1 mipmapped:NO];
            constexpr float kNeutral = 1.0f;
            s_state.m_neutral = [GetDevice() newTextureWithDescriptor:descriptor];
            [s_state.m_neutral replaceRegion:MTLRegionMake2D(0, 0, 1, 1) mipmapLevel:0 withBytes:&kNeutral
                                 bytesPerRow:sizeof(kNeutral)];
        }
        return s_state.m_neutral;
    }
    constexpr float kSeconds = 0.9f;
    const int last = s_state.m_currentExposure;
    const int next = 1 - last;
    for (id<MTLTexture> __strong& exposure : s_state.m_exposure) {
        Prepare(exposure, MTLPixelFormatR32Float, 1, 1, kWritten);
    }
    const SceneExposure constants = {1.0f - std::exp(-g_timeManager.m_realFrameTime / kSeconds), s_state.m_hasExposure ? 0 : 1};
    Run(@"sceneExposure", {color, s_state.m_exposure[last], s_state.m_exposure[next]}, &constants, sizeof(constants), {1, 1});
    s_state.m_currentExposure = next;
    s_state.m_hasExposure = true;
    return s_state.m_exposure[next];
}

}  // namespace

// ── What the system and the settings allow ───────────────────────────────────────────────────────────────────────────

bool SupportsScaler() {
#if TT_HAS_METALFX
    static const bool s_isSupported = [] {
        id<MTLDevice> const device = GetDevice();
        return device != nil && [MTLFXTemporalScalerDescriptor supportsDevice:device];
    }();
    return s_isSupported;
#else
    return false;
#endif
}

bool SupportsHdr() {
    constexpr float kLeast = 1.2f;
    return s_largestHeadroom > kLeast;
}

void SetLargestHeadroom(float headroom) {
    s_largestHeadroom = headroom;
}

void SetRefreshRate(int refreshRate) {
    s_refreshRate = refreshRate;
}

int GetRefreshRate() {
    const int rate = s_refreshRate;
    return rate > 0 ? rate : 60;
}

double GetPictureRatio(double windowRatio) {
    switch (graphics::Get(graphics::kAspectRatio)) {
    case graphics::kAspect16To9:  return 16.0 / 9.0;
    case graphics::kAspect16To10: return 16.0 / 10.0;
    case graphics::kAspect21To9:  return 21.0 / 9.0;
    case graphics::kAspect4To3:   return 4.0 / 3.0;
    default:                      return std::clamp(windowRatio, 1.0, 4.0);    // more would be of no use for the camera
    }
}

float GetCurrentRatio() {
    const PictureSize size = GetPictureSize();
    return static_cast<float>(size.m_width) / static_cast<float>(size.m_height);
}

void SetFit(hostPictureFit fit) {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    metal::SetFit(fit);
}

// ── The scene ────────────────────────────────────────────────────────────────────────────────────────────────────────

void BeginScene(const Camera& camera) {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    @autoreleasepool {
        const PictureSize picture = GetPictureSize();
        const float scale = GetRenderScale();
        const PictureSize scene = {
            std::max(static_cast<uint32_t>(std::lround(static_cast<float>(picture.m_width) * scale)), 1u),
            std::max(static_cast<uint32_t>(std::lround(static_cast<float>(picture.m_height) * scale)), 1u)};
        if (!(scene == s_state.m_sceneSize) || !(picture == s_state.m_pictureSize)) {
            s_state.m_sceneSize = scene;
            s_state.m_pictureSize = picture;
            for (Temporal* const pTemporal : {&s_state.m_court, &s_state.m_mirror}) {
                pTemporal->m_hasHistory = pTemporal->m_triedScaler = false;
            }
            s_state.m_lastKept = 0;
        }
        s_state.m_isInScene = true;
        s_state.m_hasMotion = s_state.m_hasVelocities = s_state.m_isKept = false;
        s_state.m_lastCamera = s_state.m_camera;
        s_state.m_camera = camera;
        s_state.m_isCut = s_state.m_lastScene + 1 != s_state.m_picture || IsCut(camera, s_state.m_lastCamera);

        s_state.m_jitter[0] = s_state.m_jitter[1] = 0.0f;
        if (IsTemporal()) {
            const uint32_t phaseCount = std::clamp(static_cast<uint32_t>(std::ceil(8.0f / (scale * scale))), 8u, 64u);
            const uint32_t index = s_state.m_sceneCount++ % phaseCount + 1;
            s_state.m_jitter[0] = GetHalton(index, 2);
            s_state.m_jitter[1] = GetHalton(index, 3);
        }
        metal::BeginScene(scene, s_state.m_jitter[0], s_state.m_jitter[1]);
    }
}

void KeepFace(int number, const Face& face, const float (&position)[3], float depthScale, float depthOffset) {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    @autoreleasepool {
        id<MTLTexture> color = nil;
        id<MTLTexture> depth = nil;
        if (!GetCurrentTargets(color, depth)) {
            return;
        }
        const NSUInteger size = color.width;
        if (s_state.m_faces == nil || s_state.m_faces.width != size) {
            MTLTextureDescriptor* const descriptor = [MTLTextureDescriptor new];
            descriptor.textureType = MTLTextureType2DArray;
            descriptor.pixelFormat = MTLPixelFormatRGBA16Float;
            descriptor.width = descriptor.height = size;
            descriptor.arrayLength = kFaces;
            descriptor.storageMode = MTLStorageModePrivate;
            descriptor.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
            s_state.m_faces = [GetDevice() newTextureWithDescriptor:descriptor];
            s_state.m_facesDrawn = 0;
        }
        static_assert(kFaces == kFaceCount, "the count in the shaders");
        SceneKeepFace constants{};
        constants.m_extent = {static_cast<float>(size), static_cast<float>(color.height)};
        constants.m_depthScale = depthScale;
        constants.m_depthOffset = depthOffset;
        constants.m_face = number;
        Run(@"sceneKeepFace", {color, depth, s_state.m_faces}, &constants, sizeof(constants),
            {static_cast<uint32_t>(size), static_cast<uint32_t>(size)});
        s_state.m_faceSides[number] = face;
        std::copy_n(position, 3, s_state.m_probe);
        s_state.m_facesDrawn |= 1u << number;
    }
}

bool HasFaces() {
    return s_state.m_facesDrawn == (1u << kFaces) - 1;
}

/** The constants for all shaders of the reflections. */
static LibertyReflection GetReflectionConstants(PictureSize size, const Mirror& table) {
    const Camera& now = s_state.m_camera;
    const Camera& last = s_state.m_isCut ? now : s_state.m_lastCamera;
    LibertyReflection constants{};
    constants.m_viewProjection = ToMatrix(now.m_viewProjection);
    constants.m_toWorld = simd_inverse(constants.m_viewProjection);
    constants.m_lastViewProjection = ToMatrix(last.m_viewProjection);
    constants.m_camera = ToVector(now.m_position);
    constants.m_direction = ToVector(now.m_direction);
    constants.m_table = {table.m_height, table.m_width, table.m_length, 0.0f};
    constants.m_extent = {static_cast<float>(size.m_width), static_cast<float>(size.m_height)};
    constants.m_halfPixel = kHalfPixel;
    constants.m_jitter = {s_state.m_jitter[0], s_state.m_jitter[1]};
    constants.m_depthScale = now.m_depthScale;
    constants.m_depthOffset = now.m_depthOffset;
    constants.m_phase = GetPhase();
    return constants;
}

void KeepMirrored(bool isFloor, const Mirror& table) {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    @autoreleasepool {
        id<MTLTexture> color = nil;
        id<MTLTexture> depth = nil;
        if (!s_state.m_isInScene || !GetCurrentTargets(color, depth)) {
            return;
        }
        const PictureSize size = {static_cast<uint32_t>(color.width), static_cast<uint32_t>(color.height)};
        LibertyReflection constants = GetReflectionConstants(size, table);
        constants.m_isFloor = isFloor ? 1 : 0;
        Prepare(s_state.m_mirrored, color.pixelFormat, size.m_width, size.m_height);
        Prepare(s_state.m_mirroredDepth, MTLPixelFormatR32Float, size.m_width, size.m_height);
        DrawAll(@"libertyKeepMirrored", @[s_state.m_mirrored, s_state.m_mirroredDepth], @[color, depth], &constants,
                sizeof(constants), !isFloor);
    }
}

void DrawReflections(D3DResource* pFloor, D3DResource* pTable, const Mirror& table, float floorBrightness,
                     float tableBrightness) {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    @autoreleasepool {
        EndMirroredScenes();
        const auto replace = [pFloor, pTable](id<MTLTexture> picture) {
            for (D3DResource* const pTexture : {pFloor, pTable}) {
                if (Texture* const pTarget = GetTargetTexture(pTexture)) {
                    Replace(*pTarget, picture);
                }
            }
        };
        if (!s_state.m_isInScene || s_state.m_mirrored == nil || (floorBrightness <= 0.0f && tableBrightness <= 0.0f)) {
            s_state.m_mirror.m_hasHistory = false;
            replace(nil);
            return;
        }
        // The rays need more time than the mirrored scene. MetalFX makes the whole size from half of it. More lines than
        // these cannot be seen in what is blurred, but the anti-aliasing would need as long as that of the court.
        constexpr uint32_t kMostLines = 1080;
        const PictureSize scene = s_state.m_sceneSize;
        const uint32_t lines = std::min(scene.m_height, kMostLines);
        const PictureSize full = {std::max(scene.m_width * lines / scene.m_height, 1u), lines};
        const bool usesFaces = IsSetTo(graphics::kReflections, graphics::kReflectionsCube) && HasFaces();
        const bool usesImage = IsSetTo(graphics::kReflections, graphics::kReflectionsScreen) &&
                               s_state.m_lastColorPicture + 1 == s_state.m_picture && s_state.m_depth != nil;
        const bool isHalf = !IsSetTo(graphics::kReflections, graphics::kReflectionsOriginal) &&
                            IsSetTo(graphics::kAntiAliasing, graphics::kAntiAliasingMetalFx);
        const PictureSize size = isHalf ? PictureSize{(full.m_width + 1) / 2, (full.m_height + 1) / 2} : full;
        const auto prepare = [size](id<MTLTexture> __strong& texture, MTLPixelFormat format) {
            return Prepare(texture, format, size.m_width, size.m_height, kWritten);
        };
        LibertyReflection constants = GetReflectionConstants(size, table);
        const Camera& last = s_state.m_lastCamera;
        constants.m_imageDepthScale = last.m_depthScale;
        constants.m_imageDepthOffset = last.m_depthOffset;
        constants.m_probe = ToVector(s_state.m_probe);
        constants.m_brightness = {floorBrightness, tableBrightness};
        constants.m_source = usesFaces ? kReflectionFaces : usesImage ? kReflectionImage : kReflectionMirrored;
        for (int i = 0; i < kFaces; ++i) {
            const Face& face = s_state.m_faceSides[i];
            constants.m_faces[i] = {ToVector(face.m_right), ToVector(face.m_up), ToVector(face.m_forward)};
        }
        // Each way needs only its own source, but the shader has a place for all of them.
        id<MTLTexture> const image = usesImage ? s_state.m_lastColor : s_state.m_mirrored;
        id<MTLTexture> const imageDepth = usesImage ? s_state.m_depth : s_state.m_mirroredDepth;
        Run(@"libertyReflection", {s_state.m_mirrored, s_state.m_mirroredDepth, image, imageDepth, s_state.m_faces,
                                   prepare(s_state.m_reflection, MTLPixelFormatRGBA16Float),
                                   prepare(s_state.m_reflectionBlur, MTLPixelFormatR16Float),
                                   prepare(s_state.m_reflectionDepth, MTLPixelFormatR32Float),
                                   prepare(s_state.m_reflectionLastDepth, MTLPixelFormatR32Float),
                                   prepare(s_state.m_reflectionMotion, MTLPixelFormatRG16Float),
                                   prepare(s_state.m_reflectionUnsteady, MTLPixelFormatR8Unorm)},
            &constants, sizeof(constants), size);
        const SceneReflectionBlur blur = {constants.m_extent, constants.m_phase};
        Run(@"sceneReflectionBlur", {s_state.m_reflection, s_state.m_reflectionBlur,
                                     prepare(s_state.m_reflectionResult, MTLPixelFormatRGBA16Float)}, &blur, sizeof(blur), size);
        replace(Smooth(s_state.m_mirror, {s_state.m_reflectionResult, s_state.m_reflectionDepth, s_state.m_reflectionMotion,
                                          s_state.m_reflectionLastDepth, s_state.m_reflectionUnsteady, size, full}));
    }
}

void EndScene(D3DResource* pCourt, const Air* pAir) {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    @autoreleasepool {
        if (!s_state.m_isInScene) {
            return;
        }
        s_state.m_isInScene = false;
        id<MTLTexture> color = nil;
        id<MTLTexture> depth = nil;
        bool isEmpty = false;
        metal::EndScene(color, depth, s_state.m_hasSolids, isEmpty);
        if (color == nil || depth == nil) {
            s_state.m_court.m_hasHistory = false;
            return;
        }
        if (isEmpty && pAir == nullptr) {
            // A menu over a movie or a still picture: every effect would give back the one colour that the scene has. The next
            // scene begins as after a cut, but with its scaler ready.
            s_state.m_court.m_hasHistory = false;
            if (IsSetTo(graphics::kAntiAliasing, graphics::kAntiAliasingMetalFx)) {
                const bool isLit = graphics::Get(graphics::kAmbientOcclusion) != 0 || GetSceneHeadroom() > 0.0f;
                PrepareScaler(s_state.m_court, s_state.m_sceneSize, s_state.m_pictureSize,
                              isLit ? MTLPixelFormatRGBA16Float : color.pixelFormat);
            }
            RestoreDepth(depth, true);
            return;
        }
        s_state.m_lastScene = s_state.m_picture;
        ComputeMotion(depth);

        if (GetSceneHeadroom() > 0.0f) {
            SaveValues(color, "court");
        }
        id<MTLTexture> const source = color;
        color = LightScene(color, pAir);
        id<MTLTexture> result = Smooth(s_state.m_court, {color, s_state.m_depth, s_state.m_motion, s_state.m_lastDepth,
                                                         s_state.m_unsteady, s_state.m_sceneSize, s_state.m_pictureSize});
        if (IsSetTo(graphics::kMotionBlur, graphics::kEffectModern) && !s_state.m_isCut) {
            result = BlurMotion(result);
        }
        if (IsSetTo(graphics::kReflections, graphics::kReflectionsScreen)) {
            ShrinkPicture(result, &s_state.m_lastColor, 1);
            s_state.m_lastColorPicture = s_state.m_picture;
        }
        s_state.m_finished = result;
        if (result != source) {
            if (Texture* const pTexture = GetTargetTexture(pCourt)) {
                CopyLate(result, *pTexture);    // DrawLens draws over it, if the game goes that way
            }
        }
        RestoreDepth(depth, isEmpty);
    }
}

void SetSteady(bool isSteady) {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    metal::SetSteady(isSteady);
}

bool BeginVelocities(hostMovingThings things, float blurScale) {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    if (!s_state.m_isInScene || !NeedsMotion()) {
        return false;
    }
    @autoreleasepool {
        const PictureSize size = s_state.m_sceneSize;
        const VelocityPass pass = {things,
                                   Prepare(s_state.m_velocity, MTLPixelFormatRGBA16Float, size.m_width, size.m_height),
                                   Prepare(s_state.m_velocityDepth, MTLPixelFormatDepth32Float, size.m_width, size.m_height,
                                           MTLTextureUsageRenderTarget),
                                   0.5f / blurScale};
        SetVelocityPass(&pass);
        if (!s_state.m_hasVelocities) {
            ClearVelocities();
            s_state.m_hasVelocities = true;
        }
    }
    return true;
}

void SetCloth(const void* pCloth, int vertexCount, const float (&now)[4][4], const float (&last)[4][4]) {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    metal::SetCloth(pCloth, static_cast<uint32_t>(vertexCount), {ToMatrix(now), ToMatrix(last), {}, {}, 0});
}

void EndVelocities() {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    SetVelocityPass(nullptr);
}

void SetHairBehind(bool isBehind) {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    metal::SetHairBehind(isBehind);
}

void DrawLens(D3DResource* pCourt, D3DResource* pDepth, const Camera& camera, const DepthOfField* pDepthOfField,
              bool hasBloom, const Grading& grading) {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    @autoreleasepool {
        Texture* const pColorTexture = GetTargetTexture(pCourt);
        Texture* const pDepthTexture = GetTargetTexture(pDepth);
        if (pColorTexture == nullptr || pDepthTexture == nullptr) {
            return;
        }
        EndEncoder();
        const bool isScene = s_state.m_finished != nil;
        id<MTLTexture> result = std::exchange(s_state.m_finished, nil);
        if (result == nil) {
            // The view has the colours in their order. It cannot be read while the texture is written, so this is a copy.
            FinishCopy(*pColorTexture);
            id<MTLTexture> const view = pColorTexture->m_view;
            result = Prepare(s_state.m_blurred, MTLPixelFormatRGBA16Float, static_cast<uint32_t>(view.width),
                             static_cast<uint32_t>(view.height));
            HostCopy copy{};
            copy.m_scale = {1.0f, 1.0f};
            std::iota(copy.m_channels, copy.m_channels + 4, 0);
            Draw(@"hostCopyColor", result, @[view], &copy, sizeof(copy));
        }
        if (pDepthOfField != nullptr) {
            if (!isScene) {
                FinishCopy(*pDepthTexture);
            }
            result = BlurDepth(result, isScene ? s_state.m_depth : pDepthTexture->m_view, camera, *pDepthOfField);
        }
        SceneFinish constants{};
        std::copy_n(pColorTexture->m_targetChannels, 4, constants.m_channels);
        constants.m_colorCorrect = ToVector(grading.m_colorCorrect, grading.m_contrast);
        constants.m_constAdd = ToVector(grading.m_constAdd, grading.m_saturation);
        constants.m_bloom = hasBloom ? DrawBloom(result, isScene) : 0.0f;
        constants.m_sepia = graphics::Get(graphics::kSepia) != 0 ? 0.9f : 0.0f;
        constants.m_radialBlur = isScene && graphics::Get(graphics::kRadialBlur) != 0 ? 0.12f : 0.0f;
        constants.m_fringe = isScene && graphics::Get(graphics::kChromaticAberration) != 0 ? 0.008f : 0.0f;
        constants.m_noise = static_cast<float>(s_state.m_picture % 64);
        constants.m_headroom = GetSceneHeadroom();
        s_state.m_isFinished = true;
        id<MTLTexture> const exposure = GetExposure(result);
        id<MTLTexture> destination = pColorTexture->m_storage;
        DropCopy(*pColorTexture);
        s_state.m_isLensKept = IsKeepingPictures() && pColorTexture->m_width == kScreenWidth && pColorTexture->m_height == kScreenHeight;
        if (s_state.m_isLensKept) {
            destination = PrepareKept(static_cast<uint32_t>(destination.width), static_cast<uint32_t>(destination.height));
            std::iota(constants.m_channels, constants.m_channels + 4, 0);
        }
        const bool isBlooming = constants.m_bloom > 0.0f;
        Draw(@"sceneFinish", destination, @[result, isBlooming ? s_state.m_firstBloom : result, exposure,
                                            isBlooming ? s_state.m_bloom[1] : result], &constants, sizeof(constants));
        if (s_state.m_isLensKept) {
            CopyLate(destination, *pColorTexture);
        }
    }
}

void BeginFinished(D3DResource* pCourt) {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    @autoreleasepool {
        if (Texture* const pTexture = GetTargetTexture(pCourt); pTexture != nullptr && s_state.m_isLensKept) {
            Replace(*pTexture, GetKept());
        }
        CoverNextPass();
    }
}

void EndFinished(D3DResource* pCourt, D3DResource* pDepth) {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    if (Texture* const pTexture = GetTargetTexture(pCourt)) {
        Replace(*pTexture, nil);
    }
    if (Texture* const pTexture = GetTargetTexture(pDepth)) {
        DropCopy(*pTexture);
    }
    s_state.m_lensDrawCount = GetDrawCount();
}

void BeginTrail(D3DResource* pPicture) {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    if (Texture* const pTexture = GetTargetTexture(pPicture)) {
        SetTrailPicture(GetReadable(*pTexture));
    }
}

void EndTrail() {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    SetTrailPicture(nil);
}

void BeginMenuBlur(D3DResource* pPicture, D3DResource* pBlurred) {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    @autoreleasepool {
        Texture* const pSource = GetTargetTexture(pPicture);
        Texture* const pTarget = GetTargetTexture(pBlurred);
        if (pSource == nullptr || pTarget == nullptr) {
            return;
        }
        FinishCopy(*pSource);
        EndEncoder();
        constexpr float kCoarseMix = 0.75f;
        const int wanted = static_cast<int>(std::lround(std::log2(static_cast<double>(pSource->m_view.height) / 90.0)));
        const int count = ShrinkPicture(pSource->m_view, s_state.m_menuBlur, std::clamp(wanted, 2, 4));
        WidenPicture(s_state.m_menuBlur, count, kCoarseMix);
        Replace(*pTarget, s_state.m_menuBlur[0]);
    }
}

void EndMenuBlur(D3DResource* pBlurred) {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    if (Texture* const pTarget = GetTargetTexture(pBlurred)) {
        Replace(*pTarget, nil);
    }
}

// ── Generated pictures ───────────────────────────────────────────────────────────────────────────────────────────────

bool ShowsPairs() {
    constexpr int kLowestRate = 100;
    return graphics::Get(graphics::kFrameGeneration) != 0 && s_refreshRate >= kLowestRate;
}

void KeepPicture() {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    if (!IsKeepingPictures()) {
        return;
    }
    @autoreleasepool {
        id<MTLTexture> const target = GetCurrentTarget();
        if (target == nil) {
            return;
        }
        s_state.m_isKept = true;
        if (s_state.m_isLensKept && s_state.m_lensDrawCount == GetDrawCount()) {
            return;    // nothing was drawn on it since
        }
        id<MTLTexture> const kept = PrepareKept(static_cast<uint32_t>(target.width), static_cast<uint32_t>(target.height));
        HostCopy copy{};
        copy.m_scale = {1.0f, 1.0f};
        for (int i = 0; i < 4; ++i) {
            copy.m_channels[i] = i;
        }
        Draw(@"hostCopyColor", kept, @[target], &copy, sizeof(copy));
    }
}

void CoverPicture() {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    s_state.m_isKept = false;
}

void FadePicture(D3DResource* pCover, uint32_t color) {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    Texture* const pTexture = pCover != nullptr ? GetTargetTexture(pCover) : nullptr;
    const bool isSecond = s_state.m_lastFade == s_state.m_picture;
    const simd_float4 now = simd_make_float4(static_cast<float>(color >> 16 & 0xFF), static_cast<float>(color >> 8 & 0xFF),
                                             static_cast<float>(color & 0xFF), static_cast<float>(color >> 24)) / 255.0f;
    if (isSecond || (pCover != nullptr && pTexture == nullptr) || now.w >= 1.0f) {
        s_state.m_isKept = false;
    }
    if (pTexture != nullptr) {
        FinishCopy(*pTexture);
    }
    id<MTLTexture> const cover = pTexture != nullptr ? pTexture->m_view : nil;
    const bool goesOn = s_state.m_lastFade + 1 == s_state.m_picture && s_state.m_fade.m_cover == cover;
    s_state.m_fade = {now, goesOn ? (s_state.m_fade.m_now + now) * 0.5f : now, cover};
    s_state.m_lastFade = s_state.m_picture;
}

const Fade& GetFade() {
    static const Fade s_none{};
    return s_state.m_lastFade == s_state.m_picture ? s_state.m_fade : s_none;
}

bool IsKept() {
    return s_state.m_isKept;
}

void BeginPicture() {
    ++s_state.m_picture;
    s_state.m_hasMotion = s_state.m_hasSolids = s_state.m_isKept = s_state.m_isFinished = s_state.m_isLensKept = false;
    s_state.m_finished = nil;
}

bool IsFinished() {
    return s_state.m_isFinished;
}

bool Interpolate(Generated& generated) {
    if (!s_state.m_isKept) {
        return false;
    }
    const uint32_t picture = s_state.m_picture;
    const bool isReset = s_state.m_isCut || s_state.m_lastKept + 1 != picture;
    s_state.m_lastKept = picture;
    id<MTLTexture> const now = s_state.m_kept[picture % 2];
    id<MTLTexture> const last = s_state.m_kept[(picture + 1) % 2];
    id<MTLTexture> const motion = s_state.m_motion;
    id<MTLTexture> const lastMotion = s_state.m_lastMotion;
    if (isReset || last == nil || last.width != now.width || last.height != now.height || lastMotion == nil ||
        lastMotion.width != motion.width || lastMotion.height != motion.height) {
        return false;
    }
    FindTiles();
    const PictureSize size = s_state.m_sceneSize;
    const SceneTiles& tiles = s_state.m_tiles;
    // A pixel at the edge of a tile also needs those beside it.
    DrawTiles({@"interpolateTile", {nil, nil, @"interpolateSearch"}, s_state.m_tileSpans, &tiles, sizeof(tiles), 2.0f},
              Prepare(s_state.m_found, MTLPixelFormatRGBA16Float, size.m_width, size.m_height),
              @[now, last, motion, lastMotion, s_state.m_tileSpans]);
    generated = {now, last, motion, s_state.m_found, s_state.m_tileSpans, tiles};
    return true;
}

}  // namespace metal::effects

#endif  // TT_PLATFORM_APPLE
