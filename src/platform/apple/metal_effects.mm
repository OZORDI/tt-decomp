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

#import <QuartzCore/CABase.h>

#include "platform/apple/graphics_settings.hpp"
#include "platform/apple/host_shader_types.h"
#include "platform/apple/metal_objects.hpp"

// The simulator has no MetalFX.
#if !TARGET_OS_SIMULATOR && __has_include(<MetalFX/MetalFX.h>)
#define TT_HAS_METALFX 1
#import <MetalFX/MetalFX.h>
#else
#define TT_HAS_METALFX 0
#endif

namespace metal::effects {

namespace {

constexpr int kGroupSize = 8;    // of the kernels, in both directions
constexpr int kMaxBloomLevels = 8;

/** A picture that is made from the last ones. */
struct Temporal {
    int            m_current = 0;    // of the pairs
    bool           m_hasHistory = false, m_triedScaler = false;
    id<MTLTexture> m_history[2], m_historyDepth[2], m_lock[2];
    id             m_scaler;         // of MetalFX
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
    Temporal       m_court, m_mirror;
    id<MTLTexture> m_tiles, m_neighbors, m_blurred;
    id<MTLTexture> m_half[2], m_lens;
    id<MTLTexture> m_bloom[kMaxBloomLevels];
    id<MTLTexture> m_kept[2], m_generated;

    id<MTLTexture> m_occlusion, m_air, m_lit;       // half the size of the scene; m_lit all of it
    id<MTLTexture> m_airVoxels, m_airSums;
    id<MTLTexture> m_finished;                      // the court without loss, for DrawLens
    id<MTLTexture> m_exposure[2], m_neutral;
    int            m_currentExposure = 0;
    bool           m_hasExposure = false;
    id<MTLTexture> m_lastColor;                     // of the last picture, half the size
    uint32_t       m_lastColorPicture = 0;
    id<MTLTexture> m_mirrored, m_mirroredDepth;     // the mirrored scenes of the floor and the table
    id<MTLTexture> m_reflection, m_reflectionBlur, m_reflectionDepth, m_reflectionLastDepth, m_reflectionMotion;
    id<MTLTexture> m_reflectionUnsteady, m_reflectionResult;
    id<MTLTexture> m_faces;
    Face           m_faceSides[kFaces];
    float          m_probe[3] = {};
    uint32_t       m_facesDrawn = 0;                // one bit for each
    id<MTLTexture> m_menuBlur[4];

    bool     m_hasGenerated = false;     // for this picture
    double   m_lastTime = 0.0, m_pictureTime = 1.0 / 60.0;    // between this picture and the last one

    // See CheckSpeed. Times in seconds.
    bool     m_isPaused = false, m_isCostKnown = false;
    uint32_t m_pause = 0;                // pictures that it lasts at least
    uint32_t m_nextPause = 0;
    uint32_t m_checkCount = 0;           // pictures since the start of the check
    double   m_checkTime = 0.0, m_checkWorkTime = 0.0;
    double   m_workTime = 0.0;           // for a picture together with a generated one
    double   m_cost = 0.0;               // the part of the generated one

