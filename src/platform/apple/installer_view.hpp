/**
 * installer_view.hpp — the pages of the installer
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The same on macOS and iOS: a tree of layers and what the player can do in it. A small part
 * for each system (installer_macos.mm, installer_ios.mm) has the view, the buttons and the choice of a file.
 */
#pragma once

#include "installer/installation.hpp"

#import <Foundation/Foundation.h>
#import <QuartzCore/QuartzCore.h>

enum class InstallerKey { kUp, kDown, kAccept, kBack, kOther };

@protocol InstallerHost
/** Shows the files of the system; the answer comes with useFile:. */
- (void)installerWantsFile:(BOOL)isFolder;
/** Everything is there. */
- (void)installerIsDone;
/** The player wants to leave the program. Only on a Mac. */
- (void)installerWantsToQuit;
@end

/** All methods on the main thread. Points are in the view with y down. */
@interface InstallerScreen : NSObject

@property(nonatomic, readonly) CALayer* layer;

- (instancetype)initWithHost:(id<InstallerHost>)host place:(const installer::InstallPlace&)place;

/** `safe`: the part without a camera housing or round corners. */
- (void)layOutInSize:(CGSize)size safeArea:(CGRect)safe scale:(CGFloat)scale;
/** Once for each picture of the screen. */
- (void)update;

- (void)press:(InstallerKey)key;
- (void)movePointerTo:(CGPoint)point;
- (void)tapAt:(CGPoint)point;
/** Rows high enough for a finger. After the tap that shows it: the row under the finger must not move away. */
- (void)useFingers:(BOOL)areUsed;
/** A disc image or a folder. */
- (void)useFile:(NSURL*)url;

/** The app goes into the background, where a phone neither compiles nor encodes. The work goes on after resume. */
- (void)suspend;
- (void)resume;

@end
