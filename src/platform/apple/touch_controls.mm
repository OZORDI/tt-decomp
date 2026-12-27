/**
 * touch_controls.mm — what the fingers do in play, and what is drawn for them
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. In the left half of the screen a stick appears where a finger comes down; it is the left
 * stick. A swipe in the right half does what the same push of the right stick does, and it lasts as long as the finger stays.
 * Two buttons for the two kinds of power shots lie around the left thumb. Another finger holds them like the modifier keys of
 * a keyboard:
 *
 *     Focus         each swipe meanwhile is a focus shot.
 *     Full Focus    uses the full meter.
 *
 * The stick can begin on a button, too: a finger that comes down there as the first one and moves away becomes the stick.
 *
 * A swipe counts as soon as its direction is clear. The game takes a stick that comes back at once for a soft shot, so only a
 * very short flick lets go so early; all others are held for a moment (see IsFullSwipe).
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/touch_controls.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <limits>
#include <mutex>

#import <CoreText/CoreText.h>
#import <QuartzCore/QuartzCore.h>
#if TT_PLATFORM_IOS
#import <UIKit/UIKit.h>
#endif

#include "platform/host_renderer.hpp"

namespace {

// ── What can be changed easily ──────────────────────────────────────────────

/** All in points: a thumb is as large on every screen. */
struct Sizes {
    CGFloat m_pad;              // the side of the square
    CGFloat m_padLift;          // above the lower edge
    CGFloat m_button;           // the diameter
    CGFloat m_thumb;            // where the left one rests, from the left and the lower edge: the middle of the arc of the buttons
    CGFloat m_arc;              // its radius
};
constexpr Sizes   kPhone = {168.0, 12.0, 58.0, 70.0, 108.0};
constexpr Sizes   kTablet = {200.0, 12.0, 66.0, 84.0, 122.0};
constexpr CGFloat kFocusAngle = 72.0;       // degrees on the arc, from the right side upwards
constexpr CGFloat kFullFocusAngle = 34.0;
constexpr CGFloat kTabletHeight = 600.0;    // of a view, at least
constexpr CGFloat kTabletLift = 0.25;       // of the height above that of a phone: there the thumbs are not in the corners
constexpr CGFloat kLargestPad = 0.46;       // of the height, for small windows; all the rest shrinks with it
constexpr CGFloat kEdge = 16.0;
constexpr CGFloat kButtonReach = 5.0;       // around a button where a finger still counts
constexpr CGFloat kButtonMove = 12.0;       // a finger on a button that goes farther becomes the stick
constexpr CGFloat kButtonRest = 2.0;        // and one that goes less far rests
constexpr float   kSteppedBack = 0.3f;      // opacity of a button below the stick

constexpr CGFloat kStickRadius = 54.0;
constexpr CGFloat kKnobRadius = 24.0;
constexpr CGFloat kStickRest = 5.0;         // no direction so near to the middle
constexpr CGFloat kFirstPush = 0.22;        // of the stick outside of that: the game itself ignores the first 0.26

constexpr CGFloat        kSwipe = 12.0;          // so far a finger goes before its direction counts
constexpr CGFloat        kNextSwipe = 28.0;      // and before another one does without lifting it
constexpr CGFloat        kClearSwipe = 24.0;     // from here on a slanting one counts as well
constexpr CGFloat        kFullSwipe = 30.0;      // a shorter flick can be a soft shot
constexpr CFTimeInterval kSwipeTime = 0.15;      // for these distances. A thumb that only drifts is slower
constexpr CFTimeInterval kShortestSpin = 0.1;    // the direction is held so long at least
constexpr CFTimeInterval kFocusHold = 1.0;       // of a swipe with focus. The game asks only when the other one has hit
constexpr CFTimeInterval kFullFocusRest = 0.1;   // so long a finger rests that could still become the stick
constexpr CFTimeInterval kShortestPress = 0.1;

constexpr CFTimeInterval kFadeIn = 0.3;
constexpr CFTimeInterval kFadeOut = 0.22;
constexpr CFTimeInterval kMarkIn = 0.08;         // the stick and the arrow: a finger does not wait for them
constexpr CFTimeInterval kMarkOut = 0.16;

