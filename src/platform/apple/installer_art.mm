/**
 * installer_art.mm — draws the parts of the installer's screens
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/installer_art.hpp"

#include <algorithm>
#include <cmath>
#include <map>

#import <CoreText/CoreText.h>

namespace art {

namespace {

const unsigned char kSquadaOne[] = {
#include "font_squada_one.inc"
};
const unsigned char kUrbanist[] = {
#include "font_urbanist.inc"
};

constexpr CGFloat kMenuTilt = 8.5 * M_PI / 180.0;

// ── Colors ──────────────────────────────────────────────────────────────────

/** An sRGB color that is kept. */
CGColorRef Color(uint32_t rgb, CGFloat alpha = 1.0) {
    static std::map<std::pair<uint32_t, int>, CGColorRef>& s_colors = *new std::map<std::pair<uint32_t, int>, CGColorRef>();
    CGColorRef& color = s_colors[{rgb, static_cast<int>(std::lround(alpha * 255.0))}];
    if (color == nullptr) {
        const CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        const CGFloat parts[4] = {(rgb >> 16 & 255) / 255.0, (rgb >> 8 & 255) / 255.0, (rgb & 255) / 255.0, alpha};
        color = CGColorCreate(space, parts);
        CGColorSpaceRelease(space);
    }
    return color;
}

constexpr uint32_t kRibbon = 0x314557;
constexpr uint32_t kDialogBar = 0x364859;
constexpr uint32_t kDots = 0x273541;
constexpr uint32_t kActionBar = 0x929292;

CGGradientRef MakeGradient(std::initializer_list<std::pair<CGFloat, CGColorRef>> stops) CF_RETURNS_RETAINED;
CGGradientRef MakeGradient(std::initializer_list<std::pair<CGFloat, CGColorRef>> stops) {
    NSMutableArray* const colors = [NSMutableArray array];
    std::vector<CGFloat> places;
    for (const auto& [place, color] : stops) {
        [colors addObject:(__bridge id)color];
        places.push_back(place);
    }
    const CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    const CGGradientRef gradient = CGGradientCreateWithColors(space, (__bridge CFArrayRef)colors, places.data());
    CGColorSpaceRelease(space);
    return gradient;
}

// ── Text ────────────────────────────────────────────────────────────────────

CTFontRef MakeFont(const unsigned char* pData, size_t size, int weight) CF_RETURNS_RETAINED;
CTFontRef MakeFont(const unsigned char* pData, size_t size, int weight) {
    NSData* const data = [NSData dataWithBytesNoCopy:const_cast<unsigned char*>(pData) length:size freeWhenDone:NO];
    CTFontDescriptorRef descriptor = CTFontManagerCreateFontDescriptorFromData((__bridge CFDataRef)data);
    if (descriptor == nullptr) {
        return CTFontCreateUIFontForLanguage(kCTFontUIFontEmphasizedSystem, 20.0, nullptr);
    }
    if (weight != 0) {
        constexpr int kWeightAxis = 'w' << 24 | 'g' << 16 | 'h' << 8 | 't';
        NSDictionary* const attributes = @{(__bridge NSString*)kCTFontVariationAttribute: @{@(kWeightAxis): @(weight)}};
        const CTFontDescriptorRef heavy = CTFontDescriptorCreateCopyWithAttributes(descriptor, (__bridge CFDictionaryRef)attributes);
        CFRelease(descriptor);
        descriptor = heavy;
    }
    const CTFontRef font = CTFontCreateWithFontDescriptor(descriptor, 20.0, nullptr);
    CFRelease(descriptor);
    return font;
}

CTFontRef GetFont(bool isHeading, CGFloat size) {
    static CTFontRef const s_heading = MakeFont(kSquadaOne, sizeof(kSquadaOne), 0);
    static CTFontRef const s_text = MakeFont(kUrbanist, sizeof(kUrbanist), 700);
    static std::map<std::pair<bool, int>, CTFontRef>& s_fonts = *new std::map<std::pair<bool, int>, CTFontRef>();
    CTFontRef& font = s_fonts[{isHeading, static_cast<int>(std::lround(size * 4.0))}];
    if (font == nullptr) {
        font = CTFontCreateCopyWithAttributes(isHeading ? s_heading : s_text, size, nullptr, nullptr);
    }
    return font;
}

CTLineRef MakeLine(const std::string& text, CTFontRef font, CGColorRef color, CGFloat spacing) CF_RETURNS_RETAINED;
CTLineRef MakeLine(const std::string& text, CTFontRef font, CGColorRef color, CGFloat spacing) {
    NSDictionary* const attributes = @{(__bridge NSString*)kCTFontAttributeName: (__bridge id)font,
                                       (__bridge NSString*)kCTForegroundColorAttributeName: (__bridge id)color,
                                       (__bridge NSString*)kCTKernAttributeName: @(spacing)};
    NSAttributedString* const string = [[NSAttributedString alloc] initWithString:@(text.c_str()) attributes:attributes];
    return CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)string);
}

CGFloat DrawLine(CGContextRef context, CTLineRef line, CGPoint baseline, CGFloat align) {
    const CGFloat width = CTLineGetTypographicBounds(line, nullptr, nullptr, nullptr);
    CGContextSetTextMatrix(context, CGAffineTransformMakeScale(1.0, -1.0));
    CGContextSetTextPosition(context, baseline.x - align * width, baseline.y);
    CTLineDraw(line, context);
    return width;
}

