/**
 * metal_presenter.mm — shows real and generated pictures in turn
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The layer has three drawables, and one is only free again after a later one was shown. If the
 * game waited for two of them per picture, it would wait for the screen. So it draws into textures here, and a thread copies
 * them into drawables once the graphics chip has finished them. The generated one comes halfway between two real ones, also
 * when the game has fewer than 60 pictures per second.
 *
 * With vertical sync a display link hands out the drawables, one for each picture of the screen. nextDrawable would wait until
 * one of the three is free, which takes longer than three pictures of a screen with 120 per second: only 80 were shown.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/metal_effects.hpp"
#include "platform/apple/metal_objects.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <thread>

#include <mach/mach_time.h>
#include <pthread.h>

#import <QuartzCore/CAMetalDisplayLink.h>

#include "platform/apple/graphics_settings.hpp"
#include "platform/apple/host_shader_types.h"
#include "platform/apple/picture_times.hpp"

namespace {

/** The drawable for the next picture of the screen. */
struct DrawableSource {
    std::mutex              m_mutex;
    std::condition_variable m_changed;
    id<CAMetalDrawable>     m_drawable;
    double                  m_lastTime = 0.0;       // when the screen has asked for a picture; it does not while nobody sees it
    CAMetalLayer*           m_layer;                // nil: the display link has to end
    bool                    m_isRunning = false;
};

/** Never destroyed, like State. */
DrawableSource& s_source = *new DrawableSource;

}  // namespace

API_AVAILABLE(macos(14.0), ios(17.0))
@interface HostDisplayLinkDelegate : NSObject <CAMetalDisplayLinkDelegate>
@end

@implementation HostDisplayLinkDelegate
- (void)metalDisplayLink:(CAMetalDisplayLink*)link needsUpdate:(CAMetalDisplayLinkUpdate*)update {
    {
        std::lock_guard<std::mutex> lock(s_source.m_mutex);
        s_source.m_drawable = update.drawable;
        s_source.m_lastTime = CACurrentMediaTime();
    }
    s_source.m_changed.notify_all();
}
@end