constexpr uint32_t kWhite = 0xFFFFFF;
constexpr uint32_t kAccent = 0xF5C518;           // the yellow of the game's own titles

// ── What the game reads ─────────────────────────────────────────────────────

constexpr CFTimeInterval kNever = std::numeric_limits<CFTimeInterval>::infinity();

/** Right and up are positive. */
struct Spin {
    int m_x = 0, m_y = 0;

    bool IsNone() const { return m_x == 0 && m_y == 0; }
    bool operator==(const Spin& other) const { return m_x == other.m_x && m_y == other.m_y; }
};

struct Held {
    bool           m_isShown = false;
    float          m_stickX = 0.0f, m_stickY = 0.0f;
    Spin           m_spin;
    bool           m_isFocus = false;         // the button was held when this swipe was made
    CFTimeInterval m_focusEnd = 0.0;          // when the finger has gone
    bool           m_isFull = false;
    bool           m_isDown = false;          // the finger is still there
    CFTimeInterval m_spinEnd = 0.0;           // if it is not
    uint32_t       m_number = 0;              // of the swipe
    uint32_t       m_readNumber = 0;          // of the last one that the game has got
    uint32_t       m_readPicture = 0;         // and when
    bool           m_isFocusDown = false;     // the button
    CFTimeInterval m_fullFocusStart = kNever;
    CFTimeInterval m_fullFocusEnd = kNever;
};
std::mutex& s_mutex = *new std::mutex;    // never destroyed, the game's thread can outlive the static objects
Held        s_held;

std::atomic<bool> s_isNewSwipe{false};
std::atomic<bool> s_isFullSwipe{false};

void LetAllGo(bool isShown) {
    const std::lock_guard<std::mutex> lock(s_mutex);
    const uint32_t number = s_held.m_number;
    s_held = {};
    s_held.m_isShown = isShown;
    s_held.m_number = s_held.m_readNumber = number;
    s_isNewSwipe = false;
    s_isFullSwipe = false;
}

/** What the two buttons show. */
struct Focus {
    bool m_canFocus = false;      // the meter is not empty
    bool m_isFull = false;
    bool m_isOnFire = false;      // it is used now

    bool operator==(const Focus& other) const {
        return m_canFocus == other.m_canFocus && m_isFull == other.m_isFull && m_isOnFire == other.m_isOnFire;
    }
};

/** TT_TOUCH=1 logs what the controls do. */
bool IsLogged() {
    static const char* const s_pTouch = std::getenv("TT_TOUCH");
    return s_pTouch != nullptr && s_pTouch[0] == '1';
}

void Log(const char* pText) {
    if (IsLogged()) {
        std::fprintf(stderr, "[touch] picture %u: %s\n", hostRenderer_GetPictureNumber(), pText);
    }
}

// ── A swipe ─────────────────────────────────────────────────────────────────

/** The thumb of the right hand. */
class Swipe {
public:
    void Begin(uintptr_t finger, CGPoint place) {
        *this = Swipe();
        m_finger = finger;
        m_isOn = true;
        m_path.push_back({place, CACurrentMediaTime()});
    }
    /** True when a new direction is clear. */
    bool Move(CGPoint place) {
        const CFTimeInterval now = CACurrentMediaTime();
        while (m_path.size() > 1 && m_path[1].m_time <= now - kSwipeTime) {
            m_path.pop_front();
        }
        m_path.push_back({place, now});
        m_length = std::max(m_length, std::hypot(place.x - m_origin.x, place.y - m_origin.y));
        const CGPoint start = m_path.front().m_place;
        const Spin spin = FindSpin(place.x - start.x, place.y - start.y, m_spin.IsNone() ? kSwipe : kNextSwipe);
        if (spin.IsNone() || spin == m_spin) {
            return false;
        }
        m_spin = spin;
        m_origin = start;
        m_length = std::hypot(place.x - start.x, place.y - start.y);
        m_path.assign(1, {place, now});
        return true;
    }
    void End() { m_isOn = false; }

    bool IsOf(uintptr_t finger) const { return m_isOn && m_finger == finger; }
    bool IsOn() const { return m_isOn; }
    bool IsFull() const { return m_length >= kFullSwipe; }
    Spin GetSpin() const { return m_spin; }

private:
    struct Step {
        CGPoint        m_place;
        CFTimeInterval m_time;
    };