constexpr CGFloat kTextSize = 19.0;
constexpr CGFloat kLineHeight = 24.0;

/** The lines of a text that fit into a width; an empty one between two paragraphs. */
std::vector<std::string> BreakText(const std::string& text, CGFloat width) {
    std::vector<std::string> lines;
    for (NSString* paragraph in [@(text.c_str()) componentsSeparatedByString:@"\n"]) {
        if (paragraph.length == 0) {
            lines.emplace_back();
            continue;
        }
        NSAttributedString* const string = [[NSAttributedString alloc]
            initWithString:paragraph attributes:@{(__bridge NSString*)kCTFontAttributeName: (__bridge id)GetFont(false, kTextSize)}];
        const CTTypesetterRef typesetter = CTTypesetterCreateWithAttributedString((__bridge CFAttributedStringRef)string);
        for (CFIndex at = 0; at < static_cast<CFIndex>(paragraph.length);) {
            const CFIndex count = std::max<CFIndex>(CTTypesetterSuggestLineBreak(typesetter, at, width), 1);
            NSString* const line = [paragraph substringWithRange:NSMakeRange(static_cast<NSUInteger>(at), static_cast<NSUInteger>(count))];
            lines.emplace_back([line stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet].UTF8String);
            at += count;
        }
        CFRelease(typesetter);
    }
    return lines;
}

// ── Shapes ──────────────────────────────────────────────────────────────────

void Fill(CGContextRef context, CGPathRef path, CGColorRef color) {
    CGContextAddPath(context, path);
    CGContextSetFillColorWithColor(context, color);
    CGContextFillPath(context);
}

void Stroke(CGContextRef context, CGPathRef path, CGColorRef color, CGFloat width) {
    CGContextAddPath(context, path);
    CGContextSetStrokeColorWithColor(context, color);
    CGContextSetLineWidth(context, width);
    CGContextStrokePath(context);
}

void FillCircle(CGContextRef context, CGPoint center, CGFloat radius, CGColorRef color) {
    CGContextSetFillColorWithColor(context, color);
    CGContextFillEllipseInRect(context, CGRectMake(center.x - radius, center.y - radius, 2.0 * radius, 2.0 * radius));
}

/** The printed dots, in rows that are shifted by half a step. `size` gives the radius at a place, at most half a step. */
template <typename Size>
void DrawDots(CGContextRef context, CGRect area, CGFloat step, CGColorRef color, Size size) {
    CGContextSetFillColorWithColor(context, color);
    int row = 0;
    for (CGFloat y = CGRectGetMinY(area); y <= CGRectGetMaxY(area) + step; y += step / 2.0, ++row) {
        for (CGFloat x = CGRectGetMinX(area) + (row & 1) * step / 2.0; x <= CGRectGetMaxX(area) + step; x += step) {
            const CGFloat radius = size(x, y);
            if (radius > 0.3) {
                CGContextFillEllipseInRect(context, CGRectMake(x - radius, y - radius, 2.0 * radius, 2.0 * radius));
            }
        }
    }
}

CGMutablePathRef MakePolygon(std::initializer_list<CGPoint> points) CF_RETURNS_RETAINED;
CGMutablePathRef MakePolygon(std::initializer_list<CGPoint> points) {
    const CGMutablePathRef path = CGPathCreateMutable();
    CGPathAddLines(path, nullptr, points.begin(), points.size());
    CGPathCloseSubpath(path);
    return path;
}

void FillPolygon(CGContextRef context, std::initializer_list<CGPoint> points, CGColorRef color) {
    const CGPathRef path = MakePolygon(points);
    Fill(context, path, color);
    CGPathRelease(path);
}

void DrawLineBetween(CGContextRef context, CGPoint a, CGPoint b, CGColorRef color, CGFloat width) {
    CGContextSetStrokeColorWithColor(context, color);
    CGContextSetLineWidth(context, width);
    CGContextMoveToPoint(context, a.x, a.y);
    CGContextAddLineToPoint(context, b.x, b.y);
    CGContextStrokePath(context);
}

// ── The court ───────────────────────────────────────────────────────────────

/** A point of the hall as the camera sees it: high above a corner, as in the game's menu. Meters; y is up. */
CGPoint Project(double x, double y, double z) {
    constexpr double kTurn = -0.52, kLookDown = 0.60, kDistance = 7.6, kZoom = 1010.0;
    const double sideways = x * std::cos(kTurn) - z * std::sin(kTurn), away = x * std::sin(kTurn) + z * std::cos(kTurn);
    const double up = y * std::cos(kLookDown) + away * std::sin(kLookDown);
    const double depth = kDistance + away * std::cos(kLookDown) - y * std::sin(kLookDown);
    return CGPointMake(470.0 + kZoom * sideways / depth, 440.0 - kZoom * up / depth);
}

/** A flat rectangle at the height y. */
void FillFlat(CGContextRef context, double x0, double z0, double x1, double z1, double y, CGColorRef color) {
    FillPolygon(context, {Project(x0, y, z0), Project(x1, y, z0), Project(x1, y, z1), Project(x0, y, z1)}, color);
}

