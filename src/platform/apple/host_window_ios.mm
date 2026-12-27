/**
 * host_window_ios.mm — the app and its window on iPhone and iPad
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. UIKit keeps the first thread for itself, so the game's main loop has a thread of its
 * own, which starts when the window is there. In the background an app may not use Metal: the loop stands still then.
 */
#include "platform/platform.h"

#if TT_PLATFORM_IOS

#include "platform/apple/app_window.hpp"
#include "platform/apple/graphics_settings.hpp"
#include "platform/apple/metal_effects.hpp"
#include "platform/apple/metal_objects.hpp"
#include "platform/apple/touch_input.hpp"
#include "platform/apple/touch_menus.hpp"
#include "platform/host_ball_test.hpp"
#include "platform/host_sound_test.hpp"
#include "platform/host_clock.h"
#include "platform/host_window.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>

#include <pthread.h>

#import <QuartzCore/CAMetalLayer.h>
#import <UIKit/UIKit.h>

/** main of src/rage/core/rage_core_utils.cpp, which CMakeLists.txt gives this name on iOS. */
int hostApp_RunGame(int argc, char** argv);

namespace {

__weak UIWindow* s_window = nil;
int s_argumentCount = 0;
char** s_arguments = nullptr;

std::atomic<uint32_t> s_frameCount{0};
std::atomic<uint32_t> s_nextReport{1};

/** Stops the game's loop between two pictures. */
class Pause {
public:
    void Begin() {
        std::unique_lock lock(m_mutex);
        m_isWanted = true;
        // Between two pictures the loop comes here; while a match is loaded it can take longer than iOS waits.
        m_changed.wait_for(lock, std::chrono::seconds(2), [this] { return m_isStanding; });
    }
    void End() {
        const std::lock_guard lock(m_mutex);
        m_isWanted = false;
        m_changed.notify_all();
    }
    void Obey() {
        std::unique_lock lock(m_mutex);
        if (m_isWanted) {
            m_isStanding = true;
            m_changed.notify_all();
            m_changed.wait(lock, [this] { return !m_isWanted; });
            m_isStanding = false;
        }
    }

private:
    std::mutex m_mutex;
    std::condition_variable m_changed;
    bool m_isWanted = false;
    bool m_isStanding = false;
} s_pause;

void* RunGame(void*) {
    std::exit(hostApp_RunGame(s_argumentCount, s_arguments));
}

void StartGame() {
    static bool s_isStarted = false;
    if (s_isStarted) {
        return;
    }
    s_isStarted = true;
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_attr_setstacksize(&attributes, 8 << 20);        // as the first thread of a Mac program
    pthread_attr_set_qos_class_np(&attributes, QOS_CLASS_USER_INTERACTIVE, 0);
    pthread_t thread;
    if (pthread_create(&thread, &attributes, RunGame, nullptr) != 0) {
        std::fprintf(stderr, "[host] the thread of the game cannot be started\n");
        std::abort();
    }
    pthread_detach(thread);
    pthread_attr_destroy(&attributes);
}

}  // namespace

// ── The window ──────────────────────────────────────────────────────────────

@interface GameView : UIView
@end

@implementation GameView

+ (Class)layerClass {
    return CAMetalLayer.class;
}

/** A mouse or a trackpad at an iPad. Its pointer belongs to the system, which shows and hides it by itself. */
- (instancetype)initWithFrame:(CGRect)frame {
    self = [super initWithFrame:frame];
    UIHoverGestureRecognizer* const hover = [[UIHoverGestureRecognizer alloc] initWithTarget:self action:@selector(hover:)];
    hover.allowedTouchTypes = @[@(UITouchTypeIndirectPointer)];    // not a pencil above the screen
    hover.cancelsTouchesInView = NO;
    [self addGestureRecognizer:hover];
    UIPanGestureRecognizer* const scroll = [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(scroll:)];
    scroll.allowedScrollTypesMask = UIScrollTypeMaskAll;
    scroll.allowedTouchTypes = @[];    // fingers on the screen are for the game
    scroll.cancelsTouchesInView = NO;
    [self addGestureRecognizer:scroll];
    return self;
}

- (void)hover:(UIHoverGestureRecognizer*)hover {
    if (hover.state == UIGestureRecognizerStateBegan || hover.state == UIGestureRecognizerStateChanged) {
        touch::Hover([hover locationInView:self]);
    }
}

- (void)scroll:(UIPanGestureRecognizer*)scroll {
    touch::Scroll([scroll locationInView:self], -[scroll translationInView:self].y);
    [scroll setTranslation:CGPointZero inView:self];
}

- (void)layoutSubviews {
    [super layoutSubviews];
    const CGFloat scale = self.window.screen.nativeScale ?: self.contentScaleFactor;
    self.contentScaleFactor = scale;
    CAMetalLayer* const layer = (CAMetalLayer*)self.layer;
    layer.drawableSize = CGSizeMake(self.bounds.size.width * scale, self.bounds.size.height * scale);
    metal::effects::SetRefreshRate(static_cast<int>(self.window.screen.maximumFramesPerSecond));
    const UIEdgeInsets insets = self.safeAreaInsets;
    touch::LayOut(self.bounds.size, {insets.left, insets.top, insets.right, insets.bottom}, scale);
}

- (void)safeAreaInsetsDidChange {
    [super safeAreaInsetsDidChange];
    [self setNeedsLayout];
}

