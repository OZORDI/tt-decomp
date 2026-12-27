/**
 * host_window_macos.mm — the window of the Mac program
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game: there Direct3D owns the screen. A window with a layer for Metal; the renderer
 * (metal_renderer.mm) draws into the layer, also from other threads. The game has its own main loop and does not give it to
 * AppKit: it takes the events once per picture. The installer uses the same window before the game starts.
 */
#include "platform/platform.h"

#if TT_PLATFORM_MACOS

#include "platform/apple/app_window.hpp"
#include "platform/apple/graphics_settings.hpp"
#include "platform/apple/metal_effects.hpp"
#include "platform/apple/metal_objects.hpp"
#include "platform/apple/pointer_rest.hpp"
#include "platform/apple/touch_input.hpp"
#include "platform/apple/touch_menus.hpp"
#include "platform/apple/touch_surface.hpp"
#include "platform/button_script.hpp"
#include "platform/host_ball_test.hpp"
#include "platform/host_sound_test.hpp"
#include "platform/host_window.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#import <QuartzCore/CAMetalLayer.h>

/** The picture of the game. */
@interface GameView : NSView
@end

/** Below it in the window. It takes the mouse and the fingers, also while the picture is in the window that covers the screen. */
@interface GameBackground : NSView
@end

@interface GameWindowDelegate : NSObject <NSApplicationDelegate, NSWindowDelegate>
@end