    bool m_triedInterpolator = false;
    id   m_interpolator;    // of MetalFX
};

/** Never destroyed: at the end of the program MetalFX cannot take its objects back any more. */
State& s_state = *new State;

std::atomic<int> s_refreshRate{60};
std::atomic<float> s_largestHeadroom{1.0f};

bool IsSetTo(graphics::Setting setting, int value) {
    return graphics::Get(setting) == value;
}

bool HasAntiAliasing() {
    return !IsSetTo(graphics::kAntiAliasing, graphics::kAntiAliasingOff);
}

bool NeedsMotion() {
    return HasAntiAliasing() || ShowsPairs() || IsSetTo(graphics::kMotionBlur, graphics::kEffectModern);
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
id<MTLTexture> Prepare(id<MTLTexture> __strong& texture, MTLPixelFormat format, uint32_t width, uint32_t height,
                       MTLTextureUsage usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite |
                                               MTLTextureUsageRenderTarget) {
    width = std::max(width, 1u);
    height = std::max(height, 1u);
    if (texture == nil || texture.width != width || texture.height != height || texture.pixelFormat != format) {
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
    Run(@"sceneMotion", {depth, s_state.m_velocity,
                         Prepare(s_state.m_motion, MTLPixelFormatRG16Float, size.m_width, size.m_height),
                         Prepare(s_state.m_depth, MTLPixelFormatR32Float, size.m_width, size.m_height),
                         Prepare(s_state.m_lastDepth, MTLPixelFormatR32Float, size.m_width, size.m_height),
                         Prepare(s_state.m_unsteady, MTLPixelFormatR8Unorm, size.m_width, size.m_height)},
        &constants, sizeof(constants), size);
    s_state.m_hasMotion = true;
}

/** Null if MetalFX cannot do it. */
id<MTLTexture> Scale(Temporal& temporal, const TemporalInput& input, bool isReset) {
#if TT_HAS_METALFX
    const PictureSize from = input.m_from;
    const PictureSize to = input.m_to;
    id<MTLTexture> const color = input.m_color;
    id<MTLFXTemporalScaler> scaler = temporal.m_scaler;
    if (scaler == nil || scaler.inputWidth != from.m_width || scaler.inputHeight != from.m_height ||
        scaler.outputWidth != to.m_width || scaler.outputHeight != to.m_height ||
        scaler.colorTextureFormat != color.pixelFormat) {
        if (temporal.m_triedScaler) {
            return nil;
        }
        MTLFXTemporalScalerDescriptor* const descriptor = [MTLFXTemporalScalerDescriptor new];
        descriptor.inputWidth = from.m_width;
        descriptor.inputHeight = from.m_height;
        descriptor.outputWidth = to.m_width;
        descriptor.outputHeight = to.m_height;
        descriptor.colorTextureFormat = color.pixelFormat;
        descriptor.depthTextureFormat = MTLPixelFormatR32Float;
        descriptor.motionTextureFormat = MTLPixelFormatRG16Float;
        descriptor.outputTextureFormat = MTLPixelFormatRGBA16Float;
        descriptor.requiresSynchronousInitialization = YES;
        if (@available(macOS 14.4, iOS 17.4, *)) {
            descriptor.reactiveMaskTextureEnabled = YES;
            descriptor.reactiveMaskTextureFormat = MTLPixelFormatR8Unorm;
        }
        scaler = [descriptor newTemporalScalerWithDevice:GetDevice()];
        temporal.m_scaler = scaler;
        isReset = true;
        std::fprintf(stderr, "[metal] MetalFX: %u x %u to %u x %u%s\n", from.m_width, from.m_height, to.m_width,
                     to.m_height, scaler == nil ? " is not possible" : "");
        if (scaler == nil) {
            temporal.m_triedScaler = true;
            return nil;
        }
    }
    id<MTLTexture> const result =
        Prepare(temporal.m_history[0], MTLPixelFormatRGBA16Float, to.m_width, to.m_height);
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
        Prepare(temporal.m_history[i], MTLPixelFormatRGBA16Float, size.m_width, size.m_height);
        Prepare(temporal.m_historyDepth[i], MTLPixelFormatR32Float, size.m_width, size.m_height);
        Prepare(temporal.m_lock[i], MTLPixelFormatR8Unorm, size.m_width, size.m_height);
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

/** With the anti-aliasing of the settings. The same picture if it can do nothing. */
id<MTLTexture> Smooth(Temporal& temporal, const TemporalInput& input) {
    if (!HasAntiAliasing()) {
        temporal.m_hasHistory = false;
        return input.m_color;
    }
    const bool isReset = s_state.m_isCut || !temporal.m_hasHistory;
    temporal.m_hasHistory = true;
    id<MTLTexture> const result = IsSetTo(graphics::kAntiAliasing, graphics::kAntiAliasingMetalFx)
        ? Scale(temporal, input, isReset) : nil;
    if (result != nil) {
        return result;
    }
    // The shader has no other size for its result; a smaller picture then stays without smooth edges.
    return input.m_from == input.m_to ? Accumulate(temporal, input, isReset) : input.m_color;
}

id<MTLTexture> BlurMotion(id<MTLTexture> color) {
    const PictureSize size = s_state.m_pictureSize;
    const PictureSize motionSize = s_state.m_sceneSize;
    SceneBlur constants{};
    constants.m_motionExtent = {static_cast<float>(motionSize.m_width), static_cast<float>(motionSize.m_height)};
    constants.m_extent = {static_cast<float>(size.m_width), static_cast<float>(size.m_height)};
    constants.m_halfShutter = 0.25f;    // open for half of the time
    constants.m_depthScale = s_state.m_camera.m_depthScale;
    constants.m_depthOffset = s_state.m_camera.m_depthOffset;
    constants.m_tileSize = static_cast<int>(std::max(motionSize.m_height / 36, 8u));
    const uint32_t tileSize = static_cast<uint32_t>(constants.m_tileSize);
    const PictureSize tiles = {(motionSize.m_width + tileSize - 1) / tileSize,
                               (motionSize.m_height + tileSize - 1) / tileSize};
    Prepare(s_state.m_tiles, MTLPixelFormatRG16Float, tiles.m_width, tiles.m_height);
    Prepare(s_state.m_neighbors, MTLPixelFormatRG16Float, tiles.m_width, tiles.m_height);
    Prepare(s_state.m_blurred, MTLPixelFormatRGBA16Float, size.m_width, size.m_height);
    Run(@"sceneBlurTiles", {s_state.m_motion, s_state.m_tiles}, &constants, sizeof(constants), tiles);
    Run(@"sceneBlurNeighbors", {s_state.m_tiles, s_state.m_neighbors}, nullptr, 0, tiles);
    Run(@"sceneBlur", {color, s_state.m_depth, s_state.m_motion, s_state.m_neighbors, s_state.m_blurred}, &constants,
        sizeof(constants), size);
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
int ShrinkPicture(id<MTLTexture> color, id<MTLTexture> __strong* pLevels, int levelLimit) {
    uint32_t width = static_cast<uint32_t>(color.width);
    uint32_t height = static_cast<uint32_t>(color.height);
    for (int i = 0; i < levelLimit; ++i) {
        width = (width + 1) / 2;
        height = (height + 1) / 2;
        if (std::min(width, height) < 2) {
            return i;
        }
        Prepare(pLevels[i], MTLPixelFormatRGBA16Float, width, height);
        const LibertyBloom constants = {{1.0f / static_cast<float>(width), 1.0f / static_cast<float>(height)}, 0.0f};
        Draw(i == 0 ? @"libertyBloomDownScene" : @"libertyBloomDown", pLevels[i], @[i == 0 ? color : pLevels[i - 1]],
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
float DrawBloom(id<MTLTexture> color) {
    constexpr float kScatter = 0.04f;      // part of the light, for a picture of 1080 lines
    constexpr float kCoarseMix = 0.5f;
    constexpr float kCoarsestHeight = 16.0f;
    const float height = static_cast<float>(color.height);
    const int wanted = static_cast<int>(std::lround(std::log2(height / kCoarsestHeight)));
    const int levelCount = ShrinkPicture(color, s_state.m_bloom, std::clamp(wanted, 1, kMaxBloomLevels));
    WidenPicture(s_state.m_bloom, levelCount, kCoarseMix);
    // More lines have more levels, and each of them takes its part of the light.
    return levelCount > 0 ? std::clamp(kScatter * std::pow(kCoarseMix, -std::log2(height / 1080.0f)), 0.0f, 1.0f) : 0.0f;
}

simd_float4 ToVector(const float (&values)[3], float last = 0.0f) {
    return {values[0], values[1], values[2], last};
}

constexpr simd_float2 kHalfPixel = {1.0f / static_cast<float>(kScreenWidth), -1.0f / static_cast<float>(kScreenHeight)};

/** For noise that the anti-aliasing takes away again; without it the noise has to stand still. */
float GetPhase() {
    return HasAntiAliasing() ? static_cast<float>(s_state.m_picture % 32) : 0.0f;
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

/** The scene with ambient occlusion and the light of the air. */
id<MTLTexture> LightScene(id<MTLTexture> color, const Air* pAir) {
    const bool hasOcclusion = graphics::Get(graphics::kAmbientOcclusion) != 0;
    if (!hasOcclusion && pAir == nullptr) {
        return color;
    }
    const PictureSize size = s_state.m_sceneSize;
    const PictureSize half = {(size.m_width + 1) / 2, (size.m_height + 1) / 2};
    const Camera& camera = s_state.m_camera;
    const simd_float2 extent = {static_cast<float>(size.m_width), static_cast<float>(size.m_height)};
    Prepare(s_state.m_occlusion, MTLPixelFormatR8Unorm, half.m_width, half.m_height);
    Prepare(s_state.m_air, MTLPixelFormatRGBA16Float, half.m_width, half.m_height);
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
        Run(@"libertyOcclusion", {s_state.m_depth, s_state.m_occlusion}, &constants, sizeof(constants), half);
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
            constants.m_glows[i] = {ToVector(from.m_a, from.m_size), ToVector(from.m_b), ToVector(from.m_color)};
        }
        static_assert(sizeof(SceneAir) <= 4096, "more needs a buffer");
        for (id<MTLTexture> __strong* pVoxels : {&s_state.m_airVoxels, &s_state.m_airSums}) {
            if (*pVoxels == nil) {
                *pVoxels = MakeVoxels();
            }
        }
        Run(@"sceneAirVoxels", {s_state.m_airVoxels}, &constants, sizeof(constants), {kAirWidth, kAirHeight}, kAirDepth);
        Run(@"sceneAirSum", {s_state.m_airVoxels, s_state.m_airSums}, &constants, sizeof(constants), {kAirWidth, kAirHeight});
        Run(@"sceneAir", {s_state.m_depth, s_state.m_airSums, s_state.m_air}, &constants, sizeof(constants), half);
    }
    const SceneCompose constants = {camera.m_depthScale, camera.m_depthOffset, hasOcclusion ? 1 : 0, pAir != nullptr ? 1 : 0};
    Run(@"sceneCompose", {color, s_state.m_depth, s_state.m_occlusion, s_state.m_air, s_state.m_lit}, &constants,
        sizeof(constants), size);
    return s_state.m_lit;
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
        Prepare(exposure, MTLPixelFormatR32Float, 1, 1);
    }
    const SceneExposure constants = {1.0f - std::exp(-1.0f / (60.0f * kSeconds)), s_state.m_hasExposure ? 0 : 1};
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

bool SupportsInterpolator() {
#if TT_HAS_METALFX
    if (@available(macOS 26.0, iOS 26.0, *)) {
        static const bool s_isSupported = [] {
            id<MTLDevice> const device = GetDevice();
            return device != nil && [MTLFXFrameInterpolatorDescriptor supportsDevice:device];
        }();
        return s_isSupported;
    }
#endif
    return false;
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
            s_state.m_triedInterpolator = false;
            s_state.m_lastKept = 0;
            s_state.m_isPaused = s_state.m_isCostKnown = false;
            s_state.m_pause = s_state.m_nextPause = s_state.m_checkCount = 0;
        }
        s_state.m_isInScene = true;
        s_state.m_hasMotion = s_state.m_hasVelocities = s_state.m_isKept = false;
        s_state.m_lastCamera = s_state.m_camera;
        s_state.m_camera = camera;
        s_state.m_isCut = s_state.m_lastScene + 1 != s_state.m_picture || IsCut(camera, s_state.m_lastCamera);

        s_state.m_jitter[0] = s_state.m_jitter[1] = 0.0f;
        if (HasAntiAliasing()) {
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
        Run(@"libertyKeepMirrored", {color, depth,
                                     Prepare(s_state.m_mirrored, MTLPixelFormatRGBA8Unorm, size.m_width, size.m_height),
                                     Prepare(s_state.m_mirroredDepth, MTLPixelFormatR32Float, size.m_width, size.m_height)},
            &constants, sizeof(constants), size);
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
        // The rays need more time than the mirrored scene. MetalFX makes the whole size from half of it.
        const PictureSize full = s_state.m_sceneSize;
        const bool usesFaces = IsSetTo(graphics::kReflections, graphics::kReflectionsCube) && HasFaces();
        const bool usesImage = IsSetTo(graphics::kReflections, graphics::kReflectionsScreen) &&
                               s_state.m_lastColorPicture + 1 == s_state.m_picture && s_state.m_depth != nil;
        const bool isHalf = !IsSetTo(graphics::kReflections, graphics::kReflectionsOriginal) &&
                            IsSetTo(graphics::kAntiAliasing, graphics::kAntiAliasingMetalFx);
        const PictureSize size = isHalf ? PictureSize{(full.m_width + 1) / 2, (full.m_height + 1) / 2} : full;
        const auto prepare = [size](id<MTLTexture> __strong& texture, MTLPixelFormat format) {
            return Prepare(texture, format, size.m_width, size.m_height);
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
        metal::EndScene(color, depth, s_state.m_hasSolids);
        if (color == nil || depth == nil) {
            s_state.m_court.m_hasHistory = false;
            return;
        }
        s_state.m_lastScene = s_state.m_picture;
        ComputeMotion(depth);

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
                Copy(result, *pTexture);
            }
        }
        RestoreDepth(depth);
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

void EndVelocities() {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    SetVelocityPass(nullptr);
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
            id<MTLTexture> const view = pColorTexture->m_view;
            result = Prepare(s_state.m_blurred, MTLPixelFormatRGBA16Float, static_cast<uint32_t>(view.width),
                             static_cast<uint32_t>(view.height));
            HostCopy copy{};
            copy.m_scale = {1.0f, 1.0f};
            std::iota(copy.m_channels, copy.m_channels + 4, 0);
            Draw(@"hostCopyColor", result, @[view], &copy, sizeof(copy));
        }
        if (pDepthOfField != nullptr) {
            result = BlurDepth(result, pDepthTexture->m_view, camera, *pDepthOfField);
        }
        SceneFinish constants{};
        std::copy_n(pColorTexture->m_targetChannels, 4, constants.m_channels);
        constants.m_colorCorrect = ToVector(grading.m_colorCorrect, grading.m_contrast);
        constants.m_constAdd = ToVector(grading.m_constAdd, grading.m_saturation);
        constants.m_bloom = hasBloom ? DrawBloom(result) : 0.0f;
        constants.m_sepia = graphics::Get(graphics::kSepia) != 0 ? 0.9f : 0.0f;
        constants.m_radialBlur = isScene && graphics::Get(graphics::kRadialBlur) != 0 ? 0.12f : 0.0f;
        constants.m_noise = static_cast<float>(s_state.m_picture % 64);
        id<MTLTexture> const exposure = GetExposure(result);
        Draw(@"sceneFinish", pColorTexture->m_storage, @[result, constants.m_bloom > 0.0f ? s_state.m_bloom[0] : result, exposure],
             &constants, sizeof(constants));
    }
}

void BeginTrail(D3DResource* pPicture) {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    if (Texture* const pTexture = GetTargetTexture(pPicture)) {
        SetTrailPicture(pTexture->m_view);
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

constexpr double kPictureTime = 1.0 / 60.0;    // the game has at most 60 pictures per second

/**
 * Generated pictures take time from the real ones. gain: how many times as many pictures the screen must show with them.
 * workTime: for a picture without them.
 */
static bool IsWorthIt(double workTime, double gain) {
    constexpr double kLongestTime = 1.0 / 30.0;    // Apple's advice for the real pictures
    const double time = std::max(workTime + s_state.m_cost, kPictureTime);
    return time <= kLongestTime && 2.0 * std::max(workTime, kPictureTime) >= gain * time;
}

/**
 * After each picture. If the graphics chip cannot draw 60 real pictures per second together with the generated ones, a short
 * pause shows what they cost. They stay away as long as they would add too little.
 */
static void CheckSpeed() {
    constexpr uint32_t kIgnoredCount = 5;
    constexpr uint32_t kCheckedCount = 20;
    constexpr uint32_t kFirstPause = 10 * 60;
    constexpr uint32_t kLongestPause = 10 * 60 * 60;
    constexpr double kGainToStart = 1.3, kGainToStay = 1.2;
    if (s_state.m_pause != 0) {
        --s_state.m_pause;
    }
    if (!s_state.m_hasMotion || !s_state.m_hasSolids || s_state.m_isCut || s_state.m_hasGenerated == s_state.m_isPaused) {
        s_state.m_checkCount = 0;
        return;
    }
    if (++s_state.m_checkCount < kIgnoredCount) {
        return;
    }
    const double time = CACurrentMediaTime();
    const double workTime = GetWorkTime();
    if (s_state.m_checkCount == kIgnoredCount + kCheckedCount) {
        const double pictureTime = (time - s_state.m_checkTime) / kCheckedCount;
        const double pictureWorkTime = (workTime - s_state.m_checkWorkTime) / kCheckedCount;
        s_state.m_checkCount = kIgnoredCount;
        if (s_state.m_isPaused) {
            if (!s_state.m_isCostKnown) {
                s_state.m_cost = std::max(s_state.m_workTime - pictureWorkTime, 0.001);
                s_state.m_isCostKnown = true;
                std::fprintf(stderr, "[metal] a picture takes %.1f ms of work, a generated one %.1f ms\n",
                             pictureWorkTime * 1000.0, s_state.m_cost * 1000.0);
            }
            if (s_state.m_pause == 0 && IsWorthIt(pictureWorkTime, kGainToStart)) {
                std::fprintf(stderr, "[metal] generated pictures again\n");
                s_state.m_isPaused = false;
                s_state.m_checkCount = 0;
                return;
            }
        } else if (pictureTime > kPictureTime * 1.1 && pictureWorkTime > pictureTime * 0.9 &&
                   !(s_state.m_isCostKnown && IsWorthIt(pictureWorkTime - s_state.m_cost, kGainToStay))) {
            std::fprintf(stderr, "[metal] no generated pictures for now: %.1f ms of work for each picture\n",
                         pictureWorkTime * 1000.0);
            s_state.m_workTime = pictureWorkTime;
            s_state.m_isPaused = true;
            s_state.m_isCostKnown = false;
            s_state.m_pause = s_state.m_nextPause;
            s_state.m_nextPause = std::clamp(s_state.m_nextPause * 2, kFirstPause, kLongestPause);
            s_state.m_checkCount = 0;
            return;
        } else {
            s_state.m_nextPause -= std::min(s_state.m_nextPause, kCheckedCount);
        }
    }
    if (s_state.m_checkCount == kIgnoredCount) {
        s_state.m_checkTime = time;
        s_state.m_checkWorkTime = workTime;
    }
}

bool ShowsPairs() {
    constexpr int kLowestRate = 100;
    return graphics::Get(graphics::kFrameGeneration) != 0 && s_refreshRate >= kLowestRate;
}

void KeepPicture() {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    // Between two pictures of a movie or a menu there is nothing to find.
    if (!ShowsPairs() || s_state.m_isPaused || !s_state.m_hasMotion || !s_state.m_hasSolids) {
        return;
    }
    @autoreleasepool {
        id<MTLTexture> const target = GetCurrentTarget();
        if (target == nil) {
            return;
        }
        id<MTLTexture> const kept = Prepare(s_state.m_kept[s_state.m_picture % 2], MTLPixelFormatRGBA16Float,
                                            static_cast<uint32_t>(target.width), static_cast<uint32_t>(target.height));
        HostCopy copy{};
        copy.m_scale = {1.0f, 1.0f};
        for (int i = 0; i < 4; ++i) {
            copy.m_channels[i] = i;
        }
        Draw(@"hostCopyColor", kept, @[target], &copy, sizeof(copy));
        s_state.m_isKept = true;
    }
}

void BeginPicture() {
    ++s_state.m_picture;
    CheckSpeed();
    const double now = CACurrentMediaTime();
    s_state.m_pictureTime = std::clamp(now - s_state.m_lastTime, kPictureTime, 0.1);
    s_state.m_lastTime = now;
    s_state.m_hasMotion = s_state.m_hasSolids = s_state.m_isKept = s_state.m_hasGenerated = false;
    s_state.m_finished = nil;
}

bool Interpolate(id<MTLTexture> __strong& scene, id<MTLTexture> __strong& generated) {
#if TT_HAS_METALFX
    if (!s_state.m_isKept) {
        return false;
    }
    const uint32_t picture = s_state.m_picture;
    const bool isReset = s_state.m_isCut || s_state.m_lastKept + 1 != picture;
    s_state.m_lastKept = picture;
    if (@available(macOS 26.0, iOS 26.0, *)) {
        id<MTLTexture> const now = s_state.m_kept[picture % 2];
        id<MTLTexture> const last = s_state.m_kept[(picture + 1) % 2];
        const PictureSize from = s_state.m_sceneSize;
        id<MTLFXFrameInterpolator> interpolator = s_state.m_interpolator;
        if (interpolator == nil || interpolator.inputWidth != from.m_width || interpolator.inputHeight != from.m_height ||
            interpolator.outputWidth != now.width || interpolator.outputHeight != now.height) {
            if (s_state.m_triedInterpolator) {
                return false;
            }
            MTLFXFrameInterpolatorDescriptor* const descriptor = [MTLFXFrameInterpolatorDescriptor new];
            descriptor.inputWidth = from.m_width;
            descriptor.inputHeight = from.m_height;
            descriptor.outputWidth = now.width;
            descriptor.outputHeight = now.height;
            descriptor.colorTextureFormat = MTLPixelFormatRGBA16Float;
            descriptor.outputTextureFormat = MTLPixelFormatRGBA16Float;
            descriptor.uiTextureFormat = MTLPixelFormatRGBA16Float;
            descriptor.depthTextureFormat = MTLPixelFormatR32Float;
            descriptor.motionTextureFormat = MTLPixelFormatRG16Float;
            interpolator = [descriptor newFrameInterpolatorWithDevice:GetDevice()];
            s_state.m_interpolator = interpolator;
            s_state.m_triedInterpolator = interpolator == nil;
            std::fprintf(stderr, "[metal] generated pictures of %lu x %lu%s\n", static_cast<unsigned long>(now.width),
                         static_cast<unsigned long>(now.height), interpolator == nil ? " are not possible" : "");
        }
        if (interpolator == nil || last == nil || isReset || last.width != now.width || last.height != now.height) {
            return false;
        }
        const Camera& camera = s_state.m_camera;
        interpolator.colorTexture = now;
        interpolator.prevColorTexture = last;
        interpolator.depthTexture = s_state.m_depth;
        interpolator.motionTexture = s_state.m_motion;
        interpolator.outputTexture = Prepare(s_state.m_generated, MTLPixelFormatRGBA16Float,
                                             static_cast<uint32_t>(now.width), static_cast<uint32_t>(now.height));
        interpolator.motionVectorScaleX = static_cast<float>(now.width) / static_cast<float>(from.m_width);
        interpolator.motionVectorScaleY = static_cast<float>(now.height) / static_cast<float>(from.m_height);
        interpolator.jitterOffsetX = s_state.m_jitter[0];
        interpolator.jitterOffsetY = s_state.m_jitter[1];
        interpolator.deltaTime = static_cast<float>(s_state.m_pictureTime);
        interpolator.nearPlane = camera.m_near;
        interpolator.farPlane = camera.m_far;
        interpolator.fieldOfView = camera.m_fieldOfView;
        interpolator.aspectRatio = camera.m_aspectRatio;
        interpolator.depthReversed = NO;
        interpolator.shouldResetHistory = NO;
        [interpolator encodeToCommandBuffer:GetCommands()];
        scene = now;
        generated = s_state.m_generated;
        s_state.m_hasGenerated = true;
        return true;
    }
#else
    (void)scene;
    (void)generated;
#endif
    return false;
}

}  // namespace metal::effects

#endif  // TT_PLATFORM_APPLE
