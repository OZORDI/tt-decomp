/**
 * metal_backend.mm — native macOS Metal rendering backend for the host build
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game: provides an SDL2 + CAMetalLayer window,
 * MTLDevice/MTLCommandQueue, clear/viewport state, and native Metal presentation
 * in place of the Xbox 360 Direct3D 9 front end and legacy OpenGL stub.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/host_window.hpp"
#include "platform/apple/metal_backend.hpp"
#include "platform/host_ball_test.hpp"

#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>

#include <SDL.h>
#include <SDL_metal.h>

namespace {

constexpr uint32_t kDefaultWidth = 1280;
constexpr uint32_t kDefaultHeight = 720;

struct ClearState {
    double r = 0.04;
    double g = 0.07;
    double b = 0.12;
    double a = 1.0;
    double depth = 1.0;
    uint32_t stencil = 0;
};

struct ViewportState {
    uint32_t x = 0;
    uint32_t y = 0;
    uint32_t width = kDefaultWidth;
    uint32_t height = kDefaultHeight;
    float minZ = 0.0f;
    float maxZ = 1.0f;
};

struct MetalBackendState {
    bool initAttempted = false;
    bool initialized = false;
    bool drawableResized = false;

    SDL_Window* window = nullptr;
    SDL_MetalView metalView = nullptr;
    CAMetalLayer* layer = nil;
    id<MTLDevice> device = nil;
    id<MTLCommandQueue> commandQueue = nil;

    uint32_t drawableWidth = kDefaultWidth;
    uint32_t drawableHeight = kDefaultHeight;

    std::atomic<bool> frameReady{false};
    std::atomic<bool> clearRequested{false};
    std::atomic<uint32_t> frameCount{0};
    std::atomic<uint32_t> nextReport{1};

    std::mutex stateMutex;
    ClearState clear;
    ViewportState viewport;
};

MetalBackendState s_mtl;

void UpdateDrawableSize() {
    if (!s_mtl.window || !s_mtl.layer) {
        return;
    }
    int w = 0, h = 0;
    SDL_Metal_GetDrawableSize(s_mtl.window, &w, &h);
    if (w > 0 && h > 0) {
        s_mtl.drawableWidth = static_cast<uint32_t>(w);
        s_mtl.drawableHeight = static_cast<uint32_t>(h);
        s_mtl.layer.drawableSize = CGSizeMake(w, h);
    }
    s_mtl.drawableResized = false;
}

void PresentFrame() {
    if (!s_mtl.initialized || !s_mtl.layer || !s_mtl.commandQueue) {
        return;
    }

    if (s_mtl.drawableResized) {
        UpdateDrawableSize();
    }

    @autoreleasepool {
        id<CAMetalDrawable> drawable = [s_mtl.layer nextDrawable];
        if (!drawable) {
            return;
        }

        ClearState clear{};
        {
            std::lock_guard<std::mutex> lock(s_mtl.stateMutex);
            clear = s_mtl.clear;
        }
        s_mtl.clearRequested.exchange(false);

        MTLRenderPassDescriptor* passDesc = [MTLRenderPassDescriptor renderPassDescriptor];
        MTLRenderPassColorAttachmentDescriptor* colorAttachment = passDesc.colorAttachments[0];
        colorAttachment.texture = drawable.texture;
        colorAttachment.loadAction = MTLLoadActionClear;
        colorAttachment.storeAction = MTLStoreActionStore;
        colorAttachment.clearColor = MTLClearColorMake(clear.r, clear.g, clear.b, clear.a);

        id<MTLCommandBuffer> commandBuffer = [s_mtl.commandQueue commandBuffer];
        commandBuffer.label = @"TTFrame";
        id<MTLRenderCommandEncoder> encoder = [commandBuffer renderCommandEncoderWithDescriptor:passDesc];
        encoder.label = @"TTClearPass";
        [encoder endEncoding];

        [commandBuffer presentDrawable:drawable];
        [commandBuffer commit];
    }
}

}  // namespace

void metalBackend_Init() {
    if (s_mtl.initAttempted) {
        return;
    }
    s_mtl.initAttempted = true;

    @autoreleasepool {
        if (SDL_Init(SDL_INIT_VIDEO) < 0) {
            std::fprintf(stderr, "[metal] SDL_Init failed: %s\n", SDL_GetError());
            return;
        }

        s_mtl.window = SDL_CreateWindow(
            "Rockstar Table Tennis (macOS / Metal)",
            SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
            kDefaultWidth, kDefaultHeight,
            SDL_WINDOW_METAL | SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
        if (!s_mtl.window) {
            std::fprintf(stderr, "[metal] SDL_CreateWindow(SDL_WINDOW_METAL) failed: %s\n", SDL_GetError());
            return;
        }

        s_mtl.device = MTLCreateSystemDefaultDevice();
        if (!s_mtl.device) {
            std::fprintf(stderr, "[metal] MTLCreateSystemDefaultDevice failed.\n");
            metalBackend_Shutdown();
            return;
        }

        s_mtl.commandQueue = [s_mtl.device newCommandQueue];
        if (!s_mtl.commandQueue) {
            std::fprintf(stderr, "[metal] newCommandQueue failed.\n");
            metalBackend_Shutdown();
            return;
        }

        s_mtl.metalView = SDL_Metal_CreateView(s_mtl.window);
        if (!s_mtl.metalView) {
            std::fprintf(stderr, "[metal] SDL_Metal_CreateView failed: %s\n", SDL_GetError());
            metalBackend_Shutdown();
            return;
        }

        s_mtl.layer = (__bridge CAMetalLayer*)SDL_Metal_GetLayer(s_mtl.metalView);
        if (!s_mtl.layer) {
            std::fprintf(stderr, "[metal] SDL_Metal_GetLayer returned nil.\n");
            metalBackend_Shutdown();
            return;
        }

        s_mtl.layer.device = s_mtl.device;
        s_mtl.layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
        s_mtl.layer.framebufferOnly = YES;
        UpdateDrawableSize();

        s_mtl.initialized = true;
        const char* gpuName = s_mtl.device.name ? [s_mtl.device.name UTF8String] : "Unknown Metal GPU";
        std::fprintf(stdout,
                     "[metal] SDL2 + Metal initialized: %s (%ux%u, pixelFormat=BGRA8Unorm)\n",
                     gpuName, s_mtl.drawableWidth, s_mtl.drawableHeight);
        std::fflush(stdout);
    }
}

void metalBackend_Shutdown() {
    @autoreleasepool {
        s_mtl.layer = nil;
        if (s_mtl.metalView) {
            SDL_Metal_DestroyView(s_mtl.metalView);
            s_mtl.metalView = nullptr;
        }
        s_mtl.commandQueue = nil;
        s_mtl.device = nil;
        if (s_mtl.window) {
            SDL_DestroyWindow(s_mtl.window);
            s_mtl.window = nullptr;
        }
        s_mtl.initialized = false;
    }
}

void metalBackend_Update() {
    metalBackend_Init();
    if (!s_mtl.window) {
        return;
    }

    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) {
            metalBackend_Shutdown();
            SDL_Quit();
            std::exit(0);
        }
        if (ev.type == SDL_WINDOWEVENT &&
            (ev.window.event == SDL_WINDOWEVENT_RESIZED || ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)) {
            s_mtl.drawableResized = true;
        }
    }

    if (s_mtl.frameReady.exchange(false) || s_mtl.clearRequested.load()) {
        PresentFrame();
    }
}

void metalBackend_FinishFrame() {
    const uint32_t count = s_mtl.frameCount.fetch_add(1) + 1;
    uint32_t next = s_mtl.nextReport.load();
    if (count == next) {
        std::fprintf(stderr, "[metal] frame %u finished after %u ms\n", count, SDL_GetTicks());
        s_mtl.nextReport.store(next * 10);
    }
    s_mtl.frameReady.store(true);
}

void metalBackend_MarkFrameReady() {
    s_mtl.frameReady.store(true);
}

void metalBackend_RequestClear() {
    s_mtl.clearRequested.store(true);
}

void metalBackend_SetClearColor(float r, float g, float b, float a) {
    std::lock_guard<std::mutex> lock(s_mtl.stateMutex);
    s_mtl.clear.r = r;
    s_mtl.clear.g = g;
    s_mtl.clear.b = b;
    s_mtl.clear.a = a;
}

void metalBackend_SetClearDepthStencil(float depth, uint32_t stencil) {
    std::lock_guard<std::mutex> lock(s_mtl.stateMutex);
    s_mtl.clear.depth = depth;
    s_mtl.clear.stencil = stencil;
}

void metalBackend_SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height, float minZ, float maxZ) {
    std::lock_guard<std::mutex> lock(s_mtl.stateMutex);
    s_mtl.viewport = {x, y, width, height, minZ, maxZ};
}

bool metalBackend_IsInitialized() {
    return s_mtl.initialized;
}

uint32_t metalBackend_GetFrameCount() {
    return s_mtl.frameCount.load();
}

/* platform/host_window.hpp */

void hostWindow_Update() {
    hostBallTest_Update();
    metalBackend_Update();
}

void hostWindow_FinishFrame() {
    metalBackend_FinishFrame();
}

void hostWindow_Clear() {
    metalBackend_SetClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    metalBackend_RequestClear();
}

#endif
