/**
 * touch_input.mm — the way of a finger from the view of the game to a menu or to the controls for play
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. See touch_input.hpp.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/touch_input.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

#import <GameController/GameController.h>

#include "platform/apple/metal_objects.hpp"
#include "platform/apple/touch_menus.hpp"
#include "platform/host_play.hpp"
#include "platform/host_renderer.hpp"
#include "platform/touch_script.hpp"

namespace {

enum class Way { kMenus, kControls, kPause, kNowhere };

struct Finger {
    Way     m_way;
    CGPoint m_point;
};

constexpr CGFloat        kFingerReach = 22.0;    // points: half of the smallest target that Apple asks for
constexpr CGFloat        kMouseReach = 3.0;
constexpr CFTimeInterval kDeviceCheck = 0.1;     // seconds from one look at the connected devices to the next one
constexpr CFTimeInterval kLongestGap = 0.4;      // so long the controls stay when nobody can play for a moment
constexpr CFTimeInterval kDrillGap = 1.2;        // and from one ball of a drill to the next one

std::mutex& s_mutex = *new std::mutex;    // never destroyed, the game's thread can outlive the static objects
CGSize      s_size = {};
CGFloat     s_scale = 1.0;

std::map<uintptr_t, Finger> s_fingers;    // that are down. The main thread

std::atomic<bool> s_isPlaying{false};     // a person can play
std::atomic<bool> s_isShown{false};       // the controls for play
std::atomic<bool> s_isCheckDue{true};     // a device has come or gone

/** Where the game's screen lies in the view, in points. */
metal::ScreenPlace GetPlace() {
    const std::lock_guard<std::mutex> lock(s_mutex);
    if (s_size.width < 1.0 || s_size.height < 1.0) {
        return {0.0, 0.0, 1.0};
    }
    const metal::ScreenPlace place = metal::GetScreenPlace(s_size.width * s_scale, s_size.height * s_scale);
    return {place.m_left / s_scale, place.m_top / s_scale, place.m_scale / s_scale};
}

/** At once on the main thread, soon from another one. */
void OnMainThread(void (^action)(void)) {
    if (NSThread.isMainThread) {
        action();
    } else {
        dispatch_async(dispatch_get_main_queue(), action);
    }
}

// ── Devices ─────────────────────────────────────────────────────────────────

/** A device of the system comes to the program after its start, so a notification makes the next check come early. */
void WatchDevices() {
    for (NSNotificationName name in @[GCControllerDidConnectNotification, GCControllerDidDisconnectNotification,
                                      GCKeyboardDidConnectNotification, GCKeyboardDidDisconnectNotification]) {
        [NSNotificationCenter.defaultCenter addObserverForName:name object:nil queue:nil usingBlock:^(NSNotification*) {
            s_isCheckDue = true;
        }];
    }
}

/** Any keyboard, or a controller that the game can use (host_input.mm asks for the same). */
bool HasDevice() {
    if (GCKeyboard.coalescedKeyboard != nil) {
        return true;
    }
    for (GCController* controller in GCController.controllers) {
        if (controller.extendedGamepad != nil) {
            return true;
        }
    }
    return false;
}

/** For checks. TT_TOUCH=1: as if nothing were connected. TT_TOUCH=1,5300,5500: only until the picture 5300 and from 5500 on. */
bool IsDeviceImagined() {
    static const std::vector<uint32_t> s_changes = [] {
        std::vector<uint32_t> changes;
        std::istringstream numbers(std::getenv("TT_TOUCH"));
        for (std::string number; std::getline(numbers, number, ',');) {
            changes.push_back(static_cast<uint32_t>(std::strtoul(number.c_str(), nullptr, 10)));
        }
        changes.erase(changes.begin());
        return changes;
    }();
    const uint32_t picture = hostRenderer_GetPictureNumber();
    return std::count_if(s_changes.begin(), s_changes.end(), [picture](uint32_t change) { return picture >= change; }) % 2 != 0;
}

bool IsImagined() {
    static const char* const s_pTouch = std::getenv("TT_TOUCH");
    return s_pTouch != nullptr && s_pTouch[0] == '1';
}

/** The last result, or a new one every 100 ms. Only asked while somebody plays, so at all other times nothing is done. */
bool IsDeviceConnected() {
    static bool s_isConnected = true;
    static CFTimeInterval s_nextCheck = 0.0;
    const CFTimeInterval now = CACurrentMediaTime();
    if (now >= s_nextCheck || s_isCheckDue.exchange(false)) {
        s_nextCheck = now + kDeviceCheck;
        @autoreleasepool {
            s_isConnected = IsImagined() ? IsDeviceImagined() : HasDevice();
        }
    }
    return s_isConnected;
}

// ── Fingers ─────────────────────────────────────────────────────────────────

/** From the view to the game's screen. */
CGPoint ToScreen(CGPoint point) {
    const metal::ScreenPlace place = GetPlace();
    return CGPointMake((point.x - place.m_left) / place.m_scale, (point.y - place.m_top) / place.m_scale);
}

double GetReach(touch::Source source) {
    return (source == touch::Source::kMouse ? kMouseReach : kFingerReach) / GetPlace().m_scale;
}

Way FindWay(const touch::Contact& contact, touch::Source source) {
    if (source == touch::Source::kFinger && touch::menus::IsOnScore(ToScreen(contact.m_point), GetReach(source))) {
        return Way::kPause;
    }
    if (source == touch::Source::kFinger && s_isShown) {
        return Way::kControls;
    }
    return s_isPlaying ? Way::kNowhere : Way::kMenus;
}

