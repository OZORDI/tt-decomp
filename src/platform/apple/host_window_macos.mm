/**
 * host_window_macos.mm — the window of the Mac program
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game: there Direct3D owns the screen. A window of SDL2 with a layer for Metal; the renderer
 * (metal_renderer.mm) draws into the layer, also from other threads.
 */
#include "platform/platform.h"

#if TT_PLATFORM_MACOS

#include "platform/apple/app_window.hpp"
#include "platform/apple/graphics_settings.hpp"
#include "platform/apple/metal_effects.hpp"
#include "platform/apple/metal_objects.hpp"
#include "platform/button_script.hpp"
#include "platform/host_ball_test.hpp"
#include "platform/host_sound_test.hpp"
#include "platform/host_window.hpp"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include <SDL.h>
#include <SDL_metal.h>
#include <SDL_syswm.h>

namespace {

constexpr int kWidth = 1280;
constexpr int kHeight = 720;

struct Window {
    bool          m_wasTried = false;
    SDL_Window*   m_pWindow = nullptr;
    SDL_MetalView m_view = nullptr;
    CAMetalLayer* m_layer = nil;
} s_window;

std::atomic<uint32_t> s_frameCount{0};
std::atomic<uint32_t> s_nextReport{1};

void UpdateSize() {
    int width = 0;
    int height = 0;
    SDL_Metal_GetDrawableSize(s_window.m_pWindow, &width, &height);
    if (width > 0 && height > 0) {
        s_window.m_layer.drawableSize = CGSizeMake(width, height);
    }
}

/** What the screen can show now; it changes with its brightness, and an HDR screen can come or go. */
metal::Headroom GetHeadroom(NSScreen* screen) {
    if (screen == nil) {
        return {1.0f, 1.0f, 0.0f};
    }
    metal::Headroom headroom = {static_cast<float>(screen.maximumExtendedDynamicRangeColorComponentValue),
                                static_cast<float>(screen.maximumPotentialExtendedDynamicRangeColorComponentValue),
                                static_cast<float>(screen.maximumReferenceExtendedDynamicRangeColorComponentValue)};
    if (@available(macOS 26.0, *)) {
        if (graphics::Get(graphics::kHdr) == graphics::kHdrNative && NSApp.applicationShouldSuppressHighDynamicRangeContent) {
            headroom.m_now = 1.0f;    // the system wants it dark, for example while another app is in use
        }
    }
    return headroom;
}

/** The screen can become another one when the window moves. */
void UpdateScreen() {
    const BOOL waits = graphics::Get(graphics::kVSync) != 0;
    if (s_window.m_layer.displaySyncEnabled != waits) {
        s_window.m_layer.displaySyncEnabled = waits;
    }
    NSScreen* const screen = appWindow_Get().screen;
    metal::effects::SetRefreshRate(screen != nil ? static_cast<int>(screen.maximumFramesPerSecond) : 0);
    metal::UpdateHdr(GetHeadroom(screen));
}

/** For checks, the variable TT_WINDOW_SIZE sets another size: "1600x686". */
void GetFirstSize(int& width, int& height) {
    width = kWidth;
    height = kHeight;
    if (const char* const pSize = std::getenv("TT_WINDOW_SIZE")) {
        std::sscanf(pSize, "%dx%d", &width, &height);
    }
}

/** macOS turns its Game Mode on for an app that asks for it, but only in full screen. Control-Command-F leaves it. */
bool StartsInFullScreen() {
    return !buttonScript_IsUsed() && std::getenv("TT_WINDOW_SIZE") == nullptr &&
           [[NSBundle.mainBundle objectForInfoDictionaryKey:@"LSSupportsGameMode"] boolValue];
}

void Close() {
    metal::SetLayer(nil);
    s_window.m_layer = nil;
    if (s_window.m_view != nullptr) {
        SDL_Metal_DestroyView(s_window.m_view);
        s_window.m_view = nullptr;
    }
    if (s_window.m_pWindow != nullptr) {
        SDL_DestroyWindow(s_window.m_pWindow);
        s_window.m_pWindow = nullptr;
    }
}

/** Once. Without a window the program goes on; the reason is in the log. */
void Open() {
    if (s_window.m_wasTried) {
        return;
    }
    s_window.m_wasTried = true;
    id<MTLDevice> const device = metal::GetDevice();
    if (device == nil) {
        std::fprintf(stderr, "[metal] this system has no device for Metal\n");
        return;
    }
    int width;
    int height;
    GetFirstSize(width, height);
    if (buttonScript_IsUsed()) {
        SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
        SDL_SetHint(SDL_HINT_WINDOW_NO_ACTIVATION_WHEN_SHOWN, "1");
    }
    if (SDL_Init(SDL_INIT_VIDEO) == 0) {
        s_window.m_pWindow = SDL_CreateWindow("Rockstar Games presents Table Tennis", SDL_WINDOWPOS_CENTERED,
                                              SDL_WINDOWPOS_CENTERED, width, height,
                                              SDL_WINDOW_METAL | SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE |
                                                  SDL_WINDOW_ALLOW_HIGHDPI);
    }
    if (s_window.m_pWindow != nullptr) {
        s_window.m_view = SDL_Metal_CreateView(s_window.m_pWindow);
    }
    if (s_window.m_view != nullptr) {
        s_window.m_layer = (__bridge CAMetalLayer*)SDL_Metal_GetLayer(s_window.m_view);
    }
    if (s_window.m_layer == nil) {
        std::fprintf(stderr, "[metal] no window: %s\n", SDL_GetError());
        Close();
        return;
    }
    s_window.m_layer.device = device;
    s_window.m_layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    s_window.m_layer.framebufferOnly = YES;
    if (StartsInFullScreen() && SDL_SetWindowFullscreen(s_window.m_pWindow, SDL_WINDOW_FULLSCREEN_DESKTOP) != 0) {
        std::fprintf(stderr, "[metal] no full screen: %s\n", SDL_GetError());
    }
    UpdateSize();
    metal::SetLayer(s_window.m_layer);
    std::fprintf(stderr, "[metal] window on %s\n", device.name.UTF8String);
}

}  // namespace

AppWindow* appWindow_Get() {
    SDL_SysWMinfo info;
    SDL_VERSION(&info.version);
    if (s_window.m_pWindow == nullptr || SDL_GetWindowWMInfo(s_window.m_pWindow, &info) != SDL_TRUE) {
        return nil;
    }
    return info.info.cocoa.window;
}

void hostWindow_Update() {
    hostBallTest_Update();
    hostSoundTest_Update();
    @autoreleasepool {
        Open();
        if (s_window.m_pWindow == nullptr) {
            return;
        }
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                Close();
                SDL_Quit();
                std::exit(0);
            }
            if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                UpdateSize();
            }
        }
        UpdateScreen();
    }
}

/** The renderer has shown the picture already. The log tells of the frames 1, 10, 100 and so on. */
void hostWindow_FinishFrame() {
    const uint32_t count = s_frameCount.fetch_add(1) + 1;
    uint32_t next = s_nextReport.load();
    if (count == next && s_nextReport.compare_exchange_strong(next, next * 10)) {
        std::fprintf(stderr, "[metal] frame %u finished after %u ms\n", count, SDL_GetTicks());
    }
}

/** The renderer draws what the game draws; nothing is missing here. */
void hostWindow_Clear() {}

#endif  // TT_PLATFORM_MACOS
