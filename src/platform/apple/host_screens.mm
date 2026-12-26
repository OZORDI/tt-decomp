/**
 * host_screens.mm — signing in to the online service, and invitations
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Everything here happens on the main thread; the answers are given in another one, because
 * they lead to requests to the server.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/host_screens.h"

#include "platform/apple/app_window.hpp"

#include <cstdio>

#import <Foundation/Foundation.h>

namespace {

using SignInAnswer = void (*)(hostSignInChoice choice, const hostSignInForm* form);
using InviteAnswer = void (*)(bool isAccepted);

constexpr NSTimeInterval kInviteTime = 20.0;    // seconds until an invitation goes away

template <size_t kSize>
void CopyText(NSString* text, char (&out)[kSize]) {
    NSString* const trimmed = [text stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    if (![trimmed getCString:out maxLength:kSize encoding:NSUTF8StringEncoding]) {
        out[0] = '\0';
    }
}

void Answer(SignInAnswer answer, hostSignInChoice choice, hostSignInForm form) {
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{ answer(choice, &form); });
}

NSString* GetTitle(const hostSignInForm& form) {
    return form.m_isSignedIn ? [NSString stringWithFormat:@"%s is signed in", form.m_gamertag] : @"Play online";
}

NSString* GetText(const hostSignInForm& form) {
    if (form.m_message[0] != '\0') {
        return @(form.m_message);
    }
    return form.m_isSignedIn ? [NSString stringWithFormat:@"on the server %s", form.m_server]
                             : @"Sign in to a server that runs tt-server, or make a new account there.";
}

// ── macOS ───────────────────────────────────────────────────────────────────

#if TT_PLATFORM_MACOS

NSTextField* AddField(NSStackView* stack, Class kind, NSString* name, const char* pValue) {
    NSTextField* const field = [[kind alloc] initWithFrame:NSMakeRect(0, 0, 260, 24)];
    field.placeholderString = name;
    field.stringValue = @(pValue);
    [field.widthAnchor constraintEqualToConstant:260].active = YES;
    [stack addArrangedSubview:field];
    return field;
}

void ShowSignIn(NSWindow* window, const hostSignInForm& form, SignInAnswer answer) {
    NSAlert* const alert = [NSAlert new];
    alert.messageText = GetTitle(form);
    alert.informativeText = GetText(form);
    if (form.m_isSignedIn) {
        [alert addButtonWithTitle:@"Done"];
        [alert addButtonWithTitle:@"Friends and Leaderboards"];
        [alert addButtonWithTitle:@"Sign Out"];
        [alert beginSheetModalForWindow:window completionHandler:^(NSModalResponse response) {
            Answer(answer, response == NSAlertSecondButtonReturn  ? HOST_SIGN_IN_OPEN_PAGE
                           : response == NSAlertThirdButtonReturn ? HOST_SIGN_IN_SIGN_OUT
                                                                  : HOST_SIGN_IN_CANCEL, form);
        }];
        return;
    }
    NSStackView* const stack = [NSStackView new];
    stack.orientation = NSUserInterfaceLayoutOrientationVertical;
    stack.alignment = NSLayoutAttributeLeading;
    NSTextField* const server = AddField(stack, NSTextField.class, @"Server, like play.example.com", form.m_server);
    NSTextField* const gamertag = AddField(stack, NSTextField.class, @"Gamertag", form.m_gamertag);
    NSTextField* const password = AddField(stack, NSSecureTextField.class, @"Password", "");
    server.nextKeyView = gamertag;
    gamertag.nextKeyView = password;
    password.nextKeyView = server;
    [stack setFrameSize:stack.fittingSize];
    alert.accessoryView = stack;
    [alert addButtonWithTitle:@"Sign In"];
    [alert addButtonWithTitle:@"Create Account"];
    [alert addButtonWithTitle:@"Cancel"];
    [alert layout];
    alert.window.initialFirstResponder =
        server.stringValue.length == 0 ? server : gamertag.stringValue.length == 0 ? gamertag : password;
    [alert beginSheetModalForWindow:window completionHandler:^(NSModalResponse response) {
        hostSignInForm filled = form;
        CopyText(server.stringValue, filled.m_server);
        CopyText(gamertag.stringValue, filled.m_gamertag);
        CopyText(password.stringValue, filled.m_password);
        Answer(answer, response == NSAlertFirstButtonReturn    ? HOST_SIGN_IN
                       : response == NSAlertSecondButtonReturn ? HOST_SIGN_IN_CREATE
                                                               : HOST_SIGN_IN_CANCEL, filled);
    }];
}

#else

// ── iOS ─────────────────────────────────────────────────────────────────────

void ShowSignIn(UIWindow* window, const hostSignInForm& form, SignInAnswer answer) {
    UIAlertController* const alert = [UIAlertController alertControllerWithTitle:GetTitle(form) message:GetText(form)
                                                                  preferredStyle:UIAlertControllerStyleAlert];
    __weak UIAlertController* const weakAlert = alert;
    const hostSignInForm copy = form;
    const auto addButton = [alert, weakAlert, copy, answer](NSString* title, UIAlertActionStyle style,
                                                            hostSignInChoice choice) {
        [alert addAction:[UIAlertAction actionWithTitle:title style:style handler:^(UIAlertAction*) {
            hostSignInForm filled = copy;
            NSArray<UITextField*>* const fields = weakAlert.textFields;
            if (fields.count == 3) {
                CopyText(fields[0].text, filled.m_server);
                CopyText(fields[1].text, filled.m_gamertag);
                CopyText(fields[2].text, filled.m_password);
            }
            Answer(answer, choice, filled);
        }]];
    };
    if (form.m_isSignedIn) {
        addButton(@"Friends and Leaderboards", UIAlertActionStyleDefault, HOST_SIGN_IN_OPEN_PAGE);
        addButton(@"Sign Out", UIAlertActionStyleDestructive, HOST_SIGN_IN_SIGN_OUT);
        addButton(@"Done", UIAlertActionStyleCancel, HOST_SIGN_IN_CANCEL);
    } else {
        const auto addField = [alert](NSString* name, NSString* value, UIKeyboardType keyboard, UITextContentType type) {
            [alert addTextFieldWithConfigurationHandler:^(UITextField* field) {
                field.placeholder = name;
                field.text = value;
                field.keyboardType = keyboard;
                field.textContentType = type;
                field.secureTextEntry = type == UITextContentTypePassword;
                field.autocapitalizationType = UITextAutocapitalizationTypeNone;
                field.autocorrectionType = UITextAutocorrectionTypeNo;
            }];
        };
        addField(@"Server, like play.example.com", @(form.m_server), UIKeyboardTypeURL, UITextContentTypeURL);
        addField(@"Gamertag", @(form.m_gamertag), UIKeyboardTypeDefault, UITextContentTypeUsername);
        addField(@"Password", @"", UIKeyboardTypeDefault, UITextContentTypePassword);
        addButton(@"Sign In", UIAlertActionStyleDefault, HOST_SIGN_IN);
        addButton(@"Create Account", UIAlertActionStyleDefault, HOST_SIGN_IN_CREATE);
        addButton(@"Cancel", UIAlertActionStyleCancel, HOST_SIGN_IN_CANCEL);
    }
    [window.rootViewController presentViewController:alert animated:YES completion:nil];
}

#endif

}  // namespace

// ── Invitations ─────────────────────────────────────────────────────────────

/** A small box at the top of the picture that does not take the keyboard from the game. */
@interface InviteBox : NSObject
- (void)showWithText:(NSString*)text answer:(InviteAnswer)answer;
@end