    static Spin FindSpin(CGFloat x, CGFloat y, CGFloat shortest) {
        constexpr CGFloat kClear = 1.3;    // times the other direction
        const CGFloat length = std::hypot(x, y);
        const CGFloat larger = std::max(std::fabs(x), std::fabs(y));
        const CGFloat smaller = std::min(std::fabs(x), std::fabs(y));
        if (length < shortest || (larger < kClear * smaller && length < std::max(kClearSwipe, shortest))) {
            return {};
        }
        return std::fabs(x) > std::fabs(y) ? Spin{x > 0.0 ? 1 : -1, 0} : Spin{0, y > 0.0 ? -1 : 1};
    }

    uintptr_t        m_finger = 0;
    bool             m_isOn = false;
    std::deque<Step> m_path;               // of the last moments
    Spin             m_spin;
    CGPoint          m_origin = {};        // of this direction
    CGFloat          m_length = 0.0;
};

/** A CGColorRef. */
id MakeColor(uint32_t color, CGFloat alpha) {
    return CFBridgingRelease(CGColorCreateSRGB(((color >> 16) & 0xFF) / 255.0, ((color >> 8) & 0xFF) / 255.0,
                                               (color & 0xFF) / 255.0, alpha));
}

enum ButtonIndex { kFocus, kFullFocus, kButtonCount };
constexpr const char* kButtonNames[kButtonCount] = {"FOCUS", "FULL\nFOCUS"};
constexpr CGFloat     kButtonAngles[kButtonCount] = {kFocusAngle, kFullFocusAngle};

/** The finger on a button. */
struct Hold {
    bool      m_isDown = false;
    bool      m_canBeStick = false;
    uintptr_t m_finger = 0;
    CGPoint   m_start = {};
    CGPoint   m_rest = {};      // the last place where it has rested
};

}  // namespace

// ── The picture ─────────────────────────────────────────────────────────────

@interface TouchControls : NSObject
@property(nonatomic, readonly) CALayer* layer;
@end

@implementation TouchControls {
    CALayer*      _stickGroup;
    CAShapeLayer* _stick;
    CAShapeLayer* _knob;
    CAShapeLayer* _pad;
    CAShapeLayer* _arrow;       // in the pad, while a swipe is held
    CAShapeLayer* _buttons[kButtonCount];
    CATextLayer*  _names[kButtonCount];
    CGFloat       _width;
    CGPoint       _middle;      // of the stick
    bool          _hasStick;
    uintptr_t     _stickFinger;
    Swipe         _swipe;
    Hold          _holds[kButtonCount];
    bool          _isFullFocusUsed;    // not while its finger could still become the stick
    Focus         _focus;
#if TT_PLATFORM_IOS
    UIImpactFeedbackGenerator* _feedback;
#endif
}

- (instancetype)init {
    self = [super init];
    _layer = [CALayer layer];
    _layer.hidden = YES;
#if TT_PLATFORM_MACOS
    _layer.geometryFlipped = YES;    // y goes down, as on iOS
#else
    _feedback = [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleLight];
#endif
    const auto addShape = [](CALayer* parent, CGFloat lineWidth) {
        CAShapeLayer* const shape = [CAShapeLayer layer];
        shape.lineWidth = lineWidth;
        shape.fillColor = nil;
        [parent addSublayer:shape];
        return shape;
    };
    _layer.opacity = 0.0f;
    _pad = addShape(_layer, 1.5);
    _pad.fillColor = (__bridge CGColorRef)MakeColor(0x000000, 0.08);
    _arrow = addShape(_layer, 4.0);
    _arrow.hidden = YES;
    _arrow.opacity = 0.0f;
    _arrow.strokeColor = (__bridge CGColorRef)MakeColor(kWhite, 0.7);
    _arrow.lineCap = kCALineCapRound;
    _arrow.lineJoin = kCALineJoinRound;
    CTFontRef const font = CTFontCreateUIFontForLanguage(kCTFontUIFontEmphasizedSystem, 11.0, nullptr);
    for (int i = 0; i < kButtonCount; ++i) {
        _buttons[i] = addShape(_layer, 1.5);
        _names[i] = [CATextLayer layer];
        _names[i].string = @(kButtonNames[i]);
        _names[i].font = font;
        _names[i].fontSize = 11.0;
        _names[i].alignmentMode = kCAAlignmentCenter;
        [_buttons[i] addSublayer:_names[i]];
    }
    CFRelease(font);
    _stickGroup = [CALayer layer];
    _stickGroup.hidden = YES;
    _stickGroup.opacity = 0.0f;
    [_layer addSublayer:_stickGroup];
    _stick = addShape(_stickGroup, 1.5);
    _stick.fillColor = (__bridge CGColorRef)MakeColor(0x000000, 0.12);
    _stick.strokeColor = (__bridge CGColorRef)MakeColor(kWhite, 0.4);
    _knob = addShape(_stickGroup, 0.0);
    _knob.fillColor = (__bridge CGColorRef)MakeColor(kWhite, 0.4);
    [self update];
    return self;
}