void DrawHall(CGContextRef context, CGRect visible) {
    constexpr double kBack = 4.6, kSide = 3.6, kHigh = 0.75;
    // Behind the boards around the court it is dark.
    CGContextSetFillColorWithColor(context, Color(0x241012));
    CGContextFillRect(context, visible);

    // The court, out to the edges of any window. The light falls onto the table.
    const CGPoint corner = Project(kSide, 0.0, kBack), left = Project(-5.0, 0.0, kBack), front = Project(kSide, 0.0, -2.0);
    const auto goOn = [corner](CGPoint to) {
        const double times = 6000.0 / std::hypot(to.x - corner.x, to.y - corner.y);
        return CGPointMake(corner.x + (to.x - corner.x) * times, corner.y + (to.y - corner.y) * times);
    };
    const CGPathRef court = MakePolygon({corner, goOn(left), CGPointMake(-6000.0, 6000.0), goOn(front)});
    CGContextSaveGState(context);
    CGContextAddPath(context, court);
    CGContextClip(context);
    CGPathRelease(court);
    const CGGradientRef light = MakeGradient({{0.0, Color(0xD4564E)}, {0.45, Color(0xA83833)}, {1.0, Color(0x4A1515)}});
    CGContextDrawRadialGradient(context, light, CGPointMake(470.0, 470.0), 0.0, CGPointMake(500.0, 440.0), 860.0,
                                kCGGradientDrawsAfterEndLocation);
    CGGradientRelease(light);
    CGContextRestoreGState(context);

    const auto drawBoard = [context](double x0, double z0, double x1, double z1, uint32_t color) {
        FillPolygon(context, {Project(x0, 0.0, z0), Project(x1, 0.0, z1), Project(x1, kHigh, z1), Project(x0, kHigh, z0)}, Color(color));
        FillPolygon(context, {Project(x0, 0.08, z0), Project(x1, 0.08, z1), Project(x1, 0.12, z1), Project(x0, 0.12, z0)}, Color(0xC9D2CE, 0.35));
        DrawLineBetween(context, Project(x0, kHigh, z0), Project(x1, kHigh, z1), Color(0x7FA79A, 0.6), 2.0);
        DrawLineBetween(context, Project(x0, 0.0, z0), Project(x0, kHigh, z0), Color(0x0C1F1B), 2.5);
    };
    for (int i = 0; i < 14; ++i) {
        const double x = kSide - 2.0 * (i + 1);
        drawBoard(x, kBack, x + 2.0, kBack, i % 2 == 0 ? 0x1D4A40 : 0x183F37);
    }
    for (int i = 0; i < 5; ++i) {
        const double z = kBack - 2.0 * i;
        drawBoard(kSide, z, kSide, z - 2.0, i % 2 == 0 ? 0x163B34 : 0x12312C);
    }
}

void DrawTable(CGContextRef context) {
    constexpr double kLong = 1.37, kWide = 0.7625, kTop = 0.76, kLine = 0.02;
    CGContextSaveGState(context);
    CGContextSetShadowWithColor(context, CGSizeZero, 60.0, Color(0x200000, 0.85));
    FillFlat(context, -kWide - 0.05, -kLong - 0.1, kWide + 0.35, kLong + 0.05, 0.0, Color(0x4A1010, 0.75));
    CGContextRestoreGState(context);
    for (const double z : {-kLong + 0.25, -0.12, 0.12, kLong - 0.25}) {
        for (const double x : {-kWide + 0.15, kWide - 0.15}) {
            DrawLineBetween(context, Project(x, 0.0, z), Project(x, kTop, z), Color(0x191919), 8.0);
        }
    }
    FillPolygon(context, {Project(-kWide, kTop, -kLong), Project(kWide, kTop, -kLong), Project(kWide, kTop - 0.05, -kLong), Project(-kWide, kTop - 0.05, -kLong)},
                Color(0x1B3A26));
    FillPolygon(context, {Project(-kWide, kTop, -kLong), Project(-kWide, kTop, kLong), Project(-kWide, kTop - 0.05, kLong), Project(-kWide, kTop - 0.05, -kLong)},
                Color(0x234A31));
    FillPolygon(context, {Project(kWide, kTop, -kLong), Project(kWide, kTop, kLong), Project(kWide, kTop - 0.05, kLong), Project(kWide, kTop - 0.05, -kLong)},
                Color(0x16301F));
    FillFlat(context, -kWide, -kLong, kWide, kLong, kTop, Color(0xDDE3DA));
    FillFlat(context, -kWide + kLine, -kLong + kLine, -0.004, kLong - kLine, kTop, Color(0x3B7A4E));
    FillFlat(context, 0.004, -kLong + kLine, kWide - kLine, kLong - kLine, kTop, Color(0x3B7A4E));
    // The light of the lamps on it.
    CGContextSaveGState(context);
    const CGPathRef top = MakePolygon({Project(-kWide, kTop, -kLong), Project(kWide, kTop, -kLong), Project(kWide, kTop, kLong), Project(-kWide, kTop, kLong)});
    CGContextAddPath(context, top);
    CGContextClip(context);
    CGPathRelease(top);
    const CGGradientRef shine = MakeGradient({{0.0, Color(0xFFFFFF, 0.28)}, {1.0, Color(0xFFFFFF, 0.0)}});
    const CGPoint middle = Project(-0.2, kTop, 0.5);
    CGContextDrawRadialGradient(context, shine, middle, 0.0, middle, 240.0, 0);
    CGGradientRelease(shine);
    CGContextRestoreGState(context);
    // The net.
    constexpr double kNet = 0.1525, kOver = 0.15;
    FillPolygon(context, {Project(-kWide - kOver, kTop, 0.0), Project(kWide + kOver, kTop, 0.0), Project(kWide + kOver, kTop + kNet, 0.0), Project(-kWide - kOver, kTop + kNet, 0.0)},
                Color(0x101815, 0.55));
    for (double x = -kWide - kOver; x < kWide + kOver; x += 0.04) {
        DrawLineBetween(context, Project(x, kTop, 0.0), Project(x, kTop + kNet, 0.0), Color(0xD5DDD8, 0.18), 0.8);
    }
    DrawLineBetween(context, Project(-kWide - kOver, kTop + kNet, 0.0), Project(kWide + kOver, kTop + kNet, 0.0), Color(0xF2F2F2), 3.5);
    for (const double x : {-kWide - kOver, kWide + kOver}) {
        DrawLineBetween(context, Project(x, kTop - 0.06, 0.0), Project(x, kTop + kNet + 0.01, 0.0), Color(0x16181A), 6.0);
    }
}

