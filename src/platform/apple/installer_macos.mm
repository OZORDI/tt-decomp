/**
 * installer_macos.mm — the installer in the window of the Mac program
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "platform/platform.h"

#if TT_PLATFORM_MACOS

#include "platform/apple/app_window.hpp"
#include "platform/apple/install_setup.hpp"
#include "platform/apple/installer_sounds.hpp"
#include "platform/apple/installer_view.hpp"
#include "platform/apple/pointer_rest.hpp"
#include "platform/apple/touch_surface.hpp"
#include "platform/host_installer.h"

#include "installer/mods.hpp"

#include <cstdlib>

#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

@interface InstallerView : NSView <InstallerHost>
@property(nonatomic, readonly) InstallerScreen* screen;
@property(nonatomic, readonly) BOOL isDone;
- (void)startIn:(const installer::InstallPlace&)place;
@end

@implementation InstallerView

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    self.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    [self registerForDraggedTypes:@[NSPasteboardTypeFileURL]];
    [self addTrackingArea:[[NSTrackingArea alloc]
                              initWithRect:NSZeroRect
                                   options:NSTrackingMouseMoved | NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect
                                     owner:self
                                  userInfo:nil]];
    pointer::HideAtRest(self);
    return self;
}

- (void)startIn:(const installer::InstallPlace&)place {
    _screen = [[InstallerScreen alloc] initWithHost:self place:place];
    self.layer = _screen.layer;
    self.wantsLayer = YES;
    [self layOut];
    InstallerScreen* const screen = _screen;
    touch::AddSurface(self, ^(const touch::Contact& contact) {
        if (contact.m_phase == touch::Phase::kEnded) {
            [screen tapAt:contact.m_point];
            [screen useFingers:YES];
        } else if (contact.m_phase != touch::Phase::kCancelled) {
            [screen movePointerTo:contact.m_point];
        }
    });
}

- (void)layOut {
    [_screen layOutInSize:self.bounds.size safeArea:self.bounds scale:self.window.backingScaleFactor ?: 2.0];
}

- (void)setFrameSize:(NSSize)size {
    [super setFrameSize:size];
    [self layOut];
}

- (void)viewDidChangeBackingProperties {
    [super viewDidChangeBackingProperties];
    [self layOut];
}

- (BOOL)isFlipped {
    return YES;
}

- (BOOL)acceptsFirstResponder {
    return YES;
}

- (BOOL)acceptsFirstMouse:(NSEvent*)event {
    (void)event;
    return YES;
}

- (void)mouseMoved:(NSEvent*)event {
    if (touch::IsMouseFromFinger()) {
        return;
    }
    [_screen useFingers:NO];
    [_screen movePointerTo:[self convertPoint:event.locationInWindow fromView:nil]];
}

- (void)mouseUp:(NSEvent*)event {
    if (touch::IsMouseFromFinger()) {
        return;
    }
    [_screen tapAt:[self convertPoint:event.locationInWindow fromView:nil]];
}

/** Back, as in the menus of the game. */
- (void)rightMouseUp:(NSEvent*)event {
    (void)event;
    if (!touch::IsMouseFromFinger()) {
        [_screen press:InstallerKey::kBack];
    }
}

- (void)keyDown:(NSEvent*)event {
    if (event.isARepeat || event.charactersIgnoringModifiers.length == 0) {
        return;
    }
    switch ([event.charactersIgnoringModifiers characterAtIndex:0]) {
    case NSUpArrowFunctionKey:   [_screen press:InstallerKey::kUp]; break;
    case NSDownArrowFunctionKey: [_screen press:InstallerKey::kDown]; break;
    case NSCarriageReturnCharacter:
    case NSEnterCharacter:
    case ' ':                    [_screen press:InstallerKey::kAccept]; break;
    case 27:                                                                    // Escape
    case NSDeleteCharacter:      [_screen press:InstallerKey::kBack]; break;
    case 'x':                    [_screen press:InstallerKey::kOther]; break;
    default: break;
    }
}

// ── A file that is dropped onto the window ──────────────────────────────────

- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender {
    (void)sender;
    return NSDragOperationGeneric;
}

- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender {
    NSURL* const url = [NSURL URLFromPasteboard:sender.draggingPasteboard];
    if (url == nil) {
        return NO;
    }
    [_screen useFile:url.filePathURL ?: url];
    return YES;
}

// ── What the pages want ─────────────────────────────────────────────────────

- (void)installerWantsFile:(BOOL)isFolder {
    if (const char* const pPath = std::getenv("TT_INSTALL_SOURCE")) {       // for checks, with TT_BUTTONS
        [_screen useFile:[NSURL fileURLWithPath:@(pPath)]];
        return;
    }
    NSOpenPanel* const panel = [NSOpenPanel openPanel];
    panel.canChooseDirectories = isFolder;
    panel.canChooseFiles = !isFolder;
    panel.message = isFolder ? @"Choose the folder with the files of the disc. It has the file default.xex in it."
                             : @"Choose the disc image of Table Tennis for the Xbox 360.";
    panel.prompt = @"Install";
    InstallerScreen* const screen = _screen;
    [panel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse answer) {
        if (answer == NSModalResponseOK && panel.URL != nil) {
            [screen useFile:panel.URL];
        }
    }];
}

- (void)installerIsDone {
    _isDone = YES;
}

- (void)installerWantsToQuit {
    std::exit(0);
}

@end

void hostInstaller_Run(void) {
    @autoreleasepool {
        const installer::InstallPlace place = installSetup_GetPlace();
        if (place.m_root.empty()
            || (installSetup_GetState(place) == installer::InstallState::kReady && !installer::NeedModsUpdate(place))) {
            return;
        }
        NSWindow* const window = appWindow_Open();
        if (window == nil) {
            return;
        }
        NSResponder* const before = window.firstResponder;
        InstallerView* const view = [[InstallerView alloc] initWithFrame:window.contentView.bounds];
        [window.contentView addSubview:view];
        [view startIn:place];
        [window makeFirstResponder:view];
        while (!view.isDone) {
            @autoreleasepool {
                [view.screen update];
                appWindow_PollEvents(1.0 / 60.0);
            }
        }
        [window makeFirstResponder:before];
        [view removeFromSuperview];
        sounds::Stop();
    }
}

#endif  // TT_PLATFORM_MACOS