@implementation InviteBox {
    InviteAnswer _answer;
    NSUInteger _number;
#if TT_PLATFORM_MACOS
    NSPanel* _panel;
#else
    UIView* _box;
#endif
}

- (void)accept {
    [self finish:true];
}

- (void)decline {
    [self finish:false];
}

- (void)finish:(bool)isAccepted {
    const InviteAnswer answer = _answer;
    [self hide];
    if (answer != nullptr) {
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{ answer(isAccepted); });
    }
}

- (void)hide {
    _answer = nullptr;
    ++_number;
#if TT_PLATFORM_MACOS
    [_panel orderOut:nil];
    _panel = nil;
#else
    [_box removeFromSuperview];
    _box = nil;
#endif
}

- (void)showWithText:(NSString*)text answer:(InviteAnswer)answer {
    [self hide];
    AppWindow* const window = appWindow_Get();
    if (window == nil) {
        return;
    }
    _answer = answer;
    [self addBoxWithText:text toWindow:window];
    const NSUInteger number = _number;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(kInviteTime * NSEC_PER_SEC)),
                   dispatch_get_main_queue(), ^{
        if (self->_number == number) {
            [self hide];        // the invitation stays on the page of the server
        }
    });
}

#if TT_PLATFORM_MACOS

- (void)addBoxWithText:(NSString*)text toWindow:(NSWindow*)window {
    NSStackView* const stack = [NSStackView stackViewWithViews:@[
        [NSTextField labelWithString:text],
        [NSButton buttonWithTitle:@"Join" target:self action:@selector(accept)],
        [NSButton buttonWithTitle:@"Not Now" target:self action:@selector(decline)]
    ]];
    stack.edgeInsets = NSEdgeInsetsMake(12, 16, 12, 16);
    const NSSize size = stack.fittingSize;
    const NSRect around = window.frame;
    const NSRect frame = NSMakeRect(NSMidX(around) - size.width / 2, NSMaxY(around) - size.height - 60, size.width,
                                    size.height);
    _panel = [[NSPanel alloc] initWithContentRect:frame
                                        styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
                                          backing:NSBackingStoreBuffered
                                            defer:NO];
    _panel.releasedWhenClosed = NO;
    _panel.becomesKeyOnlyIfNeeded = YES;
    _panel.level = NSMainMenuWindowLevel + 2;       // above the picture in full screen
    _panel.collectionBehavior = NSWindowCollectionBehaviorFullScreenAuxiliary;
    _panel.opaque = NO;
    _panel.backgroundColor = NSColor.clearColor;
    NSVisualEffectView* const background = [[NSVisualEffectView alloc] initWithFrame:NSMakeRect(0, 0, size.width, size.height)];
    background.material = NSVisualEffectMaterialHUDWindow;
    background.state = NSVisualEffectStateActive;
    background.wantsLayer = YES;
    background.layer.cornerRadius = 12;
    stack.frame = background.bounds;
    [background addSubview:stack];
    _panel.contentView = background;
    [_panel orderFrontRegardless];
}