/** The middle of the ribbon and half of its width at a place. */
CGPoint RibbonAt(CGFloat x, CGFloat side) {
    const CGFloat t = x / kWidth;
    const CGFloat bend = std::max<CGFloat>(t - 0.86, 0.0);
    const CGFloat y = 141.0 + 191.0 * (t - 0.823) + 260.0 * bend * bend;       // as steep as the menu that hangs on it
    const CGFloat half = 21.0 + 26.0 * std::pow(std::fabs(t - 0.62) / 0.62, 1.5);
    return CGPointMake(x, y + side * half);
}

/** A band that follows the ribbon, between two distances from its middle in half widths. */
CGMutablePathRef MakeBand(CGRect visible, CGFloat top, CGFloat bottom) CF_RETURNS_RETAINED;
CGMutablePathRef MakeBand(CGRect visible, CGFloat top, CGFloat bottom) {
    const CGMutablePathRef path = CGPathCreateMutable();
    const CGFloat left = CGRectGetMinX(visible) - 20.0, right = CGRectGetMaxX(visible) + 20.0;
    for (CGFloat x = left; x <= right; x += 10.0) {
        const CGPoint point = RibbonAt(x, top);
        x == left ? CGPathMoveToPoint(path, nullptr, point.x, point.y) : CGPathAddLineToPoint(path, nullptr, point.x, point.y);
    }
    for (CGFloat x = right; x >= left; x -= 10.0) {
        const CGPoint point = RibbonAt(x, bottom);
        CGPathAddLineToPoint(path, nullptr, point.x, point.y);
    }
    CGPathCloseSubpath(path);
    return path;
}

void DrawRibbon(CGContextRef context, CGRect visible) {
    // Two grey sweeps behind it.
    const CGMutablePathRef upper = CGPathCreateMutable();
    CGPathMoveToPoint(upper, nullptr, 300.0, -10.0);
    CGPathAddCurveToPoint(upper, nullptr, 560.0, 60.0, 800.0, 60.0, 1300.0, 175.0);
    CGPathAddLineToPoint(upper, nullptr, CGRectGetMaxX(visible) + 20.0, 240.0);
    CGPathAddLineToPoint(upper, nullptr, CGRectGetMaxX(visible) + 20.0, -10.0);
    CGPathCloseSubpath(upper);
    Fill(context, upper, Color(0x000000, 0.35));
    CGPathRelease(upper);
    const CGMutablePathRef lower = CGPathCreateMutable();
    CGPathMoveToPoint(lower, nullptr, 900.0, 140.0);
    CGPathAddCurveToPoint(lower, nullptr, 1060.0, 170.0, 1190.0, 230.0, CGRectGetMaxX(visible) + 20.0, 330.0 + 0.6 * (CGRectGetMaxX(visible) - kWidth));
    CGPathAddLineToPoint(lower, nullptr, CGRectGetMaxX(visible) + 20.0, 150.0);
    CGPathCloseSubpath(lower);
    Fill(context, lower, Color(0x8D8D93, 0.33));
    CGPathRelease(lower);

    const CGMutablePathRef edge = MakeBand(visible, -1.18, 1.18), band = MakeBand(visible, -1.0, 1.0);
    Fill(context, edge, Color(0x050505));
    Fill(context, band, Color(kRibbon));
    CGContextSaveGState(context);
    CGContextAddPath(context, band);
    CGContextClip(context);
    const CGRect area = CGRectMake(CGRectGetMinX(visible), -80.0, CGRectGetWidth(visible), 420.0);
    DrawDots(context, area, 15.0, Color(kDots), [](CGFloat x, CGFloat) {
        const CGFloat far = std::fabs(x - 700.0) / 580.0;      // none behind the menu, large at the ends
        return std::clamp<CGFloat>((far - 0.25) * 7.5, 0.0, 5.4);
    });
    CGContextRestoreGState(context);
    CGPathRelease(edge);
    CGPathRelease(band);
}

// ── Buttons ─────────────────────────────────────────────────────────────────

void DrawButton(CGContextRef context, Button button, CGPoint center) {
    struct Look {
        uint32_t    m_color;
        const char* m_letter;
    };
    static const Look kLooks[] = {{0, ""}, {0x7DB52C, "A"}, {0xB5302C, "B"}, {0x3566B4, "X"}};
    const Look& look = kLooks[static_cast<int>(button)];
    constexpr CGFloat kRadius = 9.5;
    FillCircle(context, center, kRadius, Color(0x1C1C1C));
    FillCircle(context, center, kRadius - 1.5, Color(look.m_color));
    FillCircle(context, CGPointMake(center.x, center.y + 0.5), kRadius - 4.0, Color(0x1C1C1C, 0.25));
    DrawText(context, look.m_letter, CGPointMake(center.x, center.y + 4.7), 13.5, 0.5, Color(0x101010));
}

