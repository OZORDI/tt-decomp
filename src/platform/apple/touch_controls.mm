/**
 * touch_controls.mm — a controller drawn on the screen of iPhone and iPad
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The left half of the screen is the left stick: its middle is where the finger comes down.
 * Tapping twice and holding presses it, as for a serve. On the right are the four buttons for the spins; a finger can slide
 * from one to the next. The shoulder buttons and triggers are in the upper corners, for the index fingers, because the game
 * wants them held together with a spin.
 */
#include "platform/platform.h"

#if TT_PLATFORM_IOS

#include "platform/apple/touch_controls.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

#import <GameController/GameController.h>
#import <QuartzCore/QuartzCore.h>

namespace {

enum Group { kSpins, kCorners, kSmall };

constexpr uint16_t kLeftTrigger = 0;    // these have no bit of their own
constexpr uint16_t kRightTrigger = 0;

struct Description {
    const char* m_label;
    uint16_t    m_mask;
    Group       m_group;
    uint32_t    m_color;
};
enum ControlIndex { kA, kB, kX, kY, kLeftBumper, kRightBumper, kLeftPull, kRightPull, kStart, kBack, kControlCount };
constexpr Description kControls[kControlCount] = {
    {"A", XINPUT_GAMEPAD_A, kSpins, 0x7CC04B},
    {"B", XINPUT_GAMEPAD_B, kSpins, 0xE5484D},
    {"X", XINPUT_GAMEPAD_X, kSpins, 0x4A90E2},
    {"Y", XINPUT_GAMEPAD_Y, kSpins, 0xF5C518},
    {"LB", XINPUT_GAMEPAD_LEFT_SHOULDER, kCorners, 0xFFFFFF},
    {"RB", XINPUT_GAMEPAD_RIGHT_SHOULDER, kCorners, 0xFFFFFF},
    {"LT", kLeftTrigger, kCorners, 0xFFFFFF},
    {"RT", kRightTrigger, kCorners, 0xFFFFFF},
    {"START", XINPUT_GAMEPAD_START, kSmall, 0xFFFFFF},
    {"BACK", XINPUT_GAMEPAD_BACK, kSmall, 0xFFFFFF},
};

// Points of UIKit.
constexpr CGFloat kSpinRadius = 31.0;
constexpr CGFloat kSpinDistance = 58.0;    // from the middle of the four
constexpr CGFloat kStickRadius = 62.0;
constexpr CGFloat kKnobRadius = 28.0;
constexpr CGFloat kMargin = 18.0;
constexpr CGFloat kReach = 12.0;           // around a button where a finger still counts

constexpr CFTimeInterval kShortestPress = 0.06;    // so that the game sees a tap between two of its looks

/** What the game's thread reads. */
struct Held {
    bool           m_isShown = false;
    bool           m_isDown[kControlCount] = {};
    CFTimeInterval m_until[kControlCount] = {};    // the end of a short tap
    float          m_stickX = 0.0f, m_stickY = 0.0f;
    bool           m_isStickPressed = false;
};
std::mutex& s_mutex = *new std::mutex;    // never destroyed, the game's thread can outlive the static objects
Held        s_held;

UIColor* ToColor(uint32_t color, CGFloat alpha) {
    return [UIColor colorWithRed:((color >> 16) & 0xFF) / 255.0 green:((color >> 8) & 0xFF) / 255.0
                            blue:(color & 0xFF) / 255.0 alpha:alpha];
}

/** TT_TOUCH=1 shows the controls also next to a controller, as the simulator has that of the Mac, and logs what they do. */
bool IsTested() {
    static const char* const s_pTouch = std::getenv("TT_TOUCH");
    return s_pTouch != nullptr && s_pTouch[0] == '1';
}

bool HasController() {
    if (IsTested()) {
        return false;
    }
    for (GCController* controller in GCController.controllers) {
        if (controller.extendedGamepad != nil) {
            return true;
        }
    }
    return false;
}

}  // namespace

@interface TouchControls : UIView
@end