namespace {

constexpr int kWidth = 1280;
constexpr int kHeight = 720;

struct Window {
    bool                m_wasTried = false;
    bool                m_isGameOn = false;     // the renderer has the layer
    bool                m_isQuitting = false;
    NSWindow*           m_window = nil;
    GameView*           m_view = nil;
    CAMetalLayer*       m_layer = nil;
    GameWindowDelegate* m_delegate = nil;
    NSWindow*           m_cover = nil;          // over all of the screen; see UpdateCover
    bool                m_isFullScreen = false; // not while it changes
    id                  m_activity = nil;       // nobody touches the Mac with a controller in his hands
} s_window;

std::atomic<uint32_t> s_frameCount{0};
std::atomic<uint32_t> s_nextReport{1};
const auto s_start = std::chrono::steady_clock::now();

/** The controls for play stay below the camera housing. For checks, TT_SAFE_AREA="59,0,59,21" sets margins as of a phone. */
void UpdateTouch() {
    NSWindow* const window = s_window.m_view.window;
    touch::Margins margins = {};
    if (window != nil && window == s_window.m_cover) {
        const NSEdgeInsets insets = window.screen.safeAreaInsets;
        margins = {insets.left, insets.top, insets.right, insets.bottom};
    }
    if (const char* const pMargins = std::getenv("TT_SAFE_AREA")) {
        std::sscanf(pMargins, "%lf,%lf,%lf,%lf", &margins.m_left, &margins.m_top, &margins.m_right, &margins.m_bottom);
    }
    touch::LayOut(s_window.m_view.bounds.size, margins, window != nil ? window.backingScaleFactor : 1.0);
}

void UpdateSize() {
    const NSSize size = [s_window.m_view convertSizeToBacking:s_window.m_view.bounds.size];
    if (size.width >= 1.0 && size.height >= 1.0) {
        s_window.m_layer.contentsScale = s_window.m_view.window.backingScaleFactor;
        s_window.m_layer.drawableSize = size;
        UpdateTouch();
    }
}

/** A point of the background in the view of the game, y down. */
CGPoint ToView(NSView* background, NSPoint point) {
    const NSPoint onScreen = [background.window convertPointToScreen:[background convertPoint:point toView:nil]];
    const NSPoint inWindow = [s_window.m_view.window convertPointFromScreen:onScreen];
    const NSPoint inView = [s_window.m_view convertPoint:inWindow fromView:nil];
    return CGPointMake(inView.x, s_window.m_view.bounds.size.height - inView.y);
}

void MoveViewTo(NSWindow* window) {
    s_window.m_view.frame = window.contentView.bounds;
    [window.contentView addSubview:s_window.m_view];
    UpdateSize();
}

/**
 * macOS keeps a window in full screen below the camera housing. With the aspect ratio "Auto" the picture goes up to the
 * edges of the screen: into a second window without a frame, which lets the mouse and the keys through to the first one.
 */
void UpdateCover() {
    NSWindow* const window = s_window.m_window;
    NSScreen* const screen = window.screen;
    // The sign-in screen or a panel of Game Center would be covered.
    const bool hasPanel = NSApp.keyWindow != nil && NSApp.keyWindow != window;
    const bool isWanted = s_window.m_isFullScreen && !hasPanel && screen != nil && screen.safeAreaInsets.top > 0.0 &&
                          graphics::Get(graphics::kAspectRatio) == graphics::kAspectAuto;
    if (!isWanted) {
        if (s_window.m_cover != nil) {
            MoveViewTo(window);
            [window removeChildWindow:s_window.m_cover];
            [s_window.m_cover orderOut:nil];
            s_window.m_cover = nil;
        }
        return;
    }
    if (s_window.m_cover == nil) {
        NSWindow* const cover = [[NSWindow alloc] initWithContentRect:screen.frame styleMask:NSWindowStyleMaskBorderless
                                                              backing:NSBackingStoreBuffered defer:NO];
        cover.releasedWhenClosed = NO;
        cover.backgroundColor = NSColor.blackColor;
        cover.ignoresMouseEvents = YES;
        cover.animationBehavior = NSWindowAnimationBehaviorNone;
        cover.collectionBehavior = NSWindowCollectionBehaviorFullScreenAuxiliary;
        s_window.m_cover = cover;
        [window addChildWindow:cover ordered:NSWindowAbove];
        cover.level = NSMainMenuWindowLevel + 1;    // macOS lays a black bar over the lines beside the camera housing
        MoveViewTo(cover);
    }
    if (!NSEqualRects(s_window.m_cover.frame, screen.frame)) {
        [s_window.m_cover setFrame:screen.frame display:YES];
        UpdateSize();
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
    NSScreen* const screen = s_window.m_window.screen;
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

void MakeMenus() {
    NSMenu* const bar = [NSMenu new];
    const auto addMenu = [bar](NSString* title) {
        NSMenuItem* const item = [NSMenuItem new];
        item.submenu = [[NSMenu alloc] initWithTitle:title];
        [bar addItem:item];
        return item.submenu;
    };
    NSMenu* const app = addMenu(@"Table Tennis");
    [app addItemWithTitle:@"Hide Table Tennis" action:@selector(hide:) keyEquivalent:@"h"];
    NSMenuItem* const others = [app addItemWithTitle:@"Hide Others" action:@selector(hideOtherApplications:) keyEquivalent:@"h"];
    others.keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagOption;
    [app addItemWithTitle:@"Show All" action:@selector(unhideAllApplications:) keyEquivalent:@""];
    [app addItem:NSMenuItem.separatorItem];
    [app addItemWithTitle:@"Quit Table Tennis" action:@selector(terminate:) keyEquivalent:@"q"];
    NSMenu* const window = addMenu(@"Window");
    [window addItemWithTitle:@"Close" action:@selector(performClose:) keyEquivalent:@"w"];
    [window addItemWithTitle:@"Minimize" action:@selector(performMiniaturize:) keyEquivalent:@"m"];
    [window addItemWithTitle:@"Zoom" action:@selector(performZoom:) keyEquivalent:@""];
    NSMenuItem* const full = [window addItemWithTitle:@"Toggle Full Screen" action:@selector(toggleFullScreen:) keyEquivalent:@"f"];
    full.keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagControl;
    NSApp.mainMenu = bar;
    NSApp.windowsMenu = window;
}

/** Without the function that AppKit wants to have the main loop. A scripted check must not take the keyboard away. */
void StartApplication() {
    const bool isScripted = buttonScript_IsUsed();
    [NSApplication sharedApplication];
    NSApp.activationPolicy = isScripted ? NSApplicationActivationPolicyAccessory : NSApplicationActivationPolicyRegular;
    NSWindow.allowsAutomaticWindowTabbing = NO;
    s_window.m_delegate = [GameWindowDelegate new];
    NSApp.delegate = s_window.m_delegate;
    MakeMenus();
    [NSApp finishLaunching];
    if (!isScripted) {
        [NSApp activateIgnoringOtherApps:YES];
    }
    s_window.m_activity = [NSProcessInfo.processInfo
        beginActivityWithOptions:NSActivityUserInitiated | NSActivityIdleDisplaySleepDisabled
                          reason:@"A match is played with a controller"];
}

void Close() {
    metal::SetLayer(nil);
    s_window.m_layer = nil;
    s_window.m_isGameOn = false;
    [s_window.m_cover orderOut:nil];
    s_window.m_cover = nil;
    s_window.m_isFullScreen = false;
    s_window.m_view = nil;
    s_window.m_window.delegate = nil;
    [s_window.m_window close];
    s_window.m_window = nil;
}

/** Gives the window to the renderer, once. Without a window the program goes on; the reason is in the log. */
void StartGame() {
    if (s_window.m_isGameOn || appWindow_Open() == nil) {
        return;
    }
    s_window.m_isGameOn = true;
    touch::Attach(s_window.m_layer);
    UpdateSize();
    metal::SetLayer(s_window.m_layer);
    std::fprintf(stderr, "[metal] window on %s\n", metal::GetDevice().name.UTF8String);
}

}  // namespace

@implementation GameView

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    self.wantsLayer = YES;
    self.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    return self;
}

- (CALayer*)makeBackingLayer {
    CAMetalLayer* const layer = [CAMetalLayer layer];
    layer.device = metal::GetDevice();
    layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    layer.framebufferOnly = YES;
    layer.opaque = YES;
    return layer;
}

- (BOOL)acceptsFirstResponder {
    return YES;
}

/** The game reads the keyboard by itself (host_input.mm). Without this the Mac makes a sound for each key. */
- (void)keyDown:(NSEvent*)event {
    (void)event;
}

- (void)setFrameSize:(NSSize)size {
    [super setFrameSize:size];
    if (s_window.m_isGameOn) {
        UpdateSize();
    }
}

- (void)viewDidChangeBackingProperties {
    [super viewDidChangeBackingProperties];
    if (s_window.m_isGameOn) {
        UpdateSize();
    }
}

@end

@implementation GameBackground

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    __weak GameBackground* const weakSelf = self;
    touch::AddSurface(self, ^(const touch::Contact& contact) {
        GameBackground* const background = weakSelf;
        if (background != nil && s_window.m_isGameOn) {
            touch::Contact inView = contact;
            inView.m_point = ToView(background, NSMakePoint(contact.m_point.x,
                                                            background.bounds.size.height - contact.m_point.y));
            touch::Pass(inView, touch::Source::kFinger);
        }
    });
    [self addTrackingArea:[[NSTrackingArea alloc]
                              initWithRect:NSZeroRect
                                   options:NSTrackingMouseMoved | NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect
                                     owner:self
                                  userInfo:nil]];
    pointer::HideAtRest(self);
    return self;
}