/** Without the animations that layers have by themselves. */
- (void)change:(void (^)(void))change {
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    change();
    [CATransaction commit];
}

/**
 * Goes on from what is seen now, also in the middle of another fade. A hidden layer costs nothing, so it is hidden at the end.
 */
- (void)fade:(CALayer*)layer to:(float)opacity in:(CFTimeInterval)duration {
    if (layer.opacity == opacity) {
        return;
    }
    CALayer* const seen = layer.presentationLayer;
    const float start = layer.hidden ? 0.0f : seen != nil ? seen.opacity : layer.opacity;
    CABasicAnimation* const fade = [CABasicAnimation animationWithKeyPath:@"opacity"];
    fade.fromValue = @(start);
    fade.toValue = @(opacity);
    fade.duration = duration * std::fabs(opacity - start);
    fade.timingFunction = [CAMediaTimingFunction functionWithName:kCAMediaTimingFunctionEaseInEaseOut];
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    [CATransaction setCompletionBlock:^{
        if (layer.opacity == 0.0f && [layer animationForKey:@"fade"] == nil) {
            [self change:^{ layer.hidden = YES; }];
        }
    }];
    layer.hidden = NO;
    layer.opacity = opacity;
    [layer addAnimation:fade forKey:@"fade"];
    [CATransaction commit];
}

/** All that depends on the fingers and on the meter, but not on the place of the stick. */
- (void)update {
    const bool isSwiping = _swipe.IsOn() && !_swipe.GetSpin().IsNone();
    [self fade:_arrow to:isSwiping ? 1.0f : 0.0f in:isSwiping ? kMarkIn : kMarkOut];
    [self fade:_stickGroup to:_hasStick ? 1.0f : 0.0f in:_hasStick ? kMarkIn : kMarkOut];
    [self stepBack];
    [self change:^{
        const Spin spin = self->_swipe.IsOn() ? self->_swipe.GetSpin() : Spin{};
        self->_pad.strokeColor = (__bridge CGColorRef)MakeColor(kWhite, spin.IsNone() ? 0.25 : 0.45);
        if (!spin.IsNone()) {
            const CGFloat angle = std::atan2(-spin.m_y, spin.m_x);    // it points to the right by itself
            const CGFloat distance = self->_pad.bounds.size.width * 0.3;
            self->_arrow.position = CGPointMake(self->_pad.position.x + spin.m_x * distance,
                                                self->_pad.position.y - spin.m_y * distance);
            self->_arrow.transform = CATransform3DMakeRotation(angle, 0.0, 0.0, 1.0);
        }
        const bool isFocusUsed = self->_holds[kFocus].m_isDown;
        [self showButton:kFocus canUse:self->_focus.m_canFocus isLit:isFocusUsed color:isFocusUsed ? kAccent : kWhite];
        const bool isFireUsable = self->_focus.m_isFull || self->_focus.m_isOnFire;
        [self showButton:kFullFocus canUse:isFireUsable isLit:self->_focus.m_isOnFire || self->_isFullFocusUsed
                   color:isFireUsable ? kAccent : kWhite];
    }];
}

/** The buttons that lie below the stick. */
- (void)stepBack {
    for (int i = 0; i < kButtonCount; ++i) {
        const CGPoint middle = _buttons[i].position;
        const CGFloat distance = std::hypot(_middle.x - middle.x, _middle.y - middle.y);
        const bool isBelow = _hasStick && !_holds[i].m_isDown && distance < kStickRadius + _buttons[i].bounds.size.width * 0.5;
        [self fade:_buttons[i] to:isBelow ? kSteppedBack : 1.0f in:kMarkOut];
    }
}