namespace metal {

namespace {

constexpr int kPairCount = 3;
constexpr double kLongestTime = 1.0 / 10.0;     // longer ones are pauses, for example while something is loaded

struct Entry {
    PicturePair                m_pair;
    bool                       m_hasGenerated;
    bool                       m_isPaced;
    uint32_t                   m_fence;
    uint32_t                   m_picture;    // its number
    CAMetalLayer*              m_layer;
    id<MTLRenderPipelineState> m_pipeline;
};

struct State {
    std::mutex              m_mutex;
    std::condition_variable m_changed;
    Entry                   m_entries[kPairCount];
    uint32_t                m_queuedCount = 0, m_shownCount = 0, m_freeCount = 0;    // since the start
    id<MTLCommandQueue>     m_queue;
    double                  m_lastQueued = 0.0, m_pictureTime = 1.0 / 60.0;    // the mean of the last pictures
};

/** Never destroyed: the thread runs until the end of the program. */
State& s_state = *new State;

void SleepUntil(double time) {
    static const double s_ticksPerSecond = [] {
        mach_timebase_info_data_t info;
        mach_timebase_info(&info);
        return 1e9 * info.denom / info.numer;
    }();
    mach_wait_until(static_cast<uint64_t>(time * s_ticksPerSecond));    // CACurrentMediaTime has the same clock
}

API_AVAILABLE(macos(14.0), ios(17.0))
void RunDisplayLink(CAMetalLayer* layer) {
    pthread_setname_np("Display link");
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
    @autoreleasepool {
        HostDisplayLinkDelegate* const delegate = [HostDisplayLinkDelegate new];
        CAMetalDisplayLink* const link = [[CAMetalDisplayLink alloc] initWithMetalLayer:layer];
        link.delegate = delegate;
        link.preferredFrameLatency = 1.0f;
        NSRunLoop* const loop = NSRunLoop.currentRunLoop;
        [link addToRunLoop:loop forMode:NSDefaultRunLoopMode];
        int lastRate = 0;
        for (;;) {
            {
                std::lock_guard<std::mutex> lock(s_source.m_mutex);
                if (s_source.m_layer != layer) {
                    break;
                }
            }
            const int rate = effects::GetRefreshRate();    // the window can move to another screen
            if (rate != lastRate && rate > 0) {
                const float highest = static_cast<float>(rate);
                link.preferredFrameRateRange = CAFrameRateRangeMake(highest, highest, highest);
                lastRate = rate;
            }
            @autoreleasepool {
                [loop runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
            }
        }
        [link invalidate];
    }
    std::lock_guard<std::mutex> lock(s_source.m_mutex);
    s_source.m_drawable = nil;
    s_source.m_isRunning = false;
    s_source.m_changed.notify_all();
}

void StopDisplayLink() {
    std::unique_lock<std::mutex> lock(s_source.m_mutex);
    s_source.m_layer = nil;
    s_source.m_changed.wait(lock, [] { return !s_source.m_isRunning; });
}

/** Nil if the screen does not want a picture now. */
id<CAMetalDrawable> GetDrawable(CAMetalLayer* layer) {
    if (@available(macOS 14.0, iOS 17.0, *)) {
        if (graphics::Get(graphics::kVSync) != 0) {
            constexpr double kLongestWait = 0.1;
            std::unique_lock<std::mutex> lock(s_source.m_mutex);
            if (!s_source.m_isRunning) {
                s_source.m_isRunning = true;
                s_source.m_layer = layer;
                s_source.m_lastTime = CACurrentMediaTime();
                std::thread([layer] {
                    if (@available(macOS 14.0, iOS 17.0, *)) {
                        RunDisplayLink(layer);
                    }
                }).detach();
            }
            if (CACurrentMediaTime() - s_source.m_lastTime < kLongestWait) {
                s_source.m_changed.wait_for(lock, std::chrono::duration<double>(kLongestWait),
                                            [] { return s_source.m_drawable != nil; });
            }
            id<CAMetalDrawable> const drawable = s_source.m_drawable;
            s_source.m_drawable = nil;
            return drawable;
        }
    }
    StopDisplayLink();
    return [layer nextDrawable];
}

/** onFinished: when the graphics chip does not need the texture any more. */
void ShowTexture(const Entry& entry, id<MTLTexture> texture, void (^onFinished)()) {
    @autoreleasepool {
        id<CAMetalDrawable> const drawable = GetDrawable(entry.m_layer);
        id<MTLCommandBuffer> const commands = [s_state.m_queue commandBuffer];
        if (drawable != nil) {
            // The window can have another size by now.
            HostCopy copy{};
            copy.m_scale = {static_cast<float>(texture.width) / static_cast<float>(drawable.texture.width),
                            static_cast<float>(texture.height) / static_cast<float>(drawable.texture.height)};
            for (int i = 0; i < 4; ++i) {
                copy.m_channels[i] = i;
            }
            MTLRenderPassDescriptor* const pass = [MTLRenderPassDescriptor renderPassDescriptor];
            pass.colorAttachments[0].texture = drawable.texture;
            pass.colorAttachments[0].loadAction = MTLLoadActionDontCare;
            pass.colorAttachments[0].storeAction = MTLStoreActionStore;
            id<MTLRenderCommandEncoder> const encoder = [commands renderCommandEncoderWithDescriptor:pass];
            [encoder setRenderPipelineState:entry.m_pipeline];
            [encoder setFragmentTexture:texture atIndex:0];
            [encoder setFragmentBytes:&copy length:sizeof(copy) atIndex:0];
            const float depth = 0.0f;
            [encoder setVertexBytes:&depth length:sizeof(depth) atIndex:0];
            [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
            [encoder endEncoding];
            [commands presentDrawable:drawable];
        }
        if (onFinished != nil) {
            [commands addCompletedHandler:^(id<MTLCommandBuffer>) { onFinished(); }];
        }
        [commands commit];
    }
}

/**
 * The next pair is finished as well. A screen can show fewer pictures than it promises, for example to save power; the
 * generated ones are left out then, so that the game does not wait for it.
 */
bool IsLate() {
    std::lock_guard<std::mutex> lock(s_state.m_mutex);
    const uint32_t next = s_state.m_shownCount + 1;
    return s_state.m_queuedCount - s_state.m_shownCount > 1 &&
           s_state.m_entries[next % kPairCount].m_fence <= GetFinishedFence();
}

void RunPresenter() {
    pthread_setname_np("Presenter");
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
    constexpr double kPart = 0.94;      // of the time, so that a late picture does not delay all later ones
    double start = 0.0;                 // of the current pair on the screen
    for (;;) {
        Entry* pEntry;
        double pictureTime;
        bool hasShownGenerated = false;
        {
            std::unique_lock<std::mutex> lock(s_state.m_mutex);
            s_state.m_changed.wait(lock, [] { return s_state.m_queuedCount != s_state.m_shownCount; });
            pictureTime = s_state.m_pictureTime;
            pEntry = &s_state.m_entries[s_state.m_shownCount % kPairCount];
        }
        WaitUntilFinished(pEntry->m_fence);
        if (!pEntry->m_isPaced) {
            start = CACurrentMediaTime();
        } else if (IsLate()) {
            start = CACurrentMediaTime() - pictureTime * 0.5;
        } else {
            start = std::max(CACurrentMediaTime(), start + pictureTime * kPart);
            SleepUntil(start);
            if (pEntry->m_hasGenerated) {
                ShowTexture(*pEntry, pEntry->m_pair.m_generated, nil);
                times::OnShown(pEntry->m_picture);
                hasShownGenerated = true;
                SleepUntil(start + pictureTime * 0.5);
            }
        }
        ShowTexture(*pEntry, pEntry->m_pair.m_rendered, ^{
            std::lock_guard<std::mutex> lock(s_state.m_mutex);
            ++s_state.m_freeCount;
            s_state.m_changed.notify_all();
        });
        if (!hasShownGenerated) {
            times::OnShown(pEntry->m_picture);
        }
        std::lock_guard<std::mutex> lock(s_state.m_mutex);
        ++s_state.m_shownCount;
        s_state.m_changed.notify_all();
    }
}

void Prepare(id<MTLTexture> __strong& texture, NSUInteger width, NSUInteger height, MTLPixelFormat format) {
    if (texture != nil && texture.width == width && texture.height == height && texture.pixelFormat == format) {
        return;
    }
    MTLTextureDescriptor* const descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:width
                                                                                               height:height mipmapped:NO];
    descriptor.storageMode = MTLStorageModePrivate;
    descriptor.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
    texture = [GetDevice() newTextureWithDescriptor:descriptor];
}

}  // namespace

PicturePair BeginPair(CAMetalLayer* pLayer, bool hasGenerated, bool isPaced) {
    if (s_state.m_queue == nil) {
        s_state.m_queue = [GetDevice() newCommandQueue];
        s_state.m_queue.label = @"presenter";
        std::thread(RunPresenter).detach();
    }
    Entry* pEntry;
    {
        std::unique_lock<std::mutex> lock(s_state.m_mutex);
        const double start = CACurrentMediaTime();
        s_state.m_changed.wait(lock, [] { return s_state.m_queuedCount - s_state.m_freeCount < kPairCount; });
        times::AddWait(CACurrentMediaTime() - start);
        pEntry = &s_state.m_entries[s_state.m_queuedCount % kPairCount];
    }
    const NSUInteger width = static_cast<NSUInteger>(std::max(pLayer.drawableSize.width, 1.0));
    const NSUInteger height = static_cast<NSUInteger>(std::max(pLayer.drawableSize.height, 1.0));
    if (hasGenerated) {
        Prepare(pEntry->m_pair.m_generated, width, height, pLayer.pixelFormat);
    }
    Prepare(pEntry->m_pair.m_rendered, width, height, pLayer.pixelFormat);
    TargetFormats formats{};
    formats.m_colors[0] = pLayer.pixelFormat;
    formats.m_sampleCount = 1;
    pEntry->m_pipeline = GetHostPipeline(@"hostCopyColor", formats, 0xF);
    pEntry->m_hasGenerated = hasGenerated;
    pEntry->m_isPaced = isPaced;
    pEntry->m_layer = pLayer;
    return pEntry->m_pair;
}

void ShowPair(uint32_t fence, uint32_t picture) {
    std::lock_guard<std::mutex> lock(s_state.m_mutex);
    const double now = CACurrentMediaTime();
    const double pictureTime = now - s_state.m_lastQueued;
    s_state.m_lastQueued = now;
    Entry& entry = s_state.m_entries[s_state.m_queuedCount % kPairCount];
    if (entry.m_isPaced && pictureTime < kLongestTime * 2.0) {
        constexpr double kWeight = 1.0 / 16.0;
        const double shortestTime = 2.0 / effects::GetRefreshRate();
        s_state.m_pictureTime += (std::clamp(pictureTime, shortestTime, kLongestTime) - s_state.m_pictureTime) * kWeight;
    }
    entry.m_fence = fence;
    entry.m_picture = picture;
    ++s_state.m_queuedCount;
    s_state.m_changed.notify_all();
}

void FinishPairs() {
    std::unique_lock<std::mutex> lock(s_state.m_mutex);
    s_state.m_changed.wait(lock, [] { return s_state.m_queuedCount == s_state.m_freeCount; });
    for (Entry& entry : s_state.m_entries) {
        entry = {};
    }
    lock.unlock();
    StopDisplayLink();
}

}  // namespace metal

#endif  // TT_PLATFORM_APPLE