@implementation TouchControls {
    CAShapeLayer*                _shapes[kControlCount];
    CATextLayer*                 _labels[kControlCount];
    CGRect                       _places[kControlCount];
    CAShapeLayer*                _base;
    CAShapeLayer*                _knob;
    CGPoint                      _rest;
    CGPoint                      _middle;
    UITouch*                     _stickTouch;
    NSMapTable<UITouch*, NSNumber*>* _touches;    // to the control that each finger holds
    UIImpactFeedbackGenerator*   _feedback;
}

- (instancetype)init {
    self = [super initWithFrame:CGRectZero];
    self.multipleTouchEnabled = YES;
    self.backgroundColor = UIColor.clearColor;
    _touches = [NSMapTable strongToStrongObjectsMapTable];
    _feedback = [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleLight];
    _base = [CAShapeLayer layer];
    _knob = [CAShapeLayer layer];
    _base.fillColor = [UIColor colorWithWhite:0.0 alpha:0.25].CGColor;
    _base.strokeColor = [UIColor colorWithWhite:1.0 alpha:0.35].CGColor;
    _base.lineWidth = 2.0;
    _knob.fillColor = [UIColor colorWithWhite:1.0 alpha:0.35].CGColor;
    [self.layer addSublayer:_base];
    [self.layer addSublayer:_knob];
    for (int i = 0; i < kControlCount; ++i) {
        _shapes[i] = [CAShapeLayer layer];
        _shapes[i].lineWidth = 2.0;
        _labels[i] = [CATextLayer layer];
        _labels[i].string = @(kControls[i].m_label);
        _labels[i].font = (__bridge CFTypeRef)[UIFont systemFontOfSize:12.0 weight:UIFontWeightBold];
        _labels[i].fontSize = kControls[i].m_group == kSpins ? 24.0 : kControls[i].m_group == kCorners ? 16.0 : 10.0;
        _labels[i].alignmentMode = kCAAlignmentCenter;
        [self.layer addSublayer:_shapes[i]];
        [_shapes[i] addSublayer:_labels[i]];
        [self showControl:i isDown:NO];
    }
    NSNotificationCenter* const center = NSNotificationCenter.defaultCenter;
    for (NSNotificationName name in @[GCControllerDidConnectNotification, GCControllerDidDisconnectNotification]) {
        [center addObserver:self selector:@selector(updateVisibility) name:name object:nil];
    }
    [center addObserver:self selector:@selector(releaseAll) name:UIApplicationWillResignActiveNotification object:nil];
    [self updateVisibility];
    return self;
}

- (void)updateVisibility {
    const bool isShown = !HasController();
    self.hidden = !isShown;
    [self releaseAll];
    const std::lock_guard<std::mutex> lock(s_mutex);
    s_held.m_isShown = isShown;
}

/** Without the animations that layers have by themselves. */
- (void)change:(void (^)(void))change {
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    change();
    [CATransaction commit];
}

- (void)showControl:(int)index isDown:(BOOL)isDown {
    const uint32_t color = kControls[index].m_color;
    _shapes[index].fillColor = isDown ? ToColor(color, 0.55).CGColor : [UIColor colorWithWhite:0.0 alpha:0.3].CGColor;
    _shapes[index].strokeColor = ToColor(color, isDown ? 1.0 : 0.55).CGColor;
    _labels[index].foregroundColor = ToColor(isDown ? 0xFFFFFF : color, 0.9).CGColor;
}

