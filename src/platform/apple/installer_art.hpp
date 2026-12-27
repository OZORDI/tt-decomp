/**
 * installer_art.hpp — draws the parts of the installer's screens
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The screens have the look of the game's menus, but before the installation none of the
 * game's pictures are there, and none are in the program: everything is drawn here, with two free fonts. All sizes are in
 * points of a picture of 1280 x 720 with y down, as in the game.
 */
#pragma once

#include <string>
#include <vector>

#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>

namespace art {

constexpr CGFloat kWidth = 1280.0;
constexpr CGFloat kHeight = 720.0;

/** The buttons of a controller, by their place: down, right, left. */
enum class Button { kNone, kAccept, kBack, kOther };

/** Makes rows and answers as high as a finger needs them. Before anything is drawn. */
void SetFingerSize(bool isOn);

struct Action {
    Button      m_button;
    std::string m_text;
};

/** The red court with a table, over all of `visible`, and the blue ribbon. */
void DrawCourt(CGContextRef context, CGRect visible);
/** The round sign of the title page. `center`: its middle. */
void DrawBadge(CGContextRef context, CGPoint center, CGFloat radius);

/** Yellow letters of the headings, or another color. Returns the width. `align`: 0 left, 0.5 middle, 1 right. */
CGFloat DrawHeading(CGContextRef context, const std::string& text, CGPoint baseline, CGFloat size, CGFloat align, CGColorRef color = nullptr);
/** One line of small text. */
CGFloat DrawText(CGContextRef context, const std::string& text, CGPoint baseline, CGFloat size, CGFloat align, CGColorRef color);

/** The slanted menu that hangs on the ribbon. */
struct Menu {
    std::string              m_title;
    std::vector<std::string> m_rows;
    int                      m_selected = 0;
};
void DrawMenu(CGContextRef context, const Menu& menu);
/** The row at a point: -1 none, m_rows.size() the bar "ACCEPT". */
int FindMenuRow(const Menu& menu, CGPoint point);
/** Where the menu is, with everything that it covers. */
CGRect GetMenuFrame(const Menu& menu);

/** The box with a rounded blue bar. A text can have several paragraphs. */
struct Dialog {
    std::string         m_title;
    std::string         m_text;
    std::vector<Action> m_actions;
    CGFloat             m_middle = 0.0;     // room between the text and the actions, for the progress
    int                 m_selected = -1;    // the action under the mouse
};
struct DialogLayout {
    CGRect              m_frame;
    CGRect              m_middle;
    std::vector<CGRect> m_actions;
};
DialogLayout LayOutDialog(const Dialog& dialog);
void DrawDialog(CGContextRef context, const Dialog& dialog);

/** The table from the side for the rally of the progress, in a frame of kRallySize. */
constexpr CGSize kRallySize = {564.0, 110.0};
void DrawRallyTable(CGContextRef context);
void DrawRallyBat(CGContextRef context, bool isRight);
constexpr CGSize kBatSize = {44.0, 60.0};

/** The bar of the progress: dotted blue on dark grey. */
void DrawBar(CGContextRef context, CGRect frame, double part);
/** A ring that is turned while the program works. */
void DrawRing(CGContextRef context, CGFloat size);

/** Runs `draw` with the origin at `frame` and returns the picture. The caller releases it. */
CGImageRef MakePicture(CGRect frame, CGFloat scale, bool isOpaque, void (^draw)(CGContextRef context)) CF_RETURNS_RETAINED;

CGColorRef Grey(CGFloat light, CGFloat alpha = 1.0) CF_RETURNS_NOT_RETAINED;
CGColorRef Gold() CF_RETURNS_NOT_RETAINED;

}  // namespace art
