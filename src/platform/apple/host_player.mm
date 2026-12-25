/**
 * host_player.mm — Game Center
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Follows "Authenticating a player" in Apple's documentation: the handler is set when the
 * game starts, and GameKit calls it with a view controller if the player has to do something, with an error if he is not
 * available, and with neither if he is signed in.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/host_player.h"

#include "platform/apple/app_window.hpp"
#include "platform/host_renderer.hpp"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#import <CommonCrypto/CommonDigest.h>
#import <Foundation/Foundation.h>
#import <GameKit/GameKit.h>
#if TT_PLATFORM_MACOS
#import <Security/SecTask.h>
#endif

namespace {

std::mutex s_mutex;                         // for the next two
hostPlayer s_player;
bool s_isSignedIn = false;
std::atomic<uint32_t> s_changeCount{0};
std::atomic<bool> s_isAsking{false};
std::atomic<bool> s_isUsable{false};        // GameKit may be called

// ── Accounts ────────────────────────────────────────────────────────────────

uint64_t Hash(NSString* id) {
    NSData* const text = [id dataUsingEncoding:NSUTF8StringEncoding];
    uint8_t digest[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256(text.bytes, static_cast<CC_LONG>(text.length), digest);
    uint64_t hash;
    std::memcpy(&hash, digest, sizeof(hash));
    return hash;
}

/** A gamertag has letters, digits and spaces, so the fonts of the game are sure to have only those. */
void CopyName(NSString* name, char (&out)[kHostPlayerNameSize]) {
    NSString* const latin = [name stringByApplyingTransform:@"Any-Latin; Latin-ASCII" reverse:NO] ?: name;
    size_t length = 0;
    for (NSUInteger i = 0; i < latin.length && length < sizeof(out) - 1; ++i) {
        const unichar c = [latin characterAtIndex:i];
        const bool isKnown = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
        if (isKnown) {
            out[length++] = static_cast<char>(c);
        } else if (length > 0 && out[length - 1] != ' ') {
            out[length++] = ' ';
        }
    }
    while (length > 0 && out[length - 1] == ' ') {
        --length;
    }
    out[length] = '\0';
}

/** Null: nobody is signed in. Prints neither the name nor the id. */
void SetPlayer(const hostPlayer* pPlayer) {
    const std::lock_guard lock(s_mutex);
    const bool isSame = pPlayer == nullptr ? !s_isSignedIn
        : s_isSignedIn && pPlayer->m_accountHash == s_player.m_accountHash &&
              pPlayer->m_canPlayOnline == s_player.m_canPlayOnline && pPlayer->m_canTalk == s_player.m_canTalk &&
              std::strcmp(pPlayer->m_name, s_player.m_name) == 0;
    if (isSame) {
        return;
    }
    s_isSignedIn = pPlayer != nullptr;
    if (pPlayer != nullptr) {
        s_player = *pPlayer;
    }
    s_changeCount.fetch_add(1);
    std::fprintf(stderr, "[host] Game Center: %s\n", s_isSignedIn ? "a player is signed in" : "nobody is signed in");
}

// ── Without an account, for checks ──────────────────────────────────────────

/**
 * TT_PLAYERS="1500:Anna,2000:-,ask:Zoe" signs players in and out at these pictures, without Game Center: "-" is nobody.
 * "ask" is what comes out of the sign-in screen, which stays open for two seconds.
 */
class PlayerScript {
public:
    bool IsUsed() const { return !m_entries.empty(); }

    void Update() {
        const uint32_t picture = hostRenderer_GetPictureNumber();
        const std::lock_guard lock(m_mutex);
        for (Entry& entry : m_entries) {
            if (!entry.m_isDone && !entry.m_isAnswer && picture >= entry.m_picture) {
                entry.m_isDone = true;
                SignIn(entry.m_name);
            }
        }
        if (s_isAsking && picture >= m_answerPicture) {
            for (const Entry& entry : m_entries) {
                if (entry.m_isAnswer) {
                    SignIn(entry.m_name);
                }
            }
            s_isAsking = false;
        }
    }