/** AppKit makes such events out of a finger, too. The scripts for checks want no help. */
- (BOOL)isMouseUsed {
    return s_window.m_isGameOn && !touch::IsMouseFromFinger() && !buttonScript_IsUsed();
}

- (CGPoint)getPlace:(NSEvent*)event {
    return ToView(self, [self convertPoint:event.locationInWindow fromView:nil]);
}

/** A click does in the menus what a finger does. */
- (void)pass:(NSEvent*)event as:(touch::Phase)phase {
    constexpr uintptr_t kMouse = UINTPTR_MAX;
    if ([self isMouseUsed]) {
        touch::Pass({kMouse, phase, [self getPlace:event]}, touch::Source::kMouse);
    }
}

- (void)mouseMoved:(NSEvent*)event {
    if ([self isMouseUsed]) {
        touch::Hover([self getPlace:event]);
    }
}

/** A wheel tells lines and not points. The swing of a trackpad after the fingers have gone would select too much. */
- (void)scrollWheel:(NSEvent*)event {
    if ([self isMouseUsed] && event.momentumPhase == NSEventPhaseNone) {
        const CGFloat distance = event.hasPreciseScrollingDeltas
                                     ? event.scrollingDeltaY
                                     : std::clamp(event.scrollingDeltaY, -1.0, 1.0) * touch::kWheelLine;
        touch::Scroll([self getPlace:event], -distance);
    }
}

/** NSView would look for a menu of its own. */
- (void)rightMouseDown:(NSEvent*)event {
    (void)event;
}