- (void)showButton:(int)index canUse:(bool)canUse isLit:(bool)isLit color:(uint32_t)color {
    _buttons[index].fillColor = (__bridge CGColorRef)(isLit ? MakeColor(color, 0.35) : MakeColor(0x000000, 0.15));
    _buttons[index].strokeColor = (__bridge CGColorRef)MakeColor(color, isLit ? 0.9 : canUse ? 0.55 : 0.2);
    _names[index].foregroundColor = (__bridge CGColorRef)MakeColor(isLit ? kWhite : color, isLit ? 0.95 : canUse ? 0.8 : 0.35);
}

- (void)layOut:(CGSize)size margins:(const touch::Margins&)margins scale:(CGFloat)scale {
    _width = size.width;
    const CGFloat right = size.width - margins.m_right - kEdge;
    const CGFloat height = size.height - margins.m_top - margins.m_bottom;
    const bool isTablet = size.height >= kTabletHeight;
    const CGFloat lift = isTablet ? (size.height - kTabletHeight) * kTabletLift : 0.0;
    const CGFloat bottom = size.height - margins.m_bottom - kEdge - lift;
    const Sizes& sizes = isTablet ? kTablet : kPhone;
    const CGFloat side = std::min(sizes.m_pad, height * kLargestPad);
    const CGFloat share = side / sizes.m_pad;
    const CGFloat diameter = sizes.m_button * share;
    const CGPoint thumb = CGPointMake(margins.m_left + kEdge + sizes.m_thumb * share, bottom - sizes.m_thumb * share);
    [self change:^{
        self->_layer.frame = CGRectMake(0.0, 0.0, size.width, size.height);
        const auto place = [scale](CAShapeLayer* layer, CGPoint position, CGFloat width, CGFloat corner) {
            layer.bounds = CGRectMake(0.0, 0.0, width, width);
            layer.position = position;
            layer.contentsScale = scale;
            CGPathRef const outline = CGPathCreateWithRoundedRect(layer.bounds, corner, corner, nullptr);
            layer.path = outline;
            CGPathRelease(outline);
        };
        place(self->_pad, CGPointMake(right - side * 0.5, bottom - sizes.m_padLift * share - side * 0.5), side, side * 0.2);
        for (int i = 0; i < kButtonCount; ++i) {
            const CGFloat angle = kButtonAngles[i] * M_PI / 180.0;
            const CGFloat arc = sizes.m_arc * share;
            place(self->_buttons[i], CGPointMake(thumb.x + std::cos(angle) * arc, thumb.y - std::sin(angle) * arc), diameter,
                  diameter * 0.5);
        }
        place(self->_stick, self->_stick.position, 2.0 * kStickRadius, kStickRadius);
        place(self->_knob, self->_knob.position, 2.0 * kKnobRadius, kKnobRadius);
        CGMutablePathRef const arrow = CGPathCreateMutable();
        CGPathMoveToPoint(arrow, nullptr, -5.0, -10.0);
        CGPathAddLineToPoint(arrow, nullptr, 5.0, 0.0);
        CGPathAddLineToPoint(arrow, nullptr, -5.0, 10.0);
        self->_arrow.path = arrow;
        self->_arrow.contentsScale = scale;
        CGPathRelease(arrow);
        for (int i = 0; i < kButtonCount; ++i) {
            const CGFloat lines = std::strchr(kButtonNames[i], '\n') != nullptr ? 2.0 : 1.0;
            const CGFloat textHeight = std::ceil(self->_names[i].fontSize * 1.2) * lines;
            self->_names[i].contentsScale = scale;
            self->_names[i].frame = CGRectMake(0.0, (diameter - textHeight) * 0.5, diameter, textHeight);
        }
    }];
    [self update];
}

/** The finger feels that it has met something. */
- (void)tick {
#if TT_PLATFORM_IOS
    [_feedback impactOccurred];
#endif
}

// ── Fingers ─────────────────────────────────────────────────────────────────

