/**
 * installer_ios.mm — the installer over the window of the app on iPhone and iPad
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The thread of the game waits while the player is here; the pages are on the main thread.
 */
#include "platform/platform.h"

#if TT_PLATFORM_IOS

#include "platform/apple/app_window.hpp"
#include "platform/apple/install_setup.hpp"
#include "platform/apple/installer_sounds.hpp"
#include "platform/apple/installer_view.hpp"
#include "platform/host_installer.h"

#include "installer/mods.hpp"

#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

@interface InstallerViewController : UIViewController <InstallerHost, UIDocumentPickerDelegate>
- (instancetype)initWithPlace:(const installer::InstallPlace&)place done:(void (^)(void))done;
@end

@implementation InstallerViewController {
    installer::InstallPlace _place;
    void (^_done)(void);
    InstallerScreen* _screen;
    CADisplayLink* _link;
    UIBackgroundTaskIdentifier _task;
    bool _isSecondClick;
}

- (instancetype)initWithPlace:(const installer::InstallPlace&)place done:(void (^)(void))done {
    self = [super initWithNibName:nil bundle:nil];
    _place = place;
    _done = done;
    _task = UIBackgroundTaskInvalid;
    self.modalPresentationStyle = UIModalPresentationFullScreen;
    return self;
}

- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor = UIColor.blackColor;
    _link = [CADisplayLink displayLinkWithTarget:self selector:@selector(update)];
    _link.preferredFrameRateRange = CAFrameRateRangeMake(30.0f, 60.0f, 60.0f);
    [_link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
    _screen = [[InstallerScreen alloc] initWithHost:self place:_place];
    [self.view.layer addSublayer:_screen.layer];
    UIHoverGestureRecognizer* const hover = [[UIHoverGestureRecognizer alloc] initWithTarget:self action:@selector(hover:)];
    hover.allowedTouchTypes = @[@(UITouchTypeIndirectPointer)];    // a mouse or a trackpad, but not a pencil above the screen
    hover.cancelsTouchesInView = NO;
    [self.view addGestureRecognizer:hover];
    NSNotificationCenter* const center = NSNotificationCenter.defaultCenter;
    [center addObserver:self selector:@selector(suspend) name:UIApplicationDidEnterBackgroundNotification object:nil];
    [center addObserver:self selector:@selector(resume) name:UIApplicationWillEnterForegroundNotification object:nil];
}

- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews];
    [_screen layOutInSize:self.view.bounds.size safeArea:UIEdgeInsetsInsetRect(self.view.bounds, self.view.safeAreaInsets)
                    scale:self.view.window.screen.nativeScale ?: 2.0];
}

- (void)update {
    [_screen update];
}

/** A little time to finish the file that is being written. */
- (void)suspend {
    UIApplication* const app = UIApplication.sharedApplication;
    if (_task == UIBackgroundTaskInvalid) {
        __weak InstallerViewController* const weakSelf = self;
        _task = [app beginBackgroundTaskWithExpirationHandler:^{ [weakSelf endTask]; }];
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 8 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{ [weakSelf endTask]; });
    }
    [_screen suspend];
}

- (void)endTask {
    if (_task != UIBackgroundTaskInvalid) {
        [UIApplication.sharedApplication endBackgroundTask:_task];
        _task = UIBackgroundTaskInvalid;
    }
}

- (void)resume {
    [self endTask];
    [_screen resume];
}

- (void)hover:(UIHoverGestureRecognizer*)hover {
    if (hover.state == UIGestureRecognizerStateBegan || hover.state == UIGestureRecognizerStateChanged) {
        [_screen movePointerTo:[hover locationInView:self.view]];
    }
}

- (void)touchesBegan:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    // At the end of a click its button is not known any more.
    _isSecondClick = (event.buttonMask & UIEventButtonMaskSecondary) != 0 && touches.anyObject.type == UITouchTypeIndirectPointer;
}

- (void)touchesEnded:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    (void)event;
    if (_isSecondClick) {    // back, as in the menus of the game
        _isSecondClick = false;
        [_screen press:InstallerKey::kBack];
        return;
    }
    [_screen tapAt:[touches.anyObject locationInView:self.view]];
}

- (void)pressesBegan:(NSSet<UIPress*>*)presses withEvent:(UIPressesEvent*)event {
    for (UIPress* press in presses) {
        switch (press.key.keyCode) {
        case UIKeyboardHIDUsageKeyboardUpArrow:       [_screen press:InstallerKey::kUp]; break;
        case UIKeyboardHIDUsageKeyboardDownArrow:     [_screen press:InstallerKey::kDown]; break;
        case UIKeyboardHIDUsageKeyboardReturnOrEnter:
        case UIKeyboardHIDUsageKeyboardSpacebar:      [_screen press:InstallerKey::kAccept]; break;
        case UIKeyboardHIDUsageKeyboardEscape:        [_screen press:InstallerKey::kBack]; break;
        case UIKeyboardHIDUsageKeyboardX:             [_screen press:InstallerKey::kOther]; break;
        default:                                      [super pressesBegan:presses withEvent:event]; break;
        }
    }
}

- (UIInterfaceOrientationMask)supportedInterfaceOrientations {
    return UIInterfaceOrientationMaskLandscape;
}

- (BOOL)prefersStatusBarHidden {
    return YES;
}

// ── What the pages want ─────────────────────────────────────────────────────

/** Many images have no type that the system knows, so every file can be chosen. The file is read where it is. */
- (void)installerWantsFile:(BOOL)isFolder {
    UIDocumentPickerViewController* const picker = [[UIDocumentPickerViewController alloc]
        initForOpeningContentTypes:isFolder ? @[UTTypeFolder] : @[UTTypeDiskImage, UTTypeData] asCopy:NO];
    picker.delegate = self;
    [self presentViewController:picker animated:YES completion:nil];
}

- (void)documentPicker:(UIDocumentPickerViewController*)controller didPickDocumentsAtURLs:(NSArray<NSURL*>*)urls {
    (void)controller;
    if (urls.firstObject != nil) {
        [_screen useFile:urls.firstObject];
    }
}

- (void)installerIsDone {
    [_link invalidate];
    _link = nil;
    [NSNotificationCenter.defaultCenter removeObserver:self];
    [self endTask];
    sounds::Stop();
    void (^const done)(void) = _done;
    [self dismissViewControllerAnimated:NO completion:done];
}

/** An app does not end itself here. */
- (void)installerWantsToQuit {}

@end

void hostInstaller_Run(void) {
    const installer::InstallPlace place = installSetup_GetPlace();
    if (place.m_root.empty()) {
        return;
    }
    installer::MakeModsFolder(place);           // so that the app Files shows it from the start
    if (installSetup_GetState(place) == installer::InstallState::kReady && !installer::NeedModsUpdate(place)) {
        return;
    }
    dispatch_semaphore_t const isDone = dispatch_semaphore_create(0);
    dispatch_async(dispatch_get_main_queue(), ^{
        InstallerViewController* const controller = [[InstallerViewController alloc] initWithPlace:place done:^{ dispatch_semaphore_signal(isDone); }];
        [appWindow_Get().rootViewController presentViewController:controller animated:NO completion:nil];
    });
    dispatch_semaphore_wait(isDone, DISPATCH_TIME_FOREVER);
}

#endif  // TT_PLATFORM_IOS
