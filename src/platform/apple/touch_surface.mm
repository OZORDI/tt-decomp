/**
 * touch_surface.mm — the fingers on a view of the Mac program
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. AppKit gives the fingers on a screen to gesture recognizers only, not to the view and not
 * to its window (technical note TN3216). So this is a recognizer that recognizes nothing and passes each finger on.
 */
#include "platform/platform.h"

#if TT_PLATFORM_MACOS

#include "platform/apple/touch_surface.hpp"

namespace {

/** The events of the mouse come after the finger, a tap only when it is lifted. */
constexpr NSTimeInterval kMouseDelay = 0.7;

NSTimeInterval s_lastContact = -kMouseDelay;

}  // namespace

@interface TouchSurface : NSGestureRecognizer
@property(nonatomic, copy) void (^onContact)(const touch::Contact& contact);
@end

@implementation TouchSurface {
    NSMutableSet* _fingers;     // the identities of those that began here
}

- (instancetype)initWithTarget:(id)target action:(SEL)action {
    self = [super initWithTarget:target action:action];
    _fingers = [NSMutableSet set];
    self.allowedTouchTypes = NSTouchTypeMaskDirect;
    return self;
}

- (BOOL)isOnTop:(NSTouch*)finger {
    NSView* const top = self.view.window.contentView;
    NSView* hit = [top hitTest:[finger locationInView:top.superview]];
    while (hit != nil && hit != self.view) {
        for (NSGestureRecognizer* recognizer in hit.gestureRecognizers) {
            if ([recognizer isKindOfClass:TouchSurface.class]) {
                return NO;
            }
        }
        hit = hit.superview;
    }
    return hit != nil;
}

- (void)pass:(NSEvent*)event from:(NSTouchPhase)phase as:(touch::Phase)contactPhase {
    s_lastContact = NSProcessInfo.processInfo.systemUptime;
    for (NSTouch* finger in [event touchesMatchingPhase:phase inView:self.view]) {
        if (finger.type != NSTouchTypeDirect) {
            continue;
        }
        const id identity = finger.identity;
        if (contactPhase == touch::Phase::kBegan) {
            if (![self isOnTop:finger]) {
                continue;
            }
            [_fingers addObject:identity];
        } else if (![_fingers containsObject:identity]) {
            continue;
        }
        NSPoint point = [finger locationInView:self.view];
        if (!self.view.isFlipped) {
            point.y = self.view.bounds.size.height - point.y;
        }
        if (contactPhase == touch::Phase::kEnded || contactPhase == touch::Phase::kCancelled) {
            [_fingers removeObject:identity];
        }
        self.onContact({static_cast<uintptr_t>([identity hash]), contactPhase, point});
    }
}

/** A recognizer without an end would keep all others in the program waiting. */
- (void)finishAs:(NSGestureRecognizerState)state {
    if (_fingers.count == 0) {
        self.state = self.state == NSGestureRecognizerStatePossible ? NSGestureRecognizerStateFailed : state;
    }
}

- (void)touchesBeganWithEvent:(NSEvent*)event {
    [super touchesBeganWithEvent:event];
    [self pass:event from:NSTouchPhaseBegan as:touch::Phase::kBegan];
    if (_fingers.count != 0 && self.state == NSGestureRecognizerStatePossible) {
        self.state = NSGestureRecognizerStateBegan;
    } else {
        [self finishAs:NSGestureRecognizerStateEnded];
    }
}

- (void)touchesMovedWithEvent:(NSEvent*)event {
    [super touchesMovedWithEvent:event];
    [self pass:event from:NSTouchPhaseMoved as:touch::Phase::kMoved];
}

- (void)touchesEndedWithEvent:(NSEvent*)event {
    [super touchesEndedWithEvent:event];
    [self pass:event from:NSTouchPhaseEnded as:touch::Phase::kEnded];
    [self finishAs:NSGestureRecognizerStateEnded];
}

- (void)touchesCancelledWithEvent:(NSEvent*)event {
    [super touchesCancelledWithEvent:event];
    [self pass:event from:NSTouchPhaseCancelled as:touch::Phase::kCancelled];
    [self finishAs:NSGestureRecognizerStateCancelled];
}

/** The mouse is for the view. */
- (void)mouseDown:(NSEvent*)event {
    [super mouseDown:event];
    if (_fingers.count == 0) {
        self.state = NSGestureRecognizerStateFailed;
    }
}

/** AppKit does not tell of fingers that were still down when the gesture ended from outside. */
- (void)reset {
    [super reset];
    NSSet* const left = [_fingers copy];
    [_fingers removeAllObjects];
    for (id identity in left) {
        self.onContact({static_cast<uintptr_t>([identity hash]), touch::Phase::kCancelled, CGPointZero});
    }
}

- (BOOL)canPreventGestureRecognizer:(NSGestureRecognizer*)recognizer {
    (void)recognizer;
    return NO;
}

- (BOOL)canBePreventedByGestureRecognizer:(NSGestureRecognizer*)recognizer {
    (void)recognizer;
    return NO;
}

@end

namespace touch {

void AddSurface(NSView* view, void (^onContact)(const Contact& contact)) {
    TouchSurface* const surface = [[TouchSurface alloc] initWithTarget:nil action:nil];
    surface.onContact = onContact;
    [view addGestureRecognizer:surface];
}

bool IsMouseFromFinger() {
    return NSProcessInfo.processInfo.systemUptime - s_lastContact < kMouseDelay;
}

}  // namespace touch

#endif  // TT_PLATFORM_MACOS