- (void)show:(bool)isShown {
    [self fade:_layer to:isShown ? 1.0f : 0.0f in:isShown ? kFadeIn : kFadeOut];
    _hasStick = false;
    _swipe.End();
    std::fill(std::begin(_holds), std::end(_holds), Hold{});
    _isFullFocusUsed = false;
    [self update];
    LetAllGo(isShown);
}

- (void)setFocus:(Focus)focus {
    _focus = focus;
    [self update];
}

/** The button below a finger, or -1. */
- (int)buttonAt:(CGPoint)place {
    for (int i = 0; i < kButtonCount; ++i) {
        const CGPoint middle = _buttons[i].position;
        if (std::hypot(place.x - middle.x, place.y - middle.y) <= _buttons[i].bounds.size.width * 0.5 + kButtonReach) {
            return i;
        }
    }
    return -1;
}

/** The base comes after a finger that runs out of it, so the way back is never long. */
- (void)moveStick:(CGPoint)place {
    const CGFloat x = place.x - _middle.x;
    const CGFloat y = place.y - _middle.y;
    const CGFloat length = std::hypot(x, y);
    if (length > kStickRadius) {
        _middle.x += x * (1.0 - kStickRadius / length);
        _middle.y += y * (1.0 - kStickRadius / length);
    }
    [self change:^{
        self->_stick.position = self->_middle;
        self->_knob.position = place;
    }];
    [self stepBack];
    const CGFloat share = std::clamp((length - kStickRest) / (kStickRadius - kStickRest), 0.0, 1.0);
    const CGFloat push = share > 0.0 ? kFirstPush + (1.0 - kFirstPush) * share : 0.0;
    const std::lock_guard<std::mutex> lock(s_mutex);
    s_held.m_stickX = length > 0.0 ? static_cast<float>(x / length * push) : 0.0f;
    s_held.m_stickY = length > 0.0 ? static_cast<float>(-y / length * push) : 0.0f;    // up is positive
}

/** From now on the other fingers on the left side stay what they are. */
- (void)beginStick:(uintptr_t)finger at:(CGPoint)place {
    _hasStick = true;
    _stickFinger = finger;
    _middle = place;
    for (Hold& hold : _holds) {
        hold.m_canBeStick = false;
    }
    [self moveStick:place];
}

- (void)pressButton:(int)index with:(uintptr_t)finger at:(CGPoint)place {
    _holds[index] = {true, !_hasStick, finger, place, place};
    Log(index == kFocus ? "focus" : "finger on full focus");
    {
        const std::lock_guard<std::mutex> lock(s_mutex);
        if (index == kFocus) {
            s_held.m_isFocusDown = true;
        } else {
            s_held.m_fullFocusStart = CACurrentMediaTime() + (_hasStick ? 0.0 : kFullFocusRest);
            s_held.m_fullFocusEnd = kNever;
        }
    }
    if (index == kFullFocus) {
        [self watchFullFocus];
    }
    [self tick];
}

/** Lights the button when its time has come. */
- (void)watchFullFocus {
    if (!_holds[kFullFocus].m_isDown || _isFullFocusUsed) {
        return;
    }
    CFTimeInterval left = 0.0;
    {
        const std::lock_guard<std::mutex> lock(s_mutex);
        left = s_held.m_fullFocusStart - CACurrentMediaTime();
    }
    if (left <= 0.0) {
        _isFullFocusUsed = true;
        Log("full focus");
        [self update];
    } else if (left < kNever) {
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(left * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
            [self watchFullFocus];
        });
    }
}

/** isUsed: a tap that was too short for the button still counts. */
- (void)liftButton:(int)index isUsed:(bool)isUsed {
    _holds[index] = {};
    if (index == kFocus) {
        Log("no focus");
    } else {
        _isFullFocusUsed = false;
    }
    const CFTimeInterval now = CACurrentMediaTime();
    const std::lock_guard<std::mutex> lock(s_mutex);
    if (index == kFocus) {
        s_held.m_isFocusDown = false;
        return;
    }
    if (now < s_held.m_fullFocusStart) {
        s_held.m_fullFocusStart = isUsed ? now : kNever;
        Log(isUsed ? "full focus, a tap" : "no full focus");
    }
    s_held.m_fullFocusEnd = std::max(now, s_held.m_fullFocusStart + kShortestPress);
}