    bool Ask() {
        constexpr uint32_t kOpenPictures = 120;
        const std::lock_guard lock(m_mutex);
        for (const Entry& entry : m_entries) {
            if (entry.m_isAnswer) {
                m_answerPicture = hostRenderer_GetPictureNumber() + kOpenPictures;
                s_isAsking = true;
                return true;
            }
        }
        return false;
    }

    static PlayerScript& Get() {
        static PlayerScript s_script;
        return s_script;
    }

private:
    struct Entry {
        std::string m_name;
        uint32_t m_picture = 0;
        bool m_isAnswer = false;
        bool m_isDone = false;
    };

    PlayerScript() {
        const char* const text = std::getenv("TT_PLAYERS");
        for (NSString* const part in [@(text != nullptr ? text : "") componentsSeparatedByString:@","]) {
            const NSRange colon = [part rangeOfString:@":"];
            if (colon.location == NSNotFound) {
                continue;
            }
            Entry entry;
            NSString* const time = [part substringToIndex:colon.location];
            entry.m_name = [part substringFromIndex:colon.location + 1].UTF8String;
            entry.m_isAnswer = [time isEqualToString:@"ask"];
            entry.m_picture = static_cast<uint32_t>(time.intValue);
            m_entries.push_back(entry);
        }
    }

    static void SignIn(const std::string& name) {
        if (name == "-") {
            SetPlayer(nullptr);
            return;
        }
        hostPlayer player = {};
        player.m_accountHash = Hash(@(name.c_str()));
        player.m_canPlayOnline = true;
        player.m_canTalk = true;
        CopyName(@(name.c_str()), player.m_name);
        SetPlayer(&player);
    }

    std::mutex m_mutex;
    std::vector<Entry> m_entries;
    uint32_t m_answerPicture = 0;
};

// ── Game Center; all of it on the main thread ───────────────────────────────

/** How long a screen of the game waits for GameKit to say something. */
constexpr NSTimeInterval kAnswerTime = 10.0;

AppViewController* s_panel = nil;           // what GameKit wants to show and has not shown yet, or shows now
bool s_isPanelShown = false;
bool s_mayAsk = false;
NSDate* s_askedAt = nil;                    // the game waits since then

/**
 * The system refuses to start a Mac program that claims the entitlement without a profile, and GameKit does nothing
 * for one that lacks it. So a program without it, like every one that is built without a team, leaves GameKit alone.
 */
bool IsSignedForGameCenter() {
    if (NSBundle.mainBundle.bundleIdentifier == nil) {
        return false;
    }
    const char* const choice = std::getenv("TT_GAME_CENTER");
    if (choice != nullptr) {
        return std::strcmp(choice, "0") != 0;   // for checks of the errors that GameKit reports
    }
#if TT_PLATFORM_MACOS
    const SecTaskRef task = SecTaskCreateFromSelf(kCFAllocatorDefault);
    if (task == nullptr) {
        return false;
    }
    const CFTypeRef value = SecTaskCopyValueForEntitlement(task, CFSTR("com.apple.developer.game-center"), nullptr);
    CFRelease(task);
    const bool isAllowed = value == kCFBooleanTrue;
    if (value != nullptr) {
        CFRelease(value);
    }
    return isAllowed;
#else
    return true;                                // iOS cannot be asked; GameKit answers with an error
#endif
}

bool IsPanelOnScreen() {
#if TT_PLATFORM_MACOS
    return s_panel.viewLoaded && s_panel.view.window != nil && s_panel.view.window.visible;
#else
    return s_panel.presentingViewController != nil;
#endif
}

void HidePanel() {
    if (s_panel != nil && s_isPanelShown && IsPanelOnScreen()) {
#if TT_PLATFORM_MACOS
        GKDialogController* const dialog = GKDialogController.sharedDialogController;
        [dialog dismiss:dialog];
#else
        [s_panel dismissViewControllerAnimated:YES completion:nil];
#endif
    }
    s_panel = nil;
    s_isPanelShown = false;
}

void StopAsking() {
    s_askedAt = nil;
    s_isAsking = false;
}

void ShowPanel() {
    AppWindow* const window = appWindow_Get();
    if (s_panel == nil || s_isPanelShown || window == nil) {
        return;
    }
#if TT_PLATFORM_MACOS
    GKDialogController* const dialog = GKDialogController.sharedDialogController;
    dialog.parentWindow = window;
    s_isPanelShown = [dialog presentViewController:(NSViewController<GKViewController>*)s_panel];
#else
    [window.rootViewController presentViewController:s_panel animated:YES completion:nil];
    s_isPanelShown = true;
#endif
    s_askedAt = NSDate.date;
    s_isAsking = s_isPanelShown;
}

