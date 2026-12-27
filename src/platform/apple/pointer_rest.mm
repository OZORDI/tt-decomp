/**
 * pointer_rest.mm — a pointer that hides while the mouse rests on a view
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. NSCursor counts each hide and wants as many calls of unhide; one that is missing leaves the
 * Mac without a pointer. setHiddenUntilMouseMoves: does not count, and the system itself shows the pointer again.
 */
#include "platform/platform.h"

#if TT_PLATFORM_MACOS

#include "platform/apple/pointer_rest.hpp"

#include "platform/apple/touch_surface.hpp"

#import <objc/runtime.h>

namespace {

constexpr NSTimeInterval kRest = 2.0;

}  // namespace

/** Owns the tracking area, so that the view does not have to know of it. */
@interface PointerRest : NSObject
@end

@implementation PointerRest {
    __weak NSView* _view;
    NSTimer*       _timer;
    NSTimeInterval _lastMove;
}

- (instancetype)initWithView:(NSView*)view {
    self = [super init];
    _view = view;
    [view addTrackingArea:[[NSTrackingArea alloc]
                              initWithRect:NSZeroRect
                                   options:NSTrackingMouseMoved | NSTrackingMouseEnteredAndExited | NSTrackingActiveInKeyWindow |
                                           NSTrackingInVisibleRect
                                     owner:self
                                  userInfo:nil]];
    NSNotificationCenter* const center = NSNotificationCenter.defaultCenter;
    [center addObserver:self selector:@selector(windowGetsKeys:) name:NSWindowDidBecomeKeyNotification object:nil];
    for (NSNotificationName name in @[NSWindowDidResignKeyNotification, NSWindowWillCloseNotification]) {
        [center addObserver:self selector:@selector(windowGoes:) name:name object:nil];
    }
    for (NSNotificationName name in @[NSApplicationDidResignActiveNotification, NSApplicationWillTerminateNotification]) {
        [center addObserver:self selector:@selector(show) name:name object:nil];
    }
    return self;
}

- (void)dealloc {
    [_timer invalidate];
}

- (BOOL)canHide {
    NSView* const view = _view;
    NSWindow* const window = view.window;
    if (window == nil || !NSApp.active || !window.keyWindow || window.attachedSheet != nil || NSApp.modalWindow != nil ||
        NSEvent.pressedMouseButtons != 0) {
        return NO;
    }
    const NSPoint place = window.mouseLocationOutsideOfEventStream;
    return NSPointInRect(place, window.contentLayoutRect) &&    // without the title bar, also where the view lies below it
           NSPointInRect([view convertPoint:place fromView:nil], view.visibleRect) &&
           [NSWindow windowNumberAtPoint:NSEvent.mouseLocation belowWindowWithWindowNumber:0] == window.windowNumber;
}

/** A timer of the usual mode of the run loop: while a menu is open it waits. */
- (void)waitFor:(NSTimeInterval)seconds {
    [_timer invalidate];
    __weak PointerRest* const weakSelf = self;
    _timer = [NSTimer timerWithTimeInterval:seconds repeats:NO block:^(NSTimer*) {
        [weakSelf finishRest];
    }];
    [NSRunLoop.mainRunLoop addTimer:_timer forMode:NSDefaultRunLoopMode];
}

/** The timer is not set anew with each movement. */
- (void)finishRest {
    _timer = nil;
    const NSTimeInterval left = kRest - (NSProcessInfo.processInfo.systemUptime - _lastMove);
    if (left > 0.0) {
        [self waitFor:left];
    } else if ([self canHide]) {
        [NSCursor setHiddenUntilMouseMoves:YES];
    } else if (_view.window.keyWindow) {
        [self waitFor:kRest];    // perhaps a button is held
    }
}

- (void)startRest {
    _lastMove = NSProcessInfo.processInfo.systemUptime;
    if (_timer == nil) {
        [self waitFor:kRest];
    }
}

- (void)show {
    [_timer invalidate];
    _timer = nil;
    [NSCursor setHiddenUntilMouseMoves:NO];
}

- (void)mouseMoved:(NSEvent*)event {
    (void)event;
    if (!touch::IsMouseFromFinger()) {
        [self startRest];
    } else if ([self canHide]) {
        [NSCursor setHiddenUntilMouseMoves:YES];
    }
}

- (void)mouseEntered:(NSEvent*)event {
    (void)event;
    [self startRest];
}

- (void)mouseExited:(NSEvent*)event {
    (void)event;
    [self show];
}

- (void)windowGetsKeys:(NSNotification*)notification {
    if (notification.object == _view.window) {
        [self startRest];
    }
}

- (void)windowGoes:(NSNotification*)notification {
    if (notification.object == _view.window) {
        [self show];
    }
}

@end

namespace pointer {

void HideAtRest(NSView* view) {
    static const char s_key = 0;
    objc_setAssociatedObject(view, &s_key, [[PointerRest alloc] initWithView:view], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

}  // namespace pointer

#endif  // TT_PLATFORM_MACOS