- (void)pass:(NSSet<UITouch*>*)touches as:(touch::Phase)phase {
    for (UITouch* finger in touches) {
        const bool isMouse = finger.type == UITouchTypeIndirectPointer;
        touch::Pass({reinterpret_cast<uintptr_t>((__bridge void*)finger), phase, [finger locationInView:self]},
                    isMouse ? touch::Source::kMouse : touch::Source::kFinger);
    }
}

- (void)touchesBegan:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    if ((event.buttonMask & UIEventButtonMaskSecondary) != 0 && touches.anyObject.type == UITouchTypeIndirectPointer) {
        touch::GoBack();    // the rest of this click is not known to touch_input.mm and does nothing
        return;
    }
    [self pass:touches as:touch::Phase::kBegan];
}

- (void)touchesMoved:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self pass:touches as:touch::Phase::kMoved];
}

- (void)touchesEnded:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self pass:touches as:touch::Phase::kEnded];
}

- (void)touchesCancelled:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self pass:touches as:touch::Phase::kCancelled];
}

@end

@interface GameViewController : UIViewController
@end

@implementation GameViewController

- (void)loadView {
    GameView* const view = [[GameView alloc] init];
    view.backgroundColor = UIColor.blackColor;
    CAMetalLayer* const layer = (CAMetalLayer*)view.layer;
    layer.device = metal::GetDevice();
    layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    layer.framebufferOnly = YES;
    self.view = view;
    view.multipleTouchEnabled = YES;
    touch::Attach(view.layer);
}

- (UIInterfaceOrientationMask)supportedInterfaceOrientations {
    return UIInterfaceOrientationMaskLandscape;
}

- (BOOL)prefersStatusBarHidden {
    return YES;
}

/** Hidden it would come back with each touch; the edges below make it dim. */
- (BOOL)prefersHomeIndicatorAutoHidden {
    return NO;
}

/** A thumb that slides over an edge does not leave the game at once. */
- (UIRectEdge)preferredScreenEdgesDeferringSystemGestures {
    return UIRectEdgeAll;
}

@end

// ── The app ─────────────────────────────────────────────────────────────────

@interface SceneDelegate : UIResponder <UIWindowSceneDelegate>
@property(nonatomic, strong) UIWindow* window;
@end

@implementation SceneDelegate

- (void)scene:(UIScene*)scene
    willConnectToSession:(UISceneSession*)session
                 options:(UISceneConnectionOptions*)options {
    if (![scene isKindOfClass:UIWindowScene.class]) {
        return;
    }
    self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene*)scene];
    self.window.rootViewController = [[GameViewController alloc] init];
    [self.window makeKeyAndVisible];
    [self.window layoutIfNeeded];
    s_window = self.window;
    metal::SetLayer((CAMetalLayer*)self.window.rootViewController.view.layer);
    UIApplication.sharedApplication.idleTimerDisabled = YES;    // nobody touches the screen with a controller in his hands
    StartGame();
}

- (void)sceneDidEnterBackground:(UIScene*)scene {
    s_pause.Begin();
}

- (void)sceneWillEnterForeground:(UIScene*)scene {
    s_pause.End();
}

@end

@interface AppDelegate : UIResponder <UIApplicationDelegate>
@end

@implementation AppDelegate
@end

int main(int argc, char** argv) {
    s_argumentCount = argc;
    s_arguments = argv;
    @autoreleasepool {
        return UIApplicationMain(argc, argv, nil, NSStringFromClass(AppDelegate.class));
    }
}

// ── The interface ───────────────────────────────────────────────────────────

AppWindow* appWindow_Get() {
    return s_window;
}

/** The main thread asks how bright the screen can get now; it depends on the light in the room. */
static void UpdateHeadroom() {
    UIScreen* const screen = s_window.screen;
    metal::Headroom headroom = {static_cast<float>(screen.currentEDRHeadroom), static_cast<float>(screen.potentialEDRHeadroom),
                                0.0f};
    if (@available(iOS 26.0, *)) {
        if (graphics::Get(graphics::kHdr) == graphics::kHdrNative &&
            s_window.traitCollection.hdrHeadroomUsageLimit == UIHDRHeadroomUsageLimitActive) {
            headroom.m_now = 1.0f;    // the system wants to save power
        }
    }
    metal::UpdateHdr(headroom);
}

/** The game's thread, once per picture. */
void hostWindow_Update() {
    constexpr uint32_t kPicturesBetween = 15;
    hostBallTest_Update();
    if (s_frameCount.load() % kPicturesBetween == 0) {
        dispatch_async(dispatch_get_main_queue(), ^{ UpdateHeadroom(); });
    }
    hostSoundTest_Update();
    touch::Update();
    s_pause.Obey();
}

/** The renderer has shown the picture already. The log tells of the frames 1, 10, 100 and so on. */
void hostWindow_FinishFrame() {
    touch::menus::FinishPicture();
    constexpr uint64_t kTicksPerMillisecond = 49875;
    static const uint64_t s_start = hostClock_ReadTimeBase();
    const uint32_t count = s_frameCount.fetch_add(1) + 1;
    uint32_t next = s_nextReport.load();
    if (count == next && s_nextReport.compare_exchange_strong(next, next * 10)) {
        std::fprintf(stderr, "[metal] frame %u finished after %llu ms\n", count,
                     static_cast<unsigned long long>((hostClock_ReadTimeBase() - s_start) / kTicksPerMillisecond));
    }
}

/** The renderer draws what the game draws; nothing is missing here. */
void hostWindow_Clear() {}

#endif  // TT_PLATFORM_IOS