/** GameKit does not have to tell that its panel was closed, and the game waits as long as it is open. */
void WatchPanel() {
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC / 10), dispatch_get_main_queue(), ^{
        if (!s_isAsking) {
            return;
        }
        const bool isOver = -s_askedAt.timeIntervalSinceNow > (s_isPanelShown ? 1.0 : kAnswerTime);
        if (isOver && !(s_isPanelShown && IsPanelOnScreen())) {
            StopAsking();
            HidePanel();
            return;
        }
        WatchPanel();
    });
}

void ReadLocalPlayer() {
    GKLocalPlayer* const local = GKLocalPlayer.local;
    // Without a lasting id his saved games could not be found again, so the player without an account goes on.
    if (!local.authenticated || !local.scopedIDsArePersistent || local.gamePlayerID.length == 0) {
        SetPlayer(nullptr);
        return;
    }
    hostPlayer player = {};
    player.m_accountHash = Hash(local.gamePlayerID);
    player.m_canPlayOnline = !local.multiplayerGamingRestricted;
    player.m_canTalk = !local.personalizedCommunicationRestricted && !local.underage;
    CopyName(local.alias, player.m_name);
    SetPlayer(&player);
}

void OnAnswer(AppViewController* panel, NSError* error) {
    HidePanel();
    if (panel != nil) {
        s_panel = panel;
        if (s_mayAsk || s_isAsking) {
            s_mayAsk = false;
            ShowPanel();
            WatchPanel();
        }
        return;
    }
    if (error != nil) {
        std::fprintf(stderr, "[host] Game Center is not available: %s %ld\n", error.domain.UTF8String,
                     static_cast<long>(error.code));
    }
    ReadLocalPlayer();
    StopAsking();       // last: the game looks who has signed in when the screen has closed
}

void SetHandler() {
    GKLocalPlayer.local.authenticateHandler = ^(AppViewController* panel, NSError* error) {
        dispatch_async(dispatch_get_main_queue(), ^{
            OnAnswer(panel, error);
        });
    };
}

}  // namespace

void hostPlayer_Start(bool mayAsk) {
    if (PlayerScript::Get().IsUsed()) {
        return;
    }
    @autoreleasepool {
        s_isUsable = IsSignedForGameCenter();
        if (!s_isUsable) {
            std::fprintf(stderr, "[host] this program is not signed for Game Center: the local player plays\n");
            return;
        }
    }
    dispatch_async(dispatch_get_main_queue(), ^{
        s_mayAsk = mayAsk;
        [NSNotificationCenter.defaultCenter addObserverForName:GKPlayerAuthenticationDidChangeNotificationName
                                                        object:nil
                                                         queue:NSOperationQueue.mainQueue
                                                    usingBlock:^(NSNotification*) {
                                                        ReadLocalPlayer();
                                                    }];
        SetHandler();
    });
}

uint32_t hostPlayer_GetChangeCount() {
    if (PlayerScript::Get().IsUsed()) {
        PlayerScript::Get().Update();
    }
    return s_changeCount;
}

bool hostPlayer_Get(hostPlayer* pPlayer) {
    const std::lock_guard lock(s_mutex);
    *pPlayer = s_player;
    return s_isSignedIn;
}

bool hostPlayer_ShowSignIn() {
    if (PlayerScript::Get().IsUsed()) {
        return PlayerScript::Get().Ask();
    }
    if (!s_isUsable) {
        return false;
    }
    if (s_isAsking.exchange(true)) {
        return true;
    }
    dispatch_async(dispatch_get_main_queue(), ^{
        s_askedAt = NSDate.date;
        if (s_panel != nil) {
            ShowPanel();
        } else {
            SetHandler();   // the player has declined before: GameKit may ask again, or it answers with an error
        }
        WatchPanel();
    });
    return true;
}

bool hostPlayer_IsAsking() {
    return s_isAsking;
}

#endif  // TT_PLATFORM_APPLE