#else

- (void)addBoxWithText:(NSString*)text toWindow:(UIWindow*)window {
    UILabel* const label = [UILabel new];
    label.text = text;
    label.textColor = UIColor.whiteColor;
    UIButton* const join = [UIButton buttonWithType:UIButtonTypeSystem];
    [join setTitle:@"Join" forState:UIControlStateNormal];
    [join addTarget:self action:@selector(accept) forControlEvents:UIControlEventTouchUpInside];
    UIButton* const later = [UIButton buttonWithType:UIButtonTypeSystem];
    [later setTitle:@"Not Now" forState:UIControlStateNormal];
    [later addTarget:self action:@selector(decline) forControlEvents:UIControlEventTouchUpInside];

    UIStackView* const stack = [[UIStackView alloc] initWithArrangedSubviews:@[ label, join, later ]];
    stack.spacing = 16;
    stack.layoutMargins = UIEdgeInsetsMake(8, 16, 8, 16);
    stack.layoutMarginsRelativeArrangement = YES;
    stack.backgroundColor = [UIColor colorWithWhite:0.1 alpha:0.85];
    stack.layer.cornerRadius = 12;
    stack.translatesAutoresizingMaskIntoConstraints = NO;
    [window addSubview:stack];
    [NSLayoutConstraint activateConstraints:@[
        [stack.centerXAnchor constraintEqualToAnchor:window.centerXAnchor],
        [stack.topAnchor constraintEqualToAnchor:window.safeAreaLayoutGuide.topAnchor constant:12],
        [stack.heightAnchor constraintGreaterThanOrEqualToConstant:52]
    ]];
    _box = stack;
}

#endif

@end

// ── Interface ───────────────────────────────────────────────────────────────

bool hostScreens_ShowSignIn(const hostSignInForm* pForm, SignInAnswer answer) {
    const hostSignInForm form = *pForm;
    dispatch_async(dispatch_get_main_queue(), ^{
        AppWindow* const window = appWindow_Get();
        if (window == nil) {
            Answer(answer, HOST_SIGN_IN_CANCEL, form);
            return;
        }
        ShowSignIn(window, form, answer);
    });
    return true;
}

void hostScreens_ShowInvite(const char* pGamertag, InviteAnswer answer) {
    NSString* const text = [NSString stringWithFormat:@"%s invites you to a match", pGamertag];
    dispatch_async(dispatch_get_main_queue(), ^{
        static InviteBox* s_box = nil;
        if (s_box == nil) {
            s_box = [InviteBox new];
        }
        [s_box showWithText:text answer:answer];
    });
}

bool hostScreens_OpenPage(const char* pUrl) {
    NSURL* const url = [NSURL URLWithString:@(pUrl)];
    if (url == nil || !([url.scheme isEqualToString:@"http"] || [url.scheme isEqualToString:@"https"])) {
        return false;
    }
    dispatch_async(dispatch_get_main_queue(), ^{
#if TT_PLATFORM_MACOS
        [NSWorkspace.sharedWorkspace openURL:url];
#else
        [UIApplication.sharedApplication openURL:url options:@{} completionHandler:nil];
#endif
    });
    return true;
}

#endif  // TT_PLATFORM_APPLE