- (void)moveButton:(int)index to:(CGPoint)place {
    Hold& hold = _holds[index];
    if (!hold.m_canBeStick) {
        return;
    }
    if (std::hypot(place.x - hold.m_start.x, place.y - hold.m_start.y) > kButtonMove) {
        const Hold old = hold;
        [self liftButton:index isUsed:false];
        [self beginStick:old.m_finger at:old.m_start];
        [self moveStick:place];
        [self update];
    } else if (std::hypot(place.x - hold.m_rest.x, place.y - hold.m_rest.y) > kButtonRest) {
        hold.m_rest = place;
        const CFTimeInterval now = CACurrentMediaTime();
        const std::lock_guard<std::mutex> lock(s_mutex);
        if (index == kFullFocus && now < s_held.m_fullFocusStart) {
            s_held.m_fullFocusStart = now + kFullFocusRest;
        }
    }
}

- (int)buttonOf:(uintptr_t)finger {
    for (int i = 0; i < kButtonCount; ++i) {
        if (_holds[i].m_isDown && _holds[i].m_finger == finger) {
            return i;
        }
    }
    return -1;
}

- (void)press:(uintptr_t)finger at:(CGPoint)place {
    if (place.x >= _width * 0.5) {
        if (_swipe.IsOn()) {
            [self liftSwipe];
        }
        _swipe.Begin(finger, place);
    } else if (const int index = [self buttonAt:place]; index >= 0 && !_holds[index].m_isDown) {
        [self pressButton:index with:finger at:place];
    } else if (!_hasStick) {
        [self beginStick:finger at:place];
    }
    [self update];
}

- (void)moveSwipe:(CGPoint)place {
    const bool isNew = _swipe.Move(place);
    if (isNew) {
        const bool isFocus = _holds[kFocus].m_isDown;
        [self tick];
        [self update];
        const std::lock_guard<std::mutex> lock(s_mutex);
        s_held.m_spin = _swipe.GetSpin();
        s_held.m_isFocus = isFocus;
        s_held.m_isDown = true;
        ++s_held.m_number;
        s_held.m_isFull = _swipe.IsFull();
        Log(isFocus ? "swipe with focus" : "swipe");
    } else if (_swipe.IsFull() && !_swipe.GetSpin().IsNone()) {
        const std::lock_guard<std::mutex> lock(s_mutex);
        s_held.m_isFull = true;
    }
}

- (void)liftSwipe {
    const bool isTap = _swipe.GetSpin().IsNone();
    _swipe.End();
    if (!isTap) {    // a tap must not bring the last swipe back
        const CFTimeInterval now = CACurrentMediaTime();
        const std::lock_guard<std::mutex> lock(s_mutex);
        s_held.m_isDown = false;
        s_held.m_focusEnd = now + kFocusHold;
        s_held.m_spinEnd = s_held.m_isFull ? now + kShortestSpin : 0.0;
    }
    [self update];
}

- (void)move:(uintptr_t)finger to:(CGPoint)place {
    if (_hasStick && finger == _stickFinger) {
        [self moveStick:place];
    } else if (_swipe.IsOf(finger)) {
        [self moveSwipe:place];
    } else if (const int index = [self buttonOf:finger]; index >= 0) {
        [self moveButton:index to:place];
    }
}

- (void)release:(uintptr_t)finger at:(CGPoint)place isCancelled:(bool)isCancelled {
    if (_hasStick && finger == _stickFinger) {
        _hasStick = false;
        [self update];
        const std::lock_guard<std::mutex> lock(s_mutex);
        s_held.m_stickX = s_held.m_stickY = 0.0f;
    } else if (_swipe.IsOf(finger)) {
        if (!isCancelled) {
            [self moveSwipe:place];    // a fast finger has gone on since it was last seen
        }
        [self liftSwipe];
    } else if (const int index = [self buttonOf:finger]; index >= 0) {
        if (!isCancelled) {
            [self moveButton:index to:place];
        }
        if ([self buttonOf:finger] == index) {
            [self liftButton:index isUsed:!isCancelled];
            [self update];
        } else {
            [self release:finger at:place isCancelled:isCancelled];    // it has just become the stick
        }
    }
}

@end

// ── The interface ───────────────────────────────────────────────────────────