- (void)layoutSubviews {
    [super layoutSubviews];
    const CGRect area = UIEdgeInsetsInsetRect(self.bounds, self.safeAreaInsets);
    const CGFloat left = CGRectGetMinX(area) + kMargin;
    const CGFloat right = CGRectGetMaxX(area) - kMargin;
    const CGFloat top = CGRectGetMinY(area) + kMargin;
    const CGFloat bottom = CGRectGetMaxY(area) - kMargin;
    const CGFloat reach = kSpinDistance + kSpinRadius;
    // On an iPad the thumbs are not in the lower corners but higher.
    const CGFloat lift = std::max<CGFloat>(0.0, (CGRectGetHeight(area) - 500.0) * 0.25);
    const CGPoint middle = CGPointMake(right - reach, bottom - reach - lift);
    const auto round = [](CGFloat x, CGFloat y) {
        return CGRectMake(x - kSpinRadius, y - kSpinRadius, 2.0 * kSpinRadius, 2.0 * kSpinRadius);
    };
    const CGSize corner = CGSizeMake(78.0, 42.0);
    const CGSize small = CGSizeMake(54.0, 26.0);
    const CGFloat gap = 12.0;
    _places[kA] = round(middle.x, middle.y + kSpinDistance);
    _places[kB] = round(middle.x + kSpinDistance, middle.y);
    _places[kX] = round(middle.x - kSpinDistance, middle.y);
    _places[kY] = round(middle.x, middle.y - kSpinDistance);
    _places[kLeftPull] = {{left, top}, corner};
    _places[kLeftBumper] = {{left + corner.width + gap, top}, corner};
    _places[kRightPull] = {{right - corner.width, top}, corner};
    _places[kRightBumper] = {{right - 2.0 * corner.width - gap, top}, corner};
    _places[kBack] = {{CGRectGetMidX(area) - small.width - gap * 0.5, bottom - small.height}, small};
    _places[kStart] = {{CGRectGetMidX(area) + gap * 0.5, bottom - small.height}, small};
    _rest = CGPointMake(left + kStickRadius + 14.0, bottom - kStickRadius - 14.0 - lift);
    [self change:^{
        for (int i = 0; i < kControlCount; ++i) {
            const CGSize size = self->_places[i].size;
            const CGFloat height = std::ceil(self->_labels[i].fontSize * 1.2);
            self->_shapes[i].frame = self->_places[i];
            self->_shapes[i].path = [UIBezierPath bezierPathWithRoundedRect:self->_shapes[i].bounds
                                                               cornerRadius:size.height * 0.5].CGPath;
            self->_labels[i].contentsScale = self.traitCollection.displayScale;
            self->_labels[i].frame = CGRectMake(0.0, (size.height - height) * 0.5, size.width, height);
        }
        const auto circle = [](CGFloat radius) {
            return [UIBezierPath bezierPathWithOvalInRect:CGRectMake(-radius, -radius, 2.0 * radius, 2.0 * radius)].CGPath;
        };
        self->_base.path = circle(kStickRadius);
        self->_knob.path = circle(kKnobRadius);
    }];
    if (_stickTouch == nil) {
        [self showStickAt:_rest knob:_rest];
    }
}

- (void)showStickAt:(CGPoint)middle knob:(CGPoint)knob {
    [self change:^{
        self->_base.position = middle;
        self->_knob.position = knob;
    }];
}

/** The nearest control that the finger reaches, or -1. */
- (int)controlAt:(CGPoint)place {
    int best = -1;
    CGFloat bestDistance = kReach;
    for (int i = 0; i < kControlCount; ++i) {
        const CGRect& r = _places[i];
        // The controls are round, or round at both ends.
        const CGFloat radius = r.size.height * 0.5;
        const CGFloat x = std::clamp(place.x, CGRectGetMinX(r) + radius, CGRectGetMaxX(r) - radius);
        const CGFloat distance = std::hypot(place.x - x, place.y - CGRectGetMidY(r)) - radius;
        if (distance < bestDistance) {
            best = i;
            bestDistance = distance;
        }
    }
    return best;
}

- (void)setControl:(int)index isDown:(BOOL)isDown {
    [self change:^{ [self showControl:index isDown:isDown]; }];
    if (isDown) {
        [_feedback impactOccurred];
    }
    const std::lock_guard<std::mutex> lock(s_mutex);
    s_held.m_isDown[index] = isDown;
    if (isDown) {
        s_held.m_until[index] = CACurrentMediaTime() + kShortestPress;
    }
}

- (void)releaseTouch:(UITouch*)touch {
    NSNumber* const control = [_touches objectForKey:touch];
    [_touches removeObjectForKey:touch];
    if (control == nil) {
        return;
    }
    for (NSNumber* other in _touches.objectEnumerator) {
        if ([other isEqual:control]) {
            return;    // another finger is on it, too
        }
    }
    [self setControl:control.intValue isDown:NO];
}

- (void)holdControl:(int)index with:(UITouch*)touch {
    [_touches setObject:@(index) forKey:touch];
    [self setControl:index isDown:YES];
}