// ── The badge ───────────────────────────────────────────────────────────────

/** Letters along a circle, their middle at the top. */
void DrawArcText(CGContextRef context, const std::string& text, CGPoint center, CGFloat radius, CGFloat size, CGFloat spacing, CGColorRef color) {
    const CTFontRef font = GetFont(true, size);
    std::vector<CTLineRef> letters;
    std::vector<CGFloat> widths;
    CGFloat total = -spacing;
    for (const char c : text) {
        letters.push_back(MakeLine(std::string(1, c), font, color, 0.0));
        widths.push_back(CTLineGetTypographicBounds(letters.back(), nullptr, nullptr, nullptr));
        total += widths.back() + spacing;
    }
    CGFloat at = -total / 2.0;
    for (size_t i = 0; i < letters.size(); ++i) {
        CGContextSaveGState(context);
        CGContextTranslateCTM(context, center.x, center.y);
        CGContextRotateCTM(context, (at + widths[i] / 2.0) / radius);
        DrawLine(context, letters[i], CGPointMake(0.0, -radius), 0.5);
        CGContextRestoreGState(context);
        at += widths[i] + spacing;
        CFRelease(letters[i]);
    }
}

/** A bat that stands on the end of its handle, 1 high, turned around the middle of the badge. */
void DrawBat(CGContextRef context, CGPoint center, CGFloat size, CGFloat turn, CGColorRef rubber, CGColorRef edge) {
    CGContextSaveGState(context);
    CGContextTranslateCTM(context, center.x, center.y);
    CGContextRotateCTM(context, turn);
    CGContextScaleCTM(context, size, size);
    const CGMutablePathRef blade = CGPathCreateMutable();
    CGPathAddArc(blade, nullptr, 0.0, -0.36, 0.32, M_PI * 0.80, M_PI * 0.20, false);
    CGPathAddQuadCurveToPoint(blade, nullptr, 0.10, -0.02, 0.065, 0.08);
    CGPathAddLineToPoint(blade, nullptr, -0.065, 0.08);
    CGPathAddQuadCurveToPoint(blade, nullptr, -0.10, -0.02, 0.32 * std::cos(M_PI * 0.80), -0.36 + 0.32 * std::sin(M_PI * 0.80));
    CGPathCloseSubpath(blade);
    Stroke(context, blade, edge, 0.055);
    Fill(context, blade, rubber);
    CGPathRelease(blade);
    const CGPathRef handle = CGPathCreateWithRoundedRect(CGRectMake(-0.075, 0.04, 0.15, 0.40), 0.03, 0.03, nullptr);
    Stroke(context, handle, edge, 0.055);
    Fill(context, handle, Color(0x0A0A0A));
    CGPathRelease(handle);
    CGContextSetFillColorWithColor(context, Color(0xFFFFFF));
    CGContextFillRect(context, CGRectMake(-0.02, 0.12, 0.04, 0.26));
    CGContextRestoreGState(context);
}

CGAffineTransform GetMenuTransform() {
    return CGAffineTransformRotate(CGAffineTransformMakeTranslation(758.0, 72.0), kMenuTilt);
}

constexpr CGFloat kMenuTop = 52.0;          // below it the rows begin
constexpr CGFloat kMenuWidth = 262.0;
CGFloat s_rowHeight = 30.0;
CGFloat s_menuFoot = 42.0;
constexpr CGFloat kSlant = 0.06;            // the sides stand a little straighter than the rows are turned

CGFloat GetMenuBottom(const Menu& menu) {
    return kMenuTop + 14.0 + std::max<CGFloat>(static_cast<CGFloat>(menu.m_rows.size()) * s_rowHeight + s_menuFoot, 214.0);
}

constexpr CGFloat kDialogWidth = 564.0;
constexpr CGFloat kDialogLeft = (kWidth - kDialogWidth) / 2.0;
constexpr CGFloat kDialogBarHeight = 54.0;
CGFloat s_actionHeight = 25.0;

}  // namespace

void SetFingerSize(bool isOn) {
    s_rowHeight = isOn ? 58.0 : 30.0;
    s_menuFoot = isOn ? 62.0 : 42.0;
    s_actionHeight = isOn ? 56.0 : 25.0;
}

CGColorRef Grey(CGFloat light, CGFloat alpha) {
    const auto part = static_cast<uint32_t>(std::lround(light * 255.0));
    return Color(part * 0x010101u, alpha);
}

CGColorRef Gold() {
    return Color(0xFFD300);
}

CGFloat DrawHeading(CGContextRef context, const std::string& text, CGPoint baseline, CGFloat size, CGFloat align, CGColorRef color) {
    if (color == nullptr) {
        color = Gold();
    }
    // The letters of the game are heavier than those of the font.
    const CTLineRef line = MakeLine(text, GetFont(true, size), color, size * 0.035);
    CGContextSaveGState(context);
    CGContextSetTextDrawingMode(context, kCGTextFillStroke);
    CGContextSetStrokeColorWithColor(context, color);
    CGContextSetLineWidth(context, size * 0.03);
    const CGFloat width = DrawLine(context, line, baseline, align);
    CGContextRestoreGState(context);
    CFRelease(line);
    return width;
}

