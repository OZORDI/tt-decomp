/**
 * metal_effects.mm — anti-aliasing, generated pictures, motion blur, depth of field and bloom of the host
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The court is drawn as always, but moved by a part of a pixel that is another one in each
 * picture. At its end the pictures so far are put together, by MetalFX or by a shader. That needs the movement of each
 * pixel, see scene_shaders.metal; the modern motion blur and the generated pictures use the same movement.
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

/** What stays from picture to picture. */
struct State {
    bool     m_isInScene = false;
    bool     m_hasMotion = false;        // of this picture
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
    int            m_current = 0;                                 // of the pairs
    bool           m_hasHistory = false;
    id<MTLTexture> m_history[2], m_historyDepth[2], m_lock[2];
    id<MTLTexture> m_tiles, m_neighbors, m_blurred;
    id<MTLTexture> m_half[2], m_lens;
    id<MTLTexture> m_bloom[kMaxBloomLevels];
    id<MTLTexture> m_kept[2], m_generated;

    bool m_triedScaler = false, m_triedInterpolator = false;
    id   m_scaler, m_interpolator;    // of MetalFX
};

/** Never destroyed: at the end of the program MetalFX cannot take its objects back any more. */
State& s_state = *new State;

std::atomic<int> s_refreshRate{60};

bool IsSetTo(graphics::Setting setting, int value) {
    return graphics::Get(setting) == value;
}

bool HasAntiAliasing() {
    return !IsSetTo(graphics::kAntiAliasing, graphics::kAntiAliasingOff);
}