- (void)moveStick:(CGPoint)place {
    CGFloat x = place.x - _middle.x;
    CGFloat y = place.y - _middle.y;
    const CGFloat length = std::hypot(x, y);
    if (length > kStickRadius) {
        x *= kStickRadius / length;
        y *= kStickRadius / length;
    }
    [self showStickAt:_middle knob:CGPointMake(_middle.x + x, _middle.y + y)];
    const std::lock_guard<std::mutex> lock(s_mutex);
    s_held.m_stickX = static_cast<float>(x / kStickRadius);
    s_held.m_stickY = static_cast<float>(-y / kStickRadius);    // up is positive
}

- (void)releaseStick {
    _stickTouch = nil;
    [self showStickAt:_rest knob:_rest];
    const std::lock_guard<std::mutex> lock(s_mutex);
    s_held.m_stickX = s_held.m_stickY = 0.0f;
    s_held.m_isStickPressed = false;
}

- (void)releaseAll {
    [_touches removeAllObjects];
    for (int i = 0; i < kControlCount; ++i) {
        [self setControl:i isDown:NO];
    }
    [self releaseStick];
}

- (void)touchesBegan:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    for (UITouch* touch in touches) {
        const CGPoint place = [touch locationInView:self];
        const int control = [self controlAt:place];
        if (control >= 0) {
            [self holdControl:control with:touch];
        } else if (_stickTouch == nil && place.x < CGRectGetMidX(self.bounds)) {
            _stickTouch = touch;
            _middle = place;
            if (touch.tapCount == 2) {
                [_feedback impactOccurred];
                const std::lock_guard<std::mutex> lock(s_mutex);
                s_held.m_isStickPressed = true;
            }
            [self moveStick:place];
        }
    }
}

- (void)touchesMoved:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    for (UITouch* touch in touches) {
        const CGPoint place = [touch locationInView:self];
        if (touch == _stickTouch) {
            [self moveStick:place];
            continue;
        }
        NSNumber* const held = [_touches objectForKey:touch];
        const int control = [self controlAt:place];
        const bool isSliding = held != nil && control >= 0 && control != held.intValue &&
                               kControls[control].m_group == kSpins && kControls[held.intValue].m_group == kSpins;
        if (isSliding) {
            [self releaseTouch:touch];
            [self holdControl:control with:touch];
        }
    }
}

- (void)touchesEnded:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    for (UITouch* touch in touches) {
        if (touch == _stickTouch) {
            [self releaseStick];
        } else {
            [self releaseTouch:touch];
        }
    }
}

- (void)touchesCancelled:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self touchesEnded:touches withEvent:event];
}

@end

UIView* touch::CreateControls() {
    return [[TouchControls alloc] init];
}

bool touch::Read(XINPUT_GAMEPAD& pad) {
    const std::lock_guard<std::mutex> lock(s_mutex);
    if (!s_held.m_isShown) {
        return false;
    }
    const CFTimeInterval now = CACurrentMediaTime();
    const auto isHeld = [now](int index) { return s_held.m_isDown[index] || now < s_held.m_until[index]; };
    for (int i = 0; i < kControlCount; ++i) {
        if (isHeld(i)) {
            pad.wButtons |= kControls[i].m_mask;
        }
    }
    if (s_held.m_isStickPressed) {
        pad.wButtons |= XINPUT_GAMEPAD_LEFT_THUMB;
    }
    if (isHeld(kLeftPull)) {
        pad.bLeftTrigger = 255;
    }
    if (isHeld(kRightPull)) {
        pad.bRightTrigger = 255;
    }
    if (s_held.m_stickX != 0.0f || s_held.m_stickY != 0.0f) {
        pad.sThumbLX = static_cast<int16_t>(s_held.m_stickX * 32767.0f);
        pad.sThumbLY = static_cast<int16_t>(s_held.m_stickY * 32767.0f);
    }
    static XINPUT_GAMEPAD s_last{};
    if (IsTested() && std::memcmp(&pad, &s_last, sizeof(pad)) != 0) {
        s_last = pad;
        std::fprintf(stderr, "[input] touch: buttons %04X, triggers %d %d, stick %d %d\n", static_cast<unsigned>(pad.wButtons),
                     pad.bLeftTrigger, pad.bRightTrigger, pad.sThumbLX, pad.sThumbLY);
    }
    return true;
}

#endif  // TT_PLATFORM_IOS