CGFloat DrawText(CGContextRef context, const std::string& text, CGPoint baseline, CGFloat size, CGFloat align, CGColorRef color) {
    const CTLineRef line = MakeLine(text, GetFont(false, size), color, 0.0);
    const CGFloat width = DrawLine(context, line, baseline, align);
    CFRelease(line);
    return width;
}

void DrawCourt(CGContextRef context, CGRect visible) {
    DrawHall(context, visible);
    DrawTable(context);
    // Darker towards the edges, as the game's menus are.
    const CGGradientRef edge = MakeGradient({{0.0, Color(0x000000, 0.0)}, {0.55, Color(0x000000, 0.12)}, {1.0, Color(0x000000, 0.72)}});
    const CGPoint middle = CGPointMake(500.0, 420.0);
    CGContextDrawRadialGradient(context, edge, middle, 160.0, middle, 1000.0, kCGGradientDrawsAfterEndLocation);
    CGGradientRelease(edge);
    DrawRibbon(context, visible);
}

void DrawBadge(CGContextRef context, CGPoint center, CGFloat radius) {
    const CGFloat r = radius;
    const CGColorRef white = Color(0xF7F7F7), black = Color(0x060606);
    FillCircle(context, center, r, white);
    FillCircle(context, center, r * 0.965, black);
    FillCircle(context, center, r * 0.945, white);
    // The black arch with the name; its ends are round and hang a little over the circle.
    const auto drawArch = [context, center](CGFloat middle, CGFloat width, CGFloat from, CGColorRef color) {
        CGContextSetLineCap(context, kCGLineCapRound);
        CGContextSetStrokeColorWithColor(context, color);
        CGContextSetLineWidth(context, width);
        CGContextAddArc(context, center.x, center.y, middle, M_PI * (1.0 - from), M_PI * (2.0 + from), false);
        CGContextStrokePath(context);
        CGContextSetLineCap(context, kCGLineCapButt);
    };
    drawArch(r * 0.83, r * 0.46, 0.02, white);
    drawArch(r * 0.83, r * 0.42, 0.02, black);
    drawArch(r * 0.83, r * 0.36, 0.02, white);
    drawArch(r * 0.83, r * 0.33, 0.02, black);
    DrawArcText(context, "TABLE TENNIS", center, r * 0.715, r * 0.345, r * 0.022, white);
    FillCircle(context, center, r * 0.63, black);
    FillCircle(context, center, r * 0.595, white);
    DrawBat(context, CGPointMake(center.x, center.y + r * 0.10), r * 0.74, -0.60, black, white);
    DrawBat(context, CGPointMake(center.x, center.y + r * 0.10), r * 0.74, 0.60, Color(0xD6353B), white);
    // A ball between them, and three more on the lower half.
    FillCircle(context, CGPointMake(center.x, center.y - r * 0.44), r * 0.062, black);
    FillCircle(context, CGPointMake(center.x, center.y - r * 0.44), r * 0.044, white);
    for (const CGFloat turn : {-0.42, 0.0, 0.42}) {
        const CGPoint place = CGPointMake(center.x + std::sin(turn) * r * 0.785, center.y + std::cos(turn) * r * 0.785);
        FillCircle(context, place, r * 0.045, black);
    }
}

void DrawMenu(CGContextRef context, const Menu& menu) {
    CGContextSaveGState(context);
    CGContextConcatCTM(context, GetMenuTransform());
    const CGFloat bottom = GetMenuBottom(menu), foot = bottom - s_menuFoot;
    const auto left = [](CGFloat y) { return 14.0 + kSlant * -(y - kMenuTop); };

    // The dark sheet, and the grey bar at its end.
    FillPolygon(context, {{left(kMenuTop) - 4.0, 20.0}, {left(kMenuTop) + kMenuWidth + 4.0, 20.0}, {left(bottom) + kMenuWidth + 4.0, bottom + 4.0}, {left(bottom) - 4.0, bottom + 4.0}},
                Color(0x000000, 0.9));
    FillPolygon(context, {{left(kMenuTop), 24.0}, {left(kMenuTop) + kMenuWidth, 24.0}, {left(bottom) + kMenuWidth, bottom}, {left(bottom), bottom}}, Color(0x0B0B0D, 0.92));
    FillPolygon(context, {{left(foot), foot}, {left(foot) + kMenuWidth, foot}, {left(bottom) + kMenuWidth, bottom}, {left(bottom), bottom}},
                menu.m_selected == static_cast<int>(menu.m_rows.size()) ? Color(0xD8D8D8) : Color(0xBDBDBD));
    DrawText(context, "ACCEPT", CGPointMake(left(foot) + kMenuWidth - 36.0, foot + s_menuFoot / 2.0 + 7.0), 19.0, 1.0, Color(0x101010));
    DrawButton(context, Button::kAccept, CGPointMake(left(foot) + kMenuWidth - 21.0, foot + s_menuFoot / 2.0 + 0.5));

    // The blue tab with the heading grows out of the ribbon.
    const CGPathRef tabEdge = CGPathCreateWithRoundedRect(CGRectMake(-6.0, -4.0, kMenuWidth + 90.0, kMenuTop + 8.0), 27.0, 27.0, nullptr);
    CGContextSaveGState(context);
    CGContextClipToRect(context, CGRectMake(-20.0, -20.0, kMenuWidth + 44.0, 120.0));
    Fill(context, tabEdge, Color(0x050505));
    const CGPathRef tab = CGPathCreateWithRoundedRect(CGRectMake(-2.0, 0.0, kMenuWidth + 90.0, kMenuTop), 24.0, 24.0, nullptr);
    Fill(context, tab, Color(kRibbon));
    CGContextRestoreGState(context);
    CGPathRelease(tabEdge);
    CGPathRelease(tab);
    DrawHeading(context, menu.m_title, CGPointMake(26.0, 38.0), 37.0, 0.0);

    for (size_t i = 0; i < menu.m_rows.size(); ++i) {
        const CGFloat y = kMenuTop + 14.0 + static_cast<CGFloat>(i) * s_rowHeight;
        const bool isSelected = static_cast<int>(i) == menu.m_selected;
        if (isSelected) {
            FillPolygon(context, {{left(y), y}, {left(y) + kMenuWidth, y}, {left(y + s_rowHeight) + kMenuWidth, y + s_rowHeight}, {left(y + s_rowHeight), y + s_rowHeight}},
                        Color(0x343434));
        }
        DrawText(context, menu.m_rows[i], CGPointMake(left(y) + 22.0, y + s_rowHeight / 2.0 + 7.0), 20.0, 0.0, isSelected ? Gold() : Color(0x9A9A9A));
    }
    CGContextRestoreGState(context);
}