namespace {

TouchControls* s_controls = nil;

}  // namespace

CALayer* touch::controls::Create() {
    s_controls = [[TouchControls alloc] init];
    return s_controls.layer;
}

void touch::controls::LayOut(CGSize size, const Margins& margins, CGFloat scale) {
    [s_controls layOut:size margins:margins scale:scale];
}

void touch::controls::Show(bool isShown) {
    [s_controls show:isShown];
}

void touch::controls::Pass(const Contact& contact) {
    switch (contact.m_phase) {
    case Phase::kBegan:
        [s_controls press:contact.m_finger at:contact.m_point];
        break;
    case Phase::kMoved:
        [s_controls move:contact.m_finger to:contact.m_point];
        break;
    default:
        [s_controls release:contact.m_finger at:contact.m_point isCancelled:contact.m_phase == Phase::kCancelled];
        break;
    }
}

void touch::controls::Read(XINPUT_GAMEPAD& pad) {
    const std::lock_guard<std::mutex> lock(s_mutex);
    if (!s_held.m_isShown) {
        return;
    }
    const CFTimeInterval now = CACurrentMediaTime();
    const uint32_t picture = hostRenderer_GetPictureNumber();
    if (s_held.m_readNumber != s_held.m_number) {
        s_held.m_readNumber = s_held.m_number;
        s_held.m_readPicture = picture;
        s_isNewSwipe = true;
    }
    // The game starts a swing in one picture and asks in the next one how it is meant, so also the shortest one is seen twice.
    const bool isSpinHeld = !s_held.m_spin.IsNone() &&
                            (s_held.m_isDown || now < s_held.m_spinEnd || picture - s_held.m_readPicture < 2);
    if (isSpinHeld) {
        pad.sThumbRX = static_cast<int16_t>(s_held.m_spin.m_x * 32767);
        pad.sThumbRY = static_cast<int16_t>(s_held.m_spin.m_y * 32767);
    }
    if (s_held.m_isFocusDown || (s_held.m_isFocus && (s_held.m_isDown || now < s_held.m_focusEnd))) {
        pad.wButtons |= XINPUT_GAMEPAD_RIGHT_SHOULDER;
    }
    // The game's copy of the stick is a picture old. The mark outlasts the spin, or the end of a swipe looks like a flick.
    s_isFullSwipe = s_held.m_isFull && (isSpinHeld || now < s_held.m_spinEnd + kShortestSpin);
    if (now >= s_held.m_fullFocusStart && now < s_held.m_fullFocusEnd) {
        pad.bLeftTrigger = 255;
    }
    if (s_held.m_stickX != 0.0f || s_held.m_stickY != 0.0f) {
        pad.sThumbLX = static_cast<int16_t>(s_held.m_stickX * 32767.0f);
        pad.sThumbLY = static_cast<int16_t>(s_held.m_stickY * 32767.0f);
    }
    static XINPUT_GAMEPAD s_last{};
    if (IsLogged() && std::memcmp(&pad, &s_last, sizeof(pad)) != 0) {
        s_last = pad;
        std::fprintf(stderr, "[input] picture %u: buttons %04X, triggers %d %d, sticks %d %d, %d %d%s\n", picture,
                     static_cast<unsigned>(pad.wButtons), pad.bLeftTrigger, pad.bRightTrigger, pad.sThumbLX, pad.sThumbLY,
                     pad.sThumbRX, pad.sThumbRY, s_isFullSwipe ? ", a full swipe" : "");
    }
}

void touch::controls::LetGo() {
    LetAllGo(false);
}

bool touch::controls::TakeNewSwipe() {
    return s_isNewSwipe.exchange(false);
}

bool touch::controls::IsFullSwipe() {
    return s_isFullSwipe;
}

void touch::controls::ShowFocus(float meter, bool isOnFire) {
    constexpr float kFull = 0.9999f;    // as the game asks for it
    static Focus s_shown;
    const Focus focus = {meter > 0.0f, meter > kFull && !isOnFire, isOnFire};
    if (!(focus == s_shown)) {
        s_shown = focus;
        dispatch_async(dispatch_get_main_queue(), ^{ [s_controls setFocus:focus]; });
    }
}

#endif  // TT_PLATFORM_APPLE