void PassToMenus(const touch::Contact& contact, touch::Source source) {
    touch::Contact onScreen = contact;
    onScreen.m_point = ToScreen(contact.m_point);
    touch::menus::Pass(onScreen, GetReach(source), source == touch::Source::kMouse);
}

/** The main thread. A thumb that has waited for the next serve does not have to be lifted first. */
void ShowControls(bool isShown) {
    if (s_isShown.exchange(isShown) == isShown) {
        return;
    }
    touch::controls::Show(isShown);
    if (isShown) {
        for (const auto& [number, finger] : s_fingers) {
            if (finger.m_way == Way::kControls) {
                touch::controls::Pass({number, touch::Phase::kBegan, finger.m_point});
            }
        }
    }
}

/** The game's thread. */
void UpdateControls() {
    static bool s_isWanted = false;
    static CFTimeInterval s_lastPlay = -kDrillGap;
    const hostPlay_State play = hostPlay_Get(0);
    s_isPlaying = play.m_isRunning;
    if (play.m_isRunning) {
        s_lastPlay = CACurrentMediaTime();
        touch::controls::ShowFocus(play.m_focusMeter, play.m_isOnFire);
    } else if (!s_isWanted) {
        return;
    }
    const CFTimeInterval longest = play.m_isDrill ? kDrillGap : kLongestGap;
    const bool isPlay = play.m_isRunning || (!play.m_isCut && CACurrentMediaTime() - s_lastPlay < longest);
    const bool isWanted = isPlay && !IsDeviceConnected();
    if (s_isWanted != isWanted) {
        s_isWanted = isWanted;
        if (!isWanted) {
            touch::controls::LetGo();
        }
        OnMainThread(^{ ShowControls(isWanted); });
    }
}

/** The points of TT_TAPS are those of the game's screen. */
void PlayScript() {
    for (const touchScript_Contact& scripted : touchScript_GetContacts(hostRenderer_GetPictureNumber())) {
        OnMainThread(^{
            const metal::ScreenPlace place = GetPlace();
            const touch::Contact contact = {
                scripted.m_finger,
                scripted.m_isDown ? (scripted.m_isFirst ? touch::Phase::kBegan : touch::Phase::kMoved) : touch::Phase::kEnded,
                CGPointMake(place.m_left + scripted.m_x * place.m_scale, place.m_top + scripted.m_y * place.m_scale)};
            touch::Pass(contact, touch::Source::kFinger);
        });
    }
}

}  // namespace

namespace touch {

void Attach(CALayer* layer) {
    [layer addSublayer:controls::Create()];
    WatchDevices();
}

void LayOut(CGSize size, const Margins& margins, CGFloat scale) {
    {
        const std::lock_guard<std::mutex> lock(s_mutex);
        s_size = size;
        s_scale = scale;
    }
    controls::LayOut(size, margins, scale);
}

void Pass(const Contact& contact, Source source) {
    if (contact.m_phase == Phase::kBegan) {
        s_fingers[contact.m_finger] = {FindWay(contact, source), contact.m_point};
    }
    const auto found = s_fingers.find(contact.m_finger);
    if (found == s_fingers.end()) {
        return;
    }
    found->second.m_point = contact.m_point;
    const Way way = found->second.m_way;
    if (contact.m_phase == Phase::kEnded || contact.m_phase == Phase::kCancelled) {
        s_fingers.erase(found);
    }
    if (way == Way::kMenus) {
        PassToMenus(contact, source);
    } else if (way == Way::kControls) {
        controls::Pass(contact);
    } else if (way == Way::kPause && contact.m_phase == Phase::kEnded &&
               menus::IsOnScore(ToScreen(contact.m_point), GetReach(source))) {
        menus::OpenPause();
    }
}

void Hover(CGPoint point) {
    constexpr CGFloat kShortest = 2.0;    // points
    static CGPoint s_last = CGPointMake(NAN, NAN);
    const CGFloat distance = std::hypot(point.x - s_last.x, point.y - s_last.y);
    if (distance < kShortest) {
        return;
    }
    const bool isFirst = std::isnan(distance);
    s_last = point;
    if (!isFirst && !s_isPlaying) {
        menus::Hover(ToScreen(point));
    }
}

void Scroll(CGPoint point, CGFloat distance) {
    constexpr CFTimeInterval kNewTurn = 0.3;
    static CGFloat s_rest = 0.0;
    static CFTimeInterval s_last = 0.0;
    const CFTimeInterval now = CACurrentMediaTime();
    if (now - s_last > kNewTurn || s_rest * distance < 0.0) {
        s_rest = 0.0;
    }
    s_last = now;
    s_rest += distance;
    const int lines = static_cast<int>(s_rest / kWheelLine);
    s_rest -= lines * kWheelLine;
    if (lines != 0 && !s_isPlaying) {
        menus::Step(ToScreen(point), lines);
    }
}

void GoBack() {
    if (!s_isPlaying) {
        menus::GoBack();
    }
}

void Update() {
    PlayScript();
    UpdateControls();
}

void AddButtons(uint32_t user, XINPUT_GAMEPAD& pad) {
    menus::AddPresses(user, pad);
    if (user == 0) {
        controls::Read(pad);
    }
}

}  // namespace touch

#endif  // TT_PLATFORM_APPLE