int FindMenuRow(const Menu& menu, CGPoint point) {
    const CGPoint p = CGPointApplyAffineTransform(point, CGAffineTransformInvert(GetMenuTransform()));
    const CGFloat bottom = GetMenuBottom(menu);
    if (p.x < 0.0 || p.x > kMenuWidth + 14.0) {
        return -1;
    }
    if (p.y >= bottom - s_menuFoot && p.y <= bottom + 6.0) {
        return static_cast<int>(menu.m_rows.size());
    }
    const auto row = static_cast<int>(std::floor((p.y - kMenuTop - 14.0) / s_rowHeight));
    return row >= 0 && row < static_cast<int>(menu.m_rows.size()) ? row : -1;
}

CGRect GetMenuFrame(const Menu& menu) {
    const CGRect frame = CGRectMake(-30.0, -12.0, kMenuWidth + 60.0, GetMenuBottom(menu) + 24.0);
    return CGRectIntegral(CGRectApplyAffineTransform(frame, GetMenuTransform()));
}

DialogLayout LayOutDialog(const Dialog& dialog) {
    constexpr CGFloat kAbove = 34.0, kBelow = 26.0;
    const auto lines = static_cast<CGFloat>(BreakText(dialog.m_text, kDialogWidth - 90.0).size());
    const CGFloat text = lines * kLineHeight;
    const CGFloat actions = std::max<CGFloat>(static_cast<CGFloat>(dialog.m_actions.size()) * s_actionHeight + 10.0, 34.0);
    const CGFloat middle = dialog.m_middle > 0.0 ? dialog.m_middle + 14.0 : 0.0;
    const CGFloat height = kDialogBarHeight + kAbove + text + middle + kBelow + actions;
    const CGFloat top = std::round((kHeight - height) / 2.0);
    DialogLayout layout;
    layout.m_frame = CGRectMake(kDialogLeft, top, kDialogWidth, height);
    layout.m_middle = CGRectMake(kDialogLeft, top + kDialogBarHeight + kAbove + text, kDialogWidth, dialog.m_middle);
    CGFloat y = top + height - actions + (actions - static_cast<CGFloat>(dialog.m_actions.size()) * s_actionHeight) / 2.0;
    for (size_t i = 0; i < dialog.m_actions.size(); ++i, y += s_actionHeight) {
        layout.m_actions.push_back(CGRectMake(kDialogLeft, y, kDialogWidth, s_actionHeight));
    }
    return layout;
}

void DrawDialog(CGContextRef context, const Dialog& dialog) {
    const DialogLayout layout = LayOutDialog(dialog);
    const CGRect bar = CGRectMake(kDialogLeft, CGRectGetMinY(layout.m_frame), kDialogWidth, kDialogBarHeight);
    const CGPathRef path = CGPathCreateWithRoundedRect(bar, kDialogBarHeight / 2.0, kDialogBarHeight / 2.0, nullptr);
    Fill(context, path, Color(kDialogBar));
    CGContextSaveGState(context);
    CGContextAddPath(context, path);
    CGContextClip(context);
    DrawDots(context, bar, 14.0, Color(kDots), [](CGFloat x, CGFloat) {
        return std::clamp<CGFloat>((std::fabs(x - kWidth / 2.0) / (kDialogWidth / 2.0) - 0.28) * 7.0, 0.0, 4.6);
    });
    CGContextRestoreGState(context);
    CGPathRelease(path);
    DrawHeading(context, dialog.m_title, CGPointMake(kWidth / 2.0, CGRectGetMinY(bar) + 40.0), 39.0, 0.5);

    CGFloat y = CGRectGetMaxY(bar) + 34.0 + 17.0;
    for (const std::string& line : BreakText(dialog.m_text, kDialogWidth - 90.0)) {
        DrawText(context, line, CGPointMake(kWidth / 2.0, y), kTextSize, 0.5, Color(0x9C9C9C));
        y += kLineHeight;
    }

    CGFloat top = CGRectGetMaxY(layout.m_frame) - 34.0;
    if (!layout.m_actions.empty()) {
        top = CGRectGetMinY(layout.m_actions.front()) - (CGRectGetMaxY(layout.m_frame) - CGRectGetMaxY(layout.m_actions.back()));
    }
    CGContextSetFillColorWithColor(context, Color(kActionBar));
    CGContextFillRect(context, CGRectMake(kDialogLeft, top, kDialogWidth, CGRectGetMaxY(layout.m_frame) - top));
    for (size_t i = 0; i < dialog.m_actions.size(); ++i) {
        const CGRect& row = layout.m_actions[i];
        if (static_cast<int>(i) == dialog.m_selected) {
            CGContextSetFillColorWithColor(context, Color(0xB4B4B4));
            CGContextFillRect(context, row);
        }
        DrawText(context, dialog.m_actions[i].m_text, CGPointMake(CGRectGetMaxX(row) - 37.0, CGRectGetMidY(row) + 6.0), 18.0, 1.0, Color(0x101010));
        DrawButton(context, dialog.m_actions[i].m_button, CGPointMake(CGRectGetMaxX(row) - 21.0, CGRectGetMidY(row)));
    }
}