bool NeedsMotion() {
    return HasAntiAliasing() || graphics::Get(graphics::kFrameGeneration) != 0 ||
           IsSetTo(graphics::kMotionBlur, graphics::kEffectModern);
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
         PictureSize size) {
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
                                              (size.m_height + kGroupSize - 1) / kGroupSize, 1)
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
id<MTLTexture> Scale(id<MTLTexture> color, bool isReset) {
#if TT_HAS_METALFX
    const PictureSize from = s_state.m_sceneSize;
    const PictureSize to = s_state.m_pictureSize;
    id<MTLFXTemporalScaler> scaler = s_state.m_scaler;
    if (scaler == nil || scaler.inputWidth != from.m_width || scaler.inputHeight != from.m_height ||
        scaler.outputWidth != to.m_width || scaler.outputHeight != to.m_height ||
        scaler.colorTextureFormat != color.pixelFormat) {
        if (s_state.m_triedScaler) {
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
        s_state.m_scaler = scaler;
        isReset = true;
        std::fprintf(stderr, "[metal] MetalFX: %u x %u to %u x %u%s\n", from.m_width, from.m_height, to.m_width,
                     to.m_height, scaler == nil ? " is not possible" : "");
        if (scaler == nil) {
            s_state.m_triedScaler = true;
            return nil;
        }
    }
    id<MTLTexture> const result =
        Prepare(s_state.m_history[0], MTLPixelFormatRGBA16Float, to.m_width, to.m_height);
    scaler.colorTexture = color;
    scaler.depthTexture = s_state.m_depth;
    scaler.motionTexture = s_state.m_motion;
    scaler.outputTexture = result;
    if (@available(macOS 14.4, iOS 17.4, *)) {
        scaler.reactiveMaskTexture = s_state.m_unsteady;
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
    (void)color;
    (void)isReset;
    return nil;
#endif
}

/** With the shader from LibertyRecomp. Only for a scene of the size of the picture. */
id<MTLTexture> Accumulate(id<MTLTexture> color, bool isReset) {
    const PictureSize size = s_state.m_sceneSize;
    const int last = s_state.m_current;
    const int next = 1 - last;
    for (int i = 0; i < 2; ++i) {
        Prepare(s_state.m_history[i], MTLPixelFormatRGBA16Float, size.m_width, size.m_height);
        Prepare(s_state.m_historyDepth[i], MTLPixelFormatR32Float, size.m_width, size.m_height);
        Prepare(s_state.m_lock[i], MTLPixelFormatR8Unorm, size.m_width, size.m_height);
    }
    LibertyTemporal constants{};
    constants.m_extent = {size.m_width, size.m_height};
    constants.m_jitter = {s_state.m_jitter[0], s_state.m_jitter[1]};
    constants.m_historyWeight = 0.9f;
    constants.m_near = s_state.m_camera.m_near;
    constants.m_far = s_state.m_camera.m_far;
    constants.m_isReset = isReset ? 1 : 0;
    Run(@"libertyTemporal", {color, s_state.m_depth, s_state.m_motion, s_state.m_unsteady, s_state.m_history[last],
                             s_state.m_historyDepth[last], s_state.m_history[next], s_state.m_historyDepth[next],
                             s_state.m_lastDepth, s_state.m_lock[last], s_state.m_lock[next]},
        &constants, sizeof(constants), size);
    s_state.m_current = next;
    return s_state.m_history[next];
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

/** Light that the lens scatters. The plan of the sizes is that of LibertyRecomp, photoreal_bloom.mm. */
void DrawBloom(id<MTLTexture> color, id<MTLTexture> __strong& result) {
    constexpr float kScatter = 0.04f;      // part of the light, for a picture of 1080 lines
    constexpr float kCoarseMix = 0.5f;
    constexpr float kCoarsestHeight = 16.0f;
    const uint32_t width = static_cast<uint32_t>(color.width);
    const uint32_t height = static_cast<uint32_t>(color.height);
    const int wanted = static_cast<int>(std::lround(std::log2(static_cast<float>(height) / kCoarsestHeight)));
    const int levelLimit = std::clamp(wanted, 1, kMaxBloomLevels);
    const auto getConstants = [](id<MTLTexture> target, float mix) {
        return LibertyBloom{{1.0f / static_cast<float>(target.width), 1.0f / static_cast<float>(target.height)}, mix};
    };
    int levelCount = 0;
    uint32_t levelWidth = width;
    uint32_t levelHeight = height;
    for (int i = 0; i < levelLimit; ++i) {
        levelWidth = (levelWidth + 1) / 2;
        levelHeight = (levelHeight + 1) / 2;
        if (std::min(levelWidth, levelHeight) < 2) {
            break;
        }
        Prepare(s_state.m_bloom[i], MTLPixelFormatRGBA16Float, levelWidth, levelHeight);
        const LibertyBloom constants = getConstants(s_state.m_bloom[i], 0.0f);
        Draw(i == 0 ? @"libertyBloomDownScene" : @"libertyBloomDown", s_state.m_bloom[i],
             @[i == 0 ? color : s_state.m_bloom[i - 1]], &constants, sizeof(constants));
        ++levelCount;
    }
    for (int i = levelCount - 2; i >= 0; --i) {
        const LibertyBloom constants = getConstants(s_state.m_bloom[i], kCoarseMix);
        Draw(@"libertyBloomUp", s_state.m_bloom[i], @[s_state.m_bloom[i + 1]], &constants, sizeof(constants), true);
    }
    // More lines have more levels, and each of them takes its part of the light.
    const float scatter = kScatter * std::pow(kCoarseMix, -std::log2(static_cast<float>(height) / 1080.0f));
    Prepare(result, MTLPixelFormatRGBA16Float, width, height);
    const LibertyBloom constants = getConstants(result, std::clamp(scatter, 0.0f, 1.0f));
    Draw(@"libertyBloomComposite", result, @[color, s_state.m_bloom[0]], &constants, sizeof(constants));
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
            s_state.m_hasHistory = false;
            s_state.m_triedScaler = s_state.m_triedInterpolator = false;
            s_state.m_lastKept = 0;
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

void EndScene(D3DResource* pCourt) {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    @autoreleasepool {
        if (!s_state.m_isInScene) {
            return;
        }
        s_state.m_isInScene = false;
        id<MTLTexture> color = nil;
        id<MTLTexture> depth = nil;
        metal::EndScene(color, depth);
        if (color == nil || depth == nil || !NeedsMotion()) {
            s_state.m_hasHistory = false;
            return;
        }
        s_state.m_lastScene = s_state.m_picture;
        ComputeMotion(depth);

        id<MTLTexture> result = color;
        if (HasAntiAliasing()) {
            const bool isReset = s_state.m_isCut || !s_state.m_hasHistory;
            if (IsSetTo(graphics::kAntiAliasing, graphics::kAntiAliasingMetalFx)) {
                result = Scale(color, isReset);
            } else {
                result = nil;
            }
            if (result == nil) {
                // The shader has no other size for its result; a smaller scene then stays without smooth edges.
                result = s_state.m_sceneSize == s_state.m_pictureSize ? Accumulate(color, isReset) : color;
            }
        }
        s_state.m_hasHistory = HasAntiAliasing();
        if (IsSetTo(graphics::kMotionBlur, graphics::kEffectModern) && !s_state.m_isCut) {
            result = BlurMotion(result);
        }
        if (result != color) {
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
              bool hasBloom) {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    @autoreleasepool {
        Texture* const pColorTexture = GetTargetTexture(pCourt);
        Texture* const pDepthTexture = GetTargetTexture(pDepth);
        if (pColorTexture == nullptr || pDepthTexture == nullptr || (pDepthOfField == nullptr && !hasBloom)) {
            return;
        }
        EndEncoder();
        // The view has the colours in their order. The first drawing copies them, so writing into the texture is safe.
        id<MTLTexture> result = pColorTexture->m_view;
        if (pDepthOfField != nullptr) {
            result = BlurDepth(result, pDepthTexture->m_view, camera, *pDepthOfField);
        }
        if (hasBloom) {
            DrawBloom(result, s_state.m_blurred);
            result = s_state.m_blurred;
        }
        Copy(result, *pColorTexture);
    }
}

// ── Generated pictures ───────────────────────────────────────────────────────────────────────────────────────────────

void KeepPicture() {
    std::lock_guard<std::recursive_mutex> lock(GetMutex());
    if (graphics::Get(graphics::kFrameGeneration) == 0 || !s_state.m_hasMotion) {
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
    s_state.m_hasMotion = s_state.m_isKept = false;
}

bool Interpolate(id<MTLTexture> __strong& scene, id<MTLTexture> __strong& generated) {
#if TT_HAS_METALFX
    constexpr int kLowestRate = 100;    // the game has 60 pictures per second
    if (!s_state.m_isKept) {
        return false;
    }
    const uint32_t picture = s_state.m_picture;
    const bool isReset = s_state.m_isCut || s_state.m_lastKept + 1 != picture;
    s_state.m_lastKept = picture;
    if (s_refreshRate < kLowestRate) {
        return false;
    }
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
        interpolator.deltaTime = 1.0f / 60.0f;
        interpolator.nearPlane = camera.m_near;
        interpolator.farPlane = camera.m_far;
        interpolator.fieldOfView = camera.m_fieldOfView;
        interpolator.aspectRatio = camera.m_aspectRatio;
        interpolator.depthReversed = NO;
        interpolator.shouldResetHistory = NO;
        [interpolator encodeToCommandBuffer:GetCommands()];
        scene = now;
        generated = s_state.m_generated;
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