- (void)rightMouseUp:(NSEvent*)event {
    (void)event;
    if ([self isMouseUsed]) {
        touch::GoBack();
    }
}

- (void)mouseDown:(NSEvent*)event {
    [self pass:event as:touch::Phase::kBegan];
}

- (void)mouseDragged:(NSEvent*)event {
    [self pass:event as:touch::Phase::kMoved];
}

- (void)mouseUp:(NSEvent*)event {
    [self pass:event as:touch::Phase::kEnded];
}

@end

@implementation GameWindowDelegate

- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication*)application {
    (void)application;
    appWindow_Quit();
    return NSTerminateCancel;
}

- (BOOL)windowShouldClose:(NSWindow*)window {
    (void)window;
    appWindow_Quit();
    return NO;
}

- (void)windowDidEnterFullScreen:(NSNotification*)notification {
    (void)notification;
    s_window.m_isFullScreen = true;
}

- (void)windowWillExitFullScreen:(NSNotification*)notification {
    (void)notification;
    s_window.m_isFullScreen = false;
}

@end

AppWindow* appWindow_Get() {
    return s_window.m_window;
}

AppWindow* appWindow_Open() {
    if (s_window.m_wasTried) {
        return s_window.m_window;
    }
    s_window.m_wasTried = true;
    id<MTLDevice> const device = metal::GetDevice();
    if (device == nil) {
        std::fprintf(stderr, "[metal] this system has no device for Metal\n");
        return nil;
    }
    StartApplication();
    int width;
    int height;
    GetFirstSize(width, height);
    constexpr NSWindowStyleMask kStyle = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable |
                                         NSWindowStyleMaskResizable;
    NSWindow* const window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, width, height) styleMask:kStyle
                                                           backing:NSBackingStoreBuffered defer:NO];
    window.releasedWhenClosed = NO;
    window.title = @"Rockstar Games presents Table Tennis";
    window.backgroundColor = NSColor.blackColor;
    window.collectionBehavior = NSWindowCollectionBehaviorFullScreenPrimary;
    window.delegate = s_window.m_delegate;
    window.contentView = [[GameBackground alloc] initWithFrame:window.contentView.bounds];
    s_window.m_window = window;
    s_window.m_view = [[GameView alloc] initWithFrame:window.contentView.bounds];
    s_window.m_layer = static_cast<CAMetalLayer*>(s_window.m_view.layer);
    [window.contentView addSubview:s_window.m_view];
    [window makeFirstResponder:s_window.m_view];
    [window center];
    if (buttonScript_IsUsed()) {
        [window orderFront:nil];
    } else {
        [window makeKeyAndOrderFront:nil];
    }
    if (StartsInFullScreen()) {
        [window toggleFullScreen:nil];
    }
    return window;
}

void appWindow_Quit() {
    s_window.m_isQuitting = true;       // see appWindow_PollEvents
}

void appWindow_PollEvents(double seconds) {
    NSDate* until = seconds > 0.0 ? [NSDate dateWithTimeIntervalSinceNow:seconds] : NSDate.distantPast;
    while (NSEvent* const event = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:until inMode:NSDefaultRunLoopMode dequeue:YES]) {
        [NSApp sendEvent:event];
        until = NSDate.distantPast;
    }
    if (s_window.m_isQuitting) {
        Close();
        std::exit(0);
    }
}

void hostWindow_Update() {
    hostBallTest_Update();
    hostSoundTest_Update();
    @autoreleasepool {
        StartGame();
        if (s_window.m_window == nil) {
            return;
        }
        appWindow_PollEvents(0.0);
        UpdateCover();
        UpdateScreen();
        touch::Update();
    }
}

/** The renderer has shown the picture already. The log tells of the frames 1, 10, 100 and so on. */
void hostWindow_FinishFrame() {
    touch::menus::FinishPicture();
    const uint32_t count = s_frameCount.fetch_add(1) + 1;
    uint32_t next = s_nextReport.load();
    if (count == next && s_nextReport.compare_exchange_strong(next, next * 10)) {
        const auto time = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - s_start);
        std::fprintf(stderr, "[metal] frame %u finished after %lld ms\n", count, static_cast<long long>(time.count()));
    }
}

/** The renderer draws what the game draws; nothing is missing here. */
void hostWindow_Clear() {}

#endif  // TT_PLATFORM_MACOS