void DrawRallyTable(CGContextRef context) {
    constexpr CGFloat kTop = 84.0, kLeft = 92.0, kRight = 472.0;
    CGContextSetFillColorWithColor(context, Color(0x2F6B43));
    CGContextFillRect(context, CGRectMake(kLeft, kTop, kRight - kLeft, 7.0));
    CGContextSetFillColorWithColor(context, Color(0xE6E6E6));
    CGContextFillRect(context, CGRectMake(kLeft, kTop - 2.0, kRight - kLeft, 2.0));
    const CGFloat middle = (kLeft + kRight) / 2.0;
    CGContextFillRect(context, CGRectMake(middle - 1.5, kTop - 26.0, 3.0, 24.0));
    CGContextSetFillColorWithColor(context, Color(0x3A3A3A));
    for (const CGFloat x : {kLeft + 40.0, middle - 14.0, middle + 9.0, kRight - 45.0}) {
        CGContextFillRect(context, CGRectMake(x, kTop + 7.0, 5.0, 19.0));
    }
}

void DrawRallyBat(CGContextRef context, bool isRight) {
    DrawBat(context, CGPointMake(kBatSize.width / 2.0, kBatSize.height * 0.62), 54.0, isRight ? 0.25 : -0.25, isRight ? Color(0xD6353B) : Color(0x3A3A3A), Color(0xE6E6E6));
}

void DrawBar(CGContextRef context, CGRect frame, double part) {
    const CGFloat round = CGRectGetHeight(frame) / 2.0;
    const CGPathRef whole = CGPathCreateWithRoundedRect(frame, round, round, nullptr);
    Fill(context, whole, Color(0x262626));
    CGContextSaveGState(context);
    CGContextAddPath(context, whole);
    CGContextClip(context);
    CGRect done = frame;
    done.size.width *= std::clamp(part, 0.0, 1.0);
    CGContextClipToRect(context, done);
    CGContextSetFillColorWithColor(context, Color(0x4C6680));
    CGContextFillRect(context, done);
    DrawDots(context, frame, 9.0, Color(kRibbon), [](CGFloat, CGFloat) { return CGFloat{2.6}; });
    CGContextRestoreGState(context);
    CGPathRelease(whole);
}

void DrawRing(CGContextRef context, CGFloat size) {
    const CGPoint middle = CGPointMake(size / 2.0, size / 2.0);
    FillCircle(context, middle, size * 0.48, Color(0x8E8E8E));
    FillCircle(context, middle, size * 0.42, Color(0x2B2B2B));
    CGContextSetStrokeColorWithColor(context, Gold());
    CGContextSetLineWidth(context, size * 0.10);
    CGContextAddArc(context, middle.x, middle.y, size * 0.35, 0.0, M_PI * 0.6, false);
    CGContextStrokePath(context);
    FillCircle(context, middle, size * 0.25, Color(0xD0D0D0));
    FillCircle(context, middle, size * 0.08, Color(0x2B2B2B));
}

CGImageRef MakePicture(CGRect frame, CGFloat scale, bool isOpaque, void (^draw)(CGContextRef)) {
    const auto width = static_cast<size_t>(std::max<CGFloat>(std::ceil(CGRectGetWidth(frame) * scale), 1.0));
    const auto height = static_cast<size_t>(std::max<CGFloat>(std::ceil(CGRectGetHeight(frame) * scale), 1.0));
    const CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    const uint32_t info = static_cast<uint32_t>(kCGBitmapByteOrder32Little)
        | static_cast<uint32_t>(isOpaque ? kCGImageAlphaNoneSkipFirst : kCGImageAlphaPremultipliedFirst);
    const CGContextRef context = CGBitmapContextCreate(nullptr, width, height, 8, 0, space, info);
    CGColorSpaceRelease(space);
    if (context == nullptr) {
        return nullptr;
    }
    CGContextTranslateCTM(context, 0.0, static_cast<CGFloat>(height));
    CGContextScaleCTM(context, scale, -scale);
    CGContextTranslateCTM(context, -CGRectGetMinX(frame), -CGRectGetMinY(frame));
    draw(context);
    const CGImageRef picture = CGBitmapContextCreateImage(context);
    CGContextRelease(context);
    return picture;
}

}  // namespace art

#endif  // TT_PLATFORM_APPLE
