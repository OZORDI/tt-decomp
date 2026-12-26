/**
 * host_achievements.mm — achievements in Game Center
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Adapted from the achievement bridge of LibertyRecomp (os/gamecenter). GameKit is only
 * called here and only on the main thread; what waits for it is in achievement_queue.cpp.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/host_achievements.h"

#include "platform/apple/achievement_queue.hpp"
#include "platform/apple/app_window.hpp"
#include "platform/host_files.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#import <Foundation/Foundation.h>
#import <GameKit/GameKit.h>
#if TT_PLATFORM_MACOS
#import <Security/SecTask.h>
#endif

namespace {

std::atomic<bool> s_isSignedIn{false};

// ── Reports ─────────────────────────────────────────────────────────────────

class GameCenterService final : public AchievementService {
public:
    void Report(const Achievement& achievement) override;
    void RetryAfter(uint32_t seconds) override;
};

AchievementQueue& GetQueue() {
    static GameCenterService& s_service = *new GameCenterService;
    // Not deleted: GameKit can still answer at the end of the program.
    static AchievementQueue& s_queue =
        *new AchievementQueue(std::string(hostFiles_GetSavedDataFolder()) + "/unsent_achievements.txt", s_service);
    return s_queue;
}

void PrintError(const char* pWhat, NSError* error) {
    std::fprintf(stderr, "[host] Game Center: %s: %s %ld\n", pWhat, error.domain.UTF8String,
                 static_cast<long>(error.code));
}

void GameCenterService::Report(const Achievement& achievement) {
    const Achievement* const pAchievement = &achievement;   // of the list, which stays
    dispatch_async(dispatch_get_main_queue(), ^{
        NSString* const identifier = @(achievementList_GetIdentifier(*pAchievement).c_str());
        GKAchievement* const report = [[GKAchievement alloc] initWithIdentifier:identifier];
        report.percentComplete = 100.0;
        report.showsCompletionBanner = YES;
        [GKAchievement reportAchievements:@[report] withCompletionHandler:^(NSError* error) {
            if (error != nil) {
                PrintError(pAchievement->m_pKey, error);
            }
            GetQueue().OnReported(*pAchievement, error == nil);
        }];
    });
}

void GameCenterService::RetryAfter(uint32_t seconds) {
    const dispatch_time_t time = dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(seconds * NSEC_PER_SEC));
    dispatch_after(time, dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
        GetQueue().Retry();
    });
}

// ── What GameKit shows; all of it on the main thread ────────────────────────

AppViewController* s_signIn = nil;          // what the player has to see before he can be signed in

/** False if there is no window yet, or if another screen of the system is open. */
bool Present(AppViewController* controller) {
    AppWindow* const window = appWindow_Get();
    if (window == nil) {
        return false;
    }
#if TT_PLATFORM_MACOS
    GKDialogController* const dialog = GKDialogController.sharedDialogController;
    dialog.parentWindow = window;
    return [dialog presentViewController:(NSViewController<GKViewController>*)controller];
#else
    UIViewController* const root = window.rootViewController;
    if (root == nil || root.presentedViewController != nil) {
        return false;
    }
    [root presentViewController:controller animated:YES completion:nil];
    return true;
#endif
}

/** The answer of GameKit can come before the window. */
void ShowSignIn(int triesLeft) {
    if (s_signIn == nil) {
        return;                             // answered in the meantime
    }
    if (Present(s_signIn) || triesLeft == 0) {
        s_signIn = nil;
        return;
    }
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{
        ShowSignIn(triesLeft - 1);
    });
}

// ── The player ──────────────────────────────────────────────────────────────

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

/** Only tells one player from the next while the program runs; it is neither stored nor printed. */
std::string GetPlayerName() {
    const char* const pId = GKLocalPlayer.local.gamePlayerID.UTF8String;
    return pId != nullptr && *pId != '\0' ? pId : "player";
}

void ReadLocalPlayer() {
    GKLocalPlayer* const local = GKLocalPlayer.local;
    const bool isSignedIn = local.authenticated;
    if (s_isSignedIn.exchange(isSignedIn) != isSignedIn) {
        std::fprintf(stderr, "[host] Game Center: achievements are %s\n", isSignedIn ? "on" : "off");
    }
    if (!isSignedIn) {
        GetQueue().SetPlayer("");
        return;
    }
    // The game names all achievements at each start. What the player has already is not reported again.
    const std::string player = GetPlayerName();
    [GKAchievement loadAchievementsWithCompletionHandler:^(NSArray<GKAchievement*>* achievements, NSError* error) {
        if (error != nil) {
            PrintError("the achievements could not be read", error);
        }
        std::vector<uint32_t> known;
        for (GKAchievement* const achievement in achievements) {
            for (const Achievement& entry : g_achievements) {
                if (achievement.completed && achievementList_GetIdentifier(entry) == achievement.identifier.UTF8String) {
                    known.push_back(entry.m_id);
                }
            }
        }
        dispatch_async(dispatch_get_main_queue(), ^{
            if (GKLocalPlayer.local.authenticated && GetPlayerName() == player) {     // or another answer comes
                GetQueue().SetPlayer(player, known.data(), static_cast<uint32_t>(known.size()));
            }
        });
    }];
}

void OnAnswer(AppViewController* signIn, NSError* error) {
    constexpr int kWindowTries = 60;            // one per second
    s_signIn = signIn;
    if (signIn != nil) {
        ShowSignIn(kWindowTries);
        return;
    }
    if (error != nil) {
        PrintError("the player is not signed in", error);
    }
    ReadLocalPlayer();
}

void Authenticate() {
    [NSNotificationCenter.defaultCenter addObserverForName:GKPlayerAuthenticationDidChangeNotificationName
                                                    object:nil
                                                     queue:NSOperationQueue.mainQueue
                                                usingBlock:^(NSNotification*) {
                                                    ReadLocalPlayer();
                                                }];
    GKLocalPlayer.local.authenticateHandler = ^(AppViewController* signIn, NSError* error) {
        dispatch_async(dispatch_get_main_queue(), ^{
            OnAnswer(signIn, error);
        });
    };
}

}  // namespace

void HostAchievements_Start(void) {
    static std::atomic<bool> s_isStarted{false};
    if (s_isStarted.exchange(true)) {
        return;
    }
    @autoreleasepool {
        if (!IsSignedForGameCenter()) {
            std::fprintf(stderr, "[host] this program is not signed for Game Center: achievements are only stored\n");
            return;
        }
    }
    dispatch_async(dispatch_get_main_queue(), ^{
        Authenticate();
    });
}

void HostAchievements_Unlock(const uint32_t* ids, uint32_t count) {
    @autoreleasepool {
        GetQueue().Add(ids, count);
    }
}

bool HostAchievements_ShowUI(void) {
    if (!s_isSignedIn) {
        return false;
    }
    dispatch_async(dispatch_get_main_queue(), ^{
        // Its button in the corner stays off. The page opens and closes itself; GKGameCenterViewController is deprecated.
        GKAccessPoint* const point = GKAccessPoint.shared;
        point.parentWindow = appWindow_Get();
        [point triggerAccessPointWithState:GKGameCenterViewControllerStateAchievements handler:^{}];
    });
    return true;
}

#endif  // TT_PLATFORM_APPLE
