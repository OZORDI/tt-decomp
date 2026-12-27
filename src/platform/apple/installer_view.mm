/**
 * installer_view.mm — the pages of the installer
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The work is done by another thread, which reports to the main one.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/installer_view.hpp"

#include "installer/asset_converter.hpp"
#include "installer/mods.hpp"
#include "platform/apple/install_setup.hpp"
#include "platform/apple/installer_art.hpp"
#include "platform/apple/installer_sounds.hpp"
#include "platform/button_script.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>

#import <GameController/GameController.h>
#if TT_PLATFORM_IOS
#import <UIKit/UIKit.h>
#endif

using installer::InstallState;

namespace {

enum class Page { kTitle, kMenu, kDialog, kProgress };

/** What the working thread does, and what it has to say. */
struct Work {
    std::atomic<bool> m_isStopped{false};
    std::mutex m_lock;
    installer::InstallProgress m_progress{installer::InstallStep::kArchives, 0.0, 0, 0};
};

const char* const kTips[] = {
    "Hold a spin button longer to put more spin on the ball.",
    "Topspin dips fast. Backspin floats and stays low.",
    "Aim early: the longer you hold the stick, the closer to the edge the ball lands.",
    "A fully charged serve is hard to return, but easy to miss.",
    "Sidespin bends the ball away from the player on the other side.",
    "The color of the trail behind the ball shows its spin.",
    "Put changed RPF files into the folder Mods. The game reads them at its next start.",
};

std::string GetDeviceName() {
#if TT_PLATFORM_IOS
    return UIDevice.currentDevice.userInterfaceIdiom == UIUserInterfaceIdiomPad ? "iPad" : "iPhone";
#else
    return "Mac";
#endif
}

std::string GetStepText(installer::InstallStep step) {
    switch (step) {
    case installer::InstallStep::kArchives: return "Converting players, tables and arenas";
    case installer::InstallStep::kSounds:   return "Copying the sounds";
    case installer::InstallStep::kMovies:   return "Converting the movies";
    case installer::InstallStep::kShaders:  return "Compiling the shaders for this " + GetDeviceName();
    case installer::InstallStep::kFinish:   return "Checking everything";
    case installer::InstallStep::kMods:     return "Reading the files in the folder Mods";
    }
    return "";
}

std::string FormatSize(uint64_t bytes) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.1f GB", static_cast<double>(bytes) / 1e9);
    return text;
}

double GetTime() {
    return CACurrentMediaTime();
}

using art::Button;

}  // namespace

@implementation InstallerScreen {
    __weak id<InstallerHost> _host;
    installer::InstallPlace _place;
    std::shared_ptr<Work> _work;                        // null while nothing is done
    std::function<void()> _again;                       // starts what was stopped
    BOOL _isPausing, _isSuspended, _hasFingers;

    NSURL* _source;
    BOOL _hasAccess;
    std::string _sourcePath;                            // the disc image, or the folder with default.xex

    CGRect _visible;                                    // in points of the pictures
    CGAffineTransform _toView;
    CGFloat _scale;                                     // pixels for a point of the pictures
    CALayer *_page, *_court, *_menuLayer, *_badge, *_start, *_dialogLayer, *_table, *_bats[2], *_ball, *_bar, *_note, *_ring, *_ringText;

    Page _current;
    double _pageTime, _lastTime, _shownPart;
    art::Menu _menu;
    std::vector<std::function<void()>> _menuActions;
    art::Dialog _dialog;
    std::vector<std::function<void()>> _dialogActions;
    int _shownPercent, _shownTip;
    std::string _shownStep;
    uint32_t _heldButtons, _picture;
}

// ── Making the pages ────────────────────────────────────────────────────────

- (instancetype)initWithHost:(id<InstallerHost>)host place:(const installer::InstallPlace&)place {
    self = [super init];
    _host = host;
    _place = place;
    _heldButtons = ~0u;                                 // a button that is held since before does nothing
    _layer = [CALayer layer];
    _layer.geometryFlipped = TT_PLATFORM_MACOS;
    _layer.backgroundColor = art::Grey(0.0);
    _page = [CALayer layer];
    [_layer addSublayer:_page];
    CALayer* __strong* const layers[] = {&_court, &_menuLayer, &_badge, &_start, &_dialogLayer, &_table, &_bats[0], &_bats[1],
                                         &_ball, &_bar, &_note, &_ring, &_ringText};
    for (CALayer* __strong* const pLayer : layers) {
        *pLayer = [CALayer layer];
        (*pLayer).hidden = YES;
        [_page addSublayer:*pLayer];
    }
    _hasFingers = TT_PLATFORM_IOS;
    art::SetFingerSize(_hasFingers);
    [self readBookmark];
    switch (installSetup_GetState(place)) {
    case InstallState::kReady:
        [self loadMods];
        break;
    case InstallState::kNeedsShaders:
        [self makeShaders];
        break;
    case InstallState::kOutdated:
        [self showDialog:"UPDATE" text:"This version of the game needs its files converted again, so it needs the disc image once more. "
                                       "Your saved games stay."
                 actions:{{Button::kAccept, "Continue"}} calls:{[self] { [self showMenu]; }}];
        break;
    default:
        [self showPage:Page::kTitle];
        break;
    }
    return self;
}

- (void)showPage:(Page)page {
    _current = page;
    _pageTime = GetTime();
    _shownPercent = _shownTip = -1;
    _shownStep.clear();
    [self draw];
}

- (void)showMenu {
    __unsafe_unretained InstallerScreen* const screen = self;       // it owns the calls
    _menu = {"INSTALL", {}, 0};
    _menuActions.clear();
    const auto add = [screen](const char* text, std::function<void()> call) {
        screen->_menu.m_rows.emplace_back(text);
        screen->_menuActions.push_back(std::move(call));
    };
    if (_source != nil) {
        add("CONTINUE", [screen] { [screen checkSource]; });
    }
    add("SELECT DISC IMAGE", [screen] { [screen->_host installerWantsFile:NO]; });
    add("SELECT GAME FOLDER", [screen] { [screen->_host installerWantsFile:YES]; });
    add("WHAT DO I NEED?", [screen] { [screen showHelp]; });
#if TT_PLATFORM_MACOS
    add("QUIT", [screen] { [screen->_host installerWantsToQuit]; });
#endif
    [self showPage:Page::kMenu];
}

- (void)showDialog:(const std::string&)title text:(const std::string&)text actions:(const std::vector<art::Action>&)actions
             calls:(const std::vector<std::function<void()>>&)calls {
    _dialog = {title, text, actions, 0.0, -1};
    _dialogActions = calls;
    [self showPage:Page::kDialog];
}

- (void)showHelp {
    [self showDialog:"WHAT DO I NEED?"
                text:"Your own copy of the Xbox 360 game: either a disc image, which ends with .iso, or a folder with all files of the "
                     "disc. The folder has the file default.xex in it.\n\nThe game is then converted for this " + GetDeviceName() + ". That takes "
                     "a few minutes and " + FormatSize(installer::kInstalledSize) + " of space. The disc image itself is not changed."
             actions:{{Button::kBack, "Back"}} calls:{[self] { [self showMenu]; }}];
}

/** Without a call the answer goes back to the menu. */
- (void)showProblem:(const std::string&)title text:(const std::string&)text {
    sounds::Play(sounds::Sound::kRefuse);
    [self showDialog:title text:text actions:{{Button::kAccept, "Continue"}} calls:{[self] { [self showMenu]; }}];
}

// ── The disc ────────────────────────────────────────────────────────────────

- (NSURL*)bookmarkFile {
    return [NSURL fileURLWithPath:@((_place.m_root + "/disc.bookmark").c_str())];
}

/** Where the disc image was, if an installation was not finished or a new version needs it again. */
- (void)readBookmark {
    NSData* const data = [NSData dataWithContentsOfURL:[self bookmarkFile]];
    BOOL isOld = NO;
    NSURL* const url = data != nil ? [NSURL URLByResolvingBookmarkData:data
                                                               options:NSURLBookmarkResolutionWithoutUI | NSURLBookmarkResolutionWithoutMounting
                                                         relativeToURL:nil bookmarkDataIsStale:&isOld error:nil] : nil;
    if (url != nil) {
        [self keepSource:url];
        if (![url checkResourceIsReachableAndReturnError:nil]) {
            [self keepSource:nil];
        }
    }
}

- (void)keepSource:(NSURL*)url {
    if (_hasAccess) {
        [_source stopAccessingSecurityScopedResource];
    }
    _source = url;
    _hasAccess = [url startAccessingSecurityScopedResource];
}

- (void)useFile:(NSURL*)url {
    if (_work != nullptr || (_current == Page::kDialog && _dialogActions.empty())) {
        return;
    }
    [self keepSource:url];
    [self checkSource];
}

- (void)checkSource {
    [self showDialog:"DISC" text:"Looking at " + std::string(_source.lastPathComponent.UTF8String ?: "") + " ..." actions:{} calls:{}];
    NSURL* const url = _source;
    const installer::InstallPlace place = _place;
    __weak InstallerScreen* const weakSelf = self;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        // If the file is only in iCloud, this brings it here first.
        NSError* error = nil;
        [[[NSFileCoordinator alloc] initWithFilePresenter:nil] coordinateReadingItemAtURL:url options:NSFileCoordinatorReadingWithoutChanges
                                                                                    error:&error byAccessor:^(NSURL*) {}];
        auto source = std::make_shared<installer::GameSource>();
        installer::GameCheck check{installer::CheckResult::kNoGame, ""};
        try {
            *source = installer::GameSource::Open(url.fileSystemRepresentation);
            check = installer::CheckGame(*source);
        } catch (const std::exception& e) {
            check.m_result = installer::CheckResult::kIncomplete;
            check.m_detail = e.what();
        }
        const uint64_t have = installer::GetInstalledSize(place), free = installSetup_GetFreeSpace(place);
        dispatch_async(dispatch_get_main_queue(), ^{
            [weakSelf useSource:source check:check installed:have free:free];
        });
    });
}

- (void)useSource:(std::shared_ptr<installer::GameSource>)source check:(const installer::GameCheck&)check installed:(uint64_t)have
             free:(uint64_t)free {
    if (!check.m_detail.empty()) {
        std::fprintf(stderr, "[installer] %s: %s\n", _source.fileSystemRepresentation, check.m_detail.c_str());
    }
    const std::string name = _source.lastPathComponent.UTF8String ?: "";
    if (check.m_result != installer::CheckResult::kRight) {
        [self keepSource:nil];
    }
    switch (check.m_result) {
    case installer::CheckResult::kRight:
        break;
    case installer::CheckResult::kNoGame:
        [self showProblem:"NOT A DISC" text:name + " is neither a disc image of the Xbox 360 nor a folder with the files of a disc. "
                                                   "A folder must have the file default.xex in it."];
        return;
    case installer::CheckResult::kOtherGame:
        [self showProblem:"WRONG DISC" text:name + " is another game. Choose the disc image of the Xbox 360 game Table Tennis."];
        return;
    case installer::CheckResult::kOtherVersion:
        [self showProblem:"OTHER VERSION" text:name + " is Table Tennis, but its program is changed or from another edition. This game was made "
                                                      "from the edition for the USA and Europe and needs its files."];
        return;
    case installer::CheckResult::kIncomplete:
        [self showProblem:"DAMAGED DISC" text:name + " is Table Tennis, but it is damaged or not complete:\n" + check.m_detail + "."];
        return;
    }
    constexpr uint64_t kReserve = 400'000'000;
    const uint64_t need = kReserve + (installer::kInstalledSize > have ? installer::kInstalledSize - have : 0);
    if (free < need) {
        [self showProblem:"NOT ENOUGH SPACE" text:"The game needs " + FormatSize(need) + ", and this " + GetDeviceName() + " has only "
                                                      + FormatSize(free) + " left. Make some room and try again."];
        return;
    }
    _sourcePath = source->Path();
    NSData* const bookmark = [_source bookmarkDataWithOptions:0 includingResourceValuesForKeys:nil relativeToURL:nil error:nil];
    try {
        installSetup_PrepareFolders(_place);
    } catch (const std::exception& e) {
        [self showProblem:"NO FOLDER" text:e.what()];
        return;
    }
    [bookmark writeToURL:[self bookmarkFile] atomically:YES];
    __weak InstallerScreen* const weakSelf = self;
    const installer::InstallPlace place = _place;
    [self work:"INSTALLING" call:[source, place](const installer::InstallTools& tools, const installer::InstallOptions& options) {
        installer::Install(*source, place, tools, options);
        installer::MakeModsFolder(place);
    } done:[weakSelf] { [weakSelf showReady]; }];
}

// ── The work ────────────────────────────────────────────────────────────────

- (void)work:(const std::string&)title call:(std::function<void(const installer::InstallTools&, const installer::InstallOptions&)>)call
        done:(std::function<void()>)done {
    __weak InstallerScreen* const weakSelf = self;
    _again = [weakSelf, title, call, done] { [weakSelf work:title call:call done:done]; };
    _work = std::make_shared<Work>();
    _isPausing = NO;
    _shownPart = 0.0;
    _dialog = {title, " ", {}, 190.0, -1};
    _dialogActions.clear();
    if (title == "INSTALLING") {
        _dialog.m_actions = {{Button::kBack, "Pause"}};
        _dialogActions = {[weakSelf] { [weakSelf pause]; }};
    }
    [self showPage:Page::kProgress];
    const std::shared_ptr<Work> work = _work;
    std::thread([work, call, done, weakSelf] {
        pthread_set_qos_class_self_np(QOS_CLASS_USER_INITIATED, 0);
        const installer::InstallTools tools = installSetup_GetTools();
        installer::InstallOptions options;
        options.m_pStop = &work->m_isStopped;
        options.m_progress = [work](const installer::InstallProgress& progress) {
            const std::lock_guard<std::mutex> guard(work->m_lock);
            work->m_progress = progress;
        };
        BOOL isStopped = NO;
        std::string problem;
        @autoreleasepool {
            try {
                call(tools, options);
            } catch (const installer::Stopped&) {
                isStopped = YES;
            } catch (const std::exception& e) {
                problem = *e.what() != '\0' ? e.what() : "The reason is not known";
            }
        }
        dispatch_async(dispatch_get_main_queue(), ^{
            [weakSelf finishWork:isStopped problem:problem done:done];
        });
    }).detach();
}

- (void)finishWork:(BOOL)isStopped problem:(const std::string&)problem done:(const std::function<void()>&)done {
    _work.reset();
    if (isStopped || (!problem.empty() && _isSuspended)) {
        if (_isSuspended) {
            return;                                     // resume goes on
        }
        if (!_isPausing) {
            _again();                                   // the app has come back before the work had stopped
            return;
        }
        __weak InstallerScreen* const weakSelf = self;
        [self showDialog:"PAUSED" text:"What is finished stays. The installation goes on where it was, also after you have closed the game."
                 actions:{{Button::kAccept, "Continue"}, {Button::kBack, "Back to the menu"}}
                   calls:{[weakSelf] { [weakSelf startAgain]; }, [weakSelf] { [weakSelf showMenu]; }}];
        return;
    }
    if (!problem.empty()) {
        std::fprintf(stderr, "[installer] %s\n", problem.c_str());
        sounds::Play(sounds::Sound::kRefuse);
        __weak InstallerScreen* const weakSelf = self;
        [self showDialog:"IT DID NOT WORK" text:problem + ".\n\nWhat is finished stays, and the next try goes on from there."
                 actions:{{Button::kAccept, "Try again"}, {Button::kBack, "Back to the menu"}}
                   calls:{[weakSelf] { [weakSelf startAgain]; }, [weakSelf] { [weakSelf showMenu]; }}];
        return;
    }
    const std::function<void()> next = done;
    next();
}

- (void)startAgain {
    const std::function<void()> again = _again;         // it replaces itself
    again();
}

- (void)pause {
    if (_work != nullptr && !_isPausing) {
        _isPausing = YES;
        _work->m_isStopped = true;
        _dialog.m_actions = {};
        _dialogActions.clear();
        _shownStep.clear();                             // writes the text again
    }
}

- (void)suspend {
    _isSuspended = YES;
    if (_work != nullptr) {
        _work->m_isStopped = true;
    }
}

- (void)resume {
    if (!_isSuspended) {
        return;
    }
    _isSuspended = NO;
    if (_current == Page::kProgress && _work == nullptr) {
        [self startAgain];
    }
}

- (void)makeShaders {
    const installer::InstallPlace place = _place;
    __weak InstallerScreen* const weakSelf = self;
    [self work:"NEW SHADERS" call:[place](const installer::InstallTools& tools, const installer::InstallOptions& options) {
        installer::InstallShaders(place, tools, options);
    } done:[weakSelf] { [weakSelf loadMods]; }];
}

/** The last step before the game. */
- (void)loadMods {
    if (!installer::NeedModsUpdate(_place)) {
        [_host installerIsDone];
        return;
    }
    const installer::InstallPlace place = _place;
    const auto report = std::make_shared<installer::ModsReport>();
    __weak InstallerScreen* const weakSelf = self;
    [self work:"MODS" call:[place, report](const installer::InstallTools& tools, const installer::InstallOptions& options) {
        *report = installer::UpdateMods(place, tools, options);
    } done:[weakSelf, report] { [weakSelf showMods:*report]; }];
}

- (void)showMods:(const installer::ModsReport&)report {
    if (report.m_problems.empty()) {
        [_host installerIsDone];
        return;
    }
    std::string text = std::to_string(report.m_used) + " changed files are used. These are not:\n";
    for (size_t i = 0; i < std::min<size_t>(report.m_problems.size(), 3); ++i) {
        const std::string& problem = report.m_problems[i];
        text += "\n" + (problem.size() > 150 ? problem.substr(0, 147) + "..." : problem);
    }
    text += "\n\nThe file problems.txt in the folder Mods has the whole list.";
    __weak InstallerScreen* const weakSelf = self;
    [self showDialog:"MODS" text:text actions:{{Button::kAccept, "Play"}} calls:{[weakSelf] { [weakSelf play]; }}];
}

- (void)play {
    [_host installerIsDone];
}

/** The installation is finished. The disc image is only deleted if the player says so, twice. */
- (void)showReady {
    sounds::Play(sounds::Sound::kDone);
    __weak InstallerScreen* const weakSelf = self;
    const std::function<void()> play = [weakSelf] { [weakSelf loadMods]; };
    // A folder that was chosen above the one of the game can have other things in it.
    NSURL* const found = [NSURL fileURLWithPath:@(_sourcePath.c_str())].URLByResolvingSymlinksInPath;
    if (![found.path isEqualToString:_source.URLByResolvingSymlinksInPath.path]) {
        [self showDialog:"READY" text:"The game is installed." actions:{{Button::kAccept, "Play"}} calls:{play}];
        return;
    }
    [self showDialog:"READY" text:"The game is installed and does not need the disc image any more. A later version may ask for it again."
             actions:{{Button::kAccept, "Play"}, {Button::kOther, "Delete the disc image"}}
               calls:{play, [weakSelf] { [weakSelf askToDelete]; }}];
}

- (void)askToDelete {
    const std::string name = _source.lastPathComponent.UTF8String ?: "";
    __weak InstallerScreen* const weakSelf = self;
#if TT_PLATFORM_MACOS
    const std::string text = name + " goes to the Trash.";
#else
    const std::string text = name + " is deleted from this " + GetDeviceName() + ". This cannot be undone.";
#endif
    [self showDialog:"DELETE" text:text actions:{{Button::kAccept, "Keep it and play"}, {Button::kOther, "Delete it and play"}}
               calls:{[weakSelf] { [weakSelf loadMods]; }, [weakSelf] { [weakSelf deleteSource]; }}];
}

- (void)deleteSource {
    NSError* error = nil;
#if TT_PLATFORM_MACOS
    const BOOL isGone = [NSFileManager.defaultManager trashItemAtURL:_source resultingItemURL:nil error:&error];
#else
    __block BOOL isGone = NO;
    __block NSError* reason = nil;
    [[[NSFileCoordinator alloc] initWithFilePresenter:nil] coordinateWritingItemAtURL:_source options:NSFileCoordinatorWritingForDeleting
                                                                                error:&error byAccessor:^(NSURL* url) {
        NSError* problem = nil;
        isGone = [NSFileManager.defaultManager removeItemAtURL:url error:&problem];
        reason = problem;
    }];
    error = error ?: reason;
#endif
    if (isGone) {
        [self keepSource:nil];
        [NSFileManager.defaultManager removeItemAtURL:[self bookmarkFile] error:nil];
        [self loadMods];
        return;
    }
    __weak InstallerScreen* const weakSelf = self;
    [self showDialog:"DELETE" text:std::string("It is still there: ") + (error.localizedDescription.UTF8String ?: "it cannot be deleted")
             actions:{{Button::kAccept, "Play"}} calls:{[weakSelf] { [weakSelf loadMods]; }}];
}

// ── What the player does ────────────────────────────────────────────────────

- (void)press:(InstallerKey)key {
    switch (_current) {
    case Page::kTitle:
        if (key == InstallerKey::kAccept) {
            sounds::Play(sounds::Sound::kAccept);
            [self showMenu];
        }
        break;
    case Page::kMenu: {
        const int count = static_cast<int>(_menu.m_rows.size());
        const int selected = std::clamp(_menu.m_selected, 0, count - 1);
        if (key == InstallerKey::kUp || key == InstallerKey::kDown) {
            _menu.m_selected = (selected + (key == InstallerKey::kDown ? 1 : count - 1)) % count;
            sounds::Play(sounds::Sound::kMove);
            [self drawMenu];
        } else if (key == InstallerKey::kAccept) {
            sounds::Play(sounds::Sound::kAccept);
            const std::function<void()> call = _menuActions[static_cast<size_t>(selected)];     // it may replace the list
            call();
        } else if (key == InstallerKey::kBack) {
            sounds::Play(sounds::Sound::kBack);
            [self showPage:Page::kTitle];
        }
        break;
    }
    case Page::kDialog:
    case Page::kProgress:
        for (size_t i = 0; i < _dialogActions.size(); ++i) {
            const Button button = _dialog.m_actions[i].m_button;
            if ((key == InstallerKey::kAccept && button == Button::kAccept) || (key == InstallerKey::kBack && button == Button::kBack)
                || (key == InstallerKey::kOther && button == Button::kOther)) {
                [self answer:i];
                break;
            }
        }
        break;
    }
}

- (void)answer:(size_t)number {
    sounds::Play(_dialog.m_actions[number].m_button == Button::kBack ? sounds::Sound::kBack : sounds::Sound::kAccept);
    const std::function<void()> call = _dialogActions[number];
    call();
}

- (int)findActionAt:(CGPoint)point {
    const art::DialogLayout layout = art::LayOutDialog(_dialog);
    for (size_t i = 0; i < layout.m_actions.size() && i < _dialogActions.size(); ++i) {
        if (CGRectContainsPoint(layout.m_actions[i], point)) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

- (void)movePointerTo:(CGPoint)point {
    const CGPoint place = CGPointApplyAffineTransform(point, CGAffineTransformInvert(_toView));
    if (_current == Page::kMenu) {
        const int row = art::FindMenuRow(_menu, place);
        if (row >= 0 && row < static_cast<int>(_menu.m_rows.size()) && row != _menu.m_selected) {
            _menu.m_selected = row;
            sounds::Play(sounds::Sound::kMove);
            [self drawMenu];
        }
    } else if (_current == Page::kDialog || _current == Page::kProgress) {
        const int action = [self findActionAt:place];
        if (action != _dialog.m_selected) {
            _dialog.m_selected = action;
            [self drawDialog];
        }
    }
}

- (void)tapAt:(CGPoint)point {
    const CGPoint place = CGPointApplyAffineTransform(point, CGAffineTransformInvert(_toView));
    if (_current == Page::kTitle) {
        [self press:InstallerKey::kAccept];
    } else if (_current == Page::kMenu) {
        const int row = art::FindMenuRow(_menu, place);
        if (row >= 0) {
            if (row < static_cast<int>(_menu.m_rows.size())) {
                _menu.m_selected = row;
                [self drawMenu];
            }
            [self press:InstallerKey::kAccept];
        }
    } else if (const int action = [self findActionAt:place]; action >= 0) {
        [self answer:static_cast<size_t>(action)];
    }
}

- (void)useFingers:(BOOL)areUsed {
    if (areUsed != _hasFingers) {
        _hasFingers = areUsed;
        art::SetFingerSize(areUsed);
        [self draw];
    }
}

- (void)readControllers {
    uint32_t held = 0;
    XINPUT_GAMEPAD scripted{};
    if (buttonScript_Read(_picture++, scripted)) {
        const auto add = [&held, &scripted](uint32_t button, InstallerKey key) {
            held |= (scripted.wButtons & button) != 0 ? 1u << static_cast<int>(key) : 0u;
        };
        add(XINPUT_GAMEPAD_DPAD_UP, InstallerKey::kUp);
        add(XINPUT_GAMEPAD_DPAD_DOWN, InstallerKey::kDown);
        add(XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_START, InstallerKey::kAccept);
        add(XINPUT_GAMEPAD_B, InstallerKey::kBack);
        add(XINPUT_GAMEPAD_X, InstallerKey::kOther);
    }
    for (GCController* controller in buttonScript_IsUsed() ? @[] : GCController.controllers) {
        GCExtendedGamepad* const pad = controller.extendedGamepad;
        if (pad == nil) {
            continue;
        }
        const float stick = pad.leftThumbstick.yAxis.value;
        held |= pad.dpad.up.isPressed || stick > 0.6f ? 1u << static_cast<int>(InstallerKey::kUp) : 0u;
        held |= pad.dpad.down.isPressed || stick < -0.6f ? 1u << static_cast<int>(InstallerKey::kDown) : 0u;
        held |= pad.buttonA.isPressed || pad.buttonMenu.isPressed ? 1u << static_cast<int>(InstallerKey::kAccept) : 0u;
        held |= pad.buttonB.isPressed ? 1u << static_cast<int>(InstallerKey::kBack) : 0u;
        held |= pad.buttonX.isPressed ? 1u << static_cast<int>(InstallerKey::kOther) : 0u;
    }
    const uint32_t pressed = held & ~_heldButtons;
    _heldButtons = held;
    for (int key = 0; key <= static_cast<int>(InstallerKey::kOther); ++key) {
        if ((pressed >> key & 1u) != 0) {
            [self press:static_cast<InstallerKey>(key)];
        }
    }
}

// ── Drawing ─────────────────────────────────────────────────────────────────

- (void)layOutInSize:(CGSize)size safeArea:(CGRect)safe scale:(CGFloat)scale {
    const CGFloat fit = std::min(CGRectGetWidth(safe) / art::kWidth, CGRectGetHeight(safe) / art::kHeight);
    if (fit <= 0.0) {
        return;
    }
    _toView = CGAffineTransformMake(fit, 0.0, 0.0, fit, CGRectGetMidX(safe) - fit * art::kWidth / 2.0, CGRectGetMidY(safe) - fit * art::kHeight / 2.0);
    _visible = CGRectApplyAffineTransform(CGRectMake(0.0, 0.0, size.width, size.height), CGAffineTransformInvert(_toView));
    _scale = fit * scale;
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    _layer.frame = CGRectMake(0.0, 0.0, size.width, size.height);
    _page.frame = _layer.bounds;
    [CATransaction commit];
    _court.contents = nil;
    [self draw];
}

- (void)place:(CALayer*)layer frame:(CGRect)frame {
    layer.frame = CGRectApplyAffineTransform(frame, _toView);
}

- (void)show:(CALayer*)layer frame:(CGRect)frame isOpaque:(BOOL)isOpaque draw:(void (^)(CGContextRef context))draw {
    if (_scale <= 0.0) {
        return;
    }
    const CGImageRef picture = art::MakePicture(frame, _scale, isOpaque, draw);
    layer.contents = (__bridge_transfer id)picture;
    [self place:layer frame:frame];
    layer.hidden = NO;
}

- (void)draw {
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    for (CALayer* layer in _page.sublayers) {
        layer.hidden = YES;
    }
    const CGPoint middle = CGPointMake(art::kWidth / 2.0, 292.0);
    switch (_current) {
    case Page::kTitle:
        [self show:_badge frame:CGRectMake(middle.x - 190.0, middle.y - 190.0, 380.0, 380.0) isOpaque:NO
              draw:^(CGContextRef context) { art::DrawBadge(context, middle, 165.0); }];
        [self show:_start frame:CGRectMake(middle.x - 200.0, 480.0, 400.0, 70.0) isOpaque:NO draw:^(CGContextRef context) {
            art::DrawHeading(context, TT_PLATFORM_IOS ? "TAP TO START" : "PRESS START", CGPointMake(art::kWidth / 2.0, 530.0), 44.0, 0.5, art::Grey(0.8));
        }];
        break;
    case Page::kMenu:
        if (_court.contents == nil) {
            const CGRect visible = _visible;
            [self show:_court frame:visible isOpaque:YES draw:^(CGContextRef context) { art::DrawCourt(context, visible); }];
        }
        _court.hidden = NO;
        [self drawMenu];
        break;
    case Page::kDialog:
        [self drawDialog];
        break;
    case Page::kProgress:
        [self drawDialog];
        [self drawProgressParts];
        break;
    }
    [CATransaction commit];
}

- (void)drawMenu {
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    const art::Menu menu = _menu;
    [self show:_menuLayer frame:art::GetMenuFrame(menu) isOpaque:NO draw:^(CGContextRef context) { art::DrawMenu(context, menu); }];
    [CATransaction commit];
}

- (void)drawDialog {
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    const art::Dialog dialog = _dialog;
    [self show:_dialogLayer frame:art::LayOutDialog(dialog).m_frame isOpaque:NO draw:^(CGContextRef context) { art::DrawDialog(context, dialog); }];
    [CATransaction commit];
}

- (void)drawProgressParts {
    const CGRect middle = art::LayOutDialog(_dialog).m_middle;
    const CGPoint corner = middle.origin;
    [self show:_table frame:CGRectMake(corner.x, corner.y, art::kRallySize.width, art::kRallySize.height) isOpaque:NO draw:^(CGContextRef context) {
        CGContextTranslateCTM(context, corner.x, corner.y);
        art::DrawRallyTable(context);
    }];
    for (int i = 0; i < 2; ++i) {
        [self show:_bats[i] frame:CGRectMake(0.0, 0.0, art::kBatSize.width, art::kBatSize.height) isOpaque:NO
              draw:^(CGContextRef context) { art::DrawRallyBat(context, i == 1); }];
    }
    [self show:_ball frame:CGRectMake(0.0, 0.0, 12.0, 12.0) isOpaque:NO draw:^(CGContextRef context) {
        CGContextSetFillColorWithColor(context, art::Grey(1.0));
        CGContextFillEllipseInRect(context, CGRectMake(1.0, 1.0, 10.0, 10.0));
    }];
    [self show:_ring frame:CGRectMake(96.0, 590.0, 72.0, 72.0) isOpaque:NO draw:^(CGContextRef context) {
        CGContextTranslateCTM(context, 96.0, 590.0);
        art::DrawRing(context, 72.0);
    }];
}

- (void)update {
    const double now = GetTime(), passed = std::min(now - _lastTime, 0.1);
    _lastTime = now;
    if (!_isSuspended) {
        [self readControllers];
    }
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    const double age = now - _pageTime;
    _page.opacity = static_cast<float>(std::clamp(age / 0.2, 0.0, 1.0));
    if (_current == Page::kTitle) {
        _start.opacity = static_cast<float>(0.62 + 0.38 * std::cos(age * 3.4));
    } else if (_current == Page::kProgress) {
        [self updateProgress:passed];
    }
    [CATransaction commit];
}

- (void)updateProgress:(double)passed {
    installer::InstallProgress progress{installer::InstallStep::kArchives, 0.0, 0, 0};
    if (_work != nullptr) {
        const std::lock_guard<std::mutex> guard(_work->m_lock);
        progress = _work->m_progress;
    }
    const std::string step = _isPausing ? "Pausing ..." : GetStepText(progress.m_step);
    if (step != _shownStep) {
        _shownStep = step;
        _dialog.m_text = step;
        [self drawDialog];
    }
    const CGPoint corner = art::LayOutDialog(_dialog).m_middle.origin;
    _shownPart = std::max(_shownPart, _shownPart + (progress.m_done - _shownPart) * (1.0 - std::exp(-passed * 4.0)));
    const int percent = static_cast<int>(_shownPart * 1000.0);      // tenths
    const double now = GetTime();
    const int tip = static_cast<int>(now / 9.0) % static_cast<int>(std::size(kTips));
    if (percent != _shownPercent || tip != _shownTip) {
        _shownPercent = percent;
        _shownTip = tip;
        const double part = _shownPart;
        const CGRect frame = CGRectMake(corner.x, corner.y + 122.0, art::kRallySize.width, 74.0);
        [self show:_bar frame:frame isOpaque:NO draw:^(CGContextRef context) {
            art::DrawBar(context, CGRectMake(corner.x + 34.0, corner.y + 126.0, art::kRallySize.width - 118.0, 16.0), part);
            art::DrawText(context, std::to_string(percent / 10) + "%", CGPointMake(corner.x + art::kRallySize.width - 34.0, corner.y + 141.0), 20.0, 1.0,
                          art::Gold());
            art::DrawText(context, kTips[tip], CGPointMake(corner.x + art::kRallySize.width / 2.0, corner.y + 181.0), 14.5, 0.5, art::Grey(0.45));
        }];
        const std::string count = progress.m_total > 1 ? std::to_string(progress.m_count) + " of " + std::to_string(progress.m_total) : "Working ...";
        [self show:_ringText frame:CGRectMake(178.0, 606.0, 320.0, 40.0) isOpaque:NO draw:^(CGContextRef context) {
            art::DrawText(context, count, CGPointMake(180.0, 632.0), 18.0, 0.0, art::Grey(0.92));
        }];
    }
    _ring.transform = CATransform3DMakeRotation(std::fmod(now * 4.0, 2.0 * M_PI), 0.0, 0.0, 1.0);

    // The rally: a shot goes over the net, hits the other half once and reaches the other bat.
    constexpr double kShot = 0.85, kBounce = 0.74, kBatHeight = 48.0, kTableHeight = 77.0;
    const double shots = now / kShot, t = shots - std::floor(shots);
    const bool isToRight = std::fmod(std::floor(shots), 2.0) == 0.0;
    const double along = 70.0 + (art::kRallySize.width - 140.0) * (isToRight ? t : 1.0 - t);
    const double u = t < kBounce ? t / kBounce : (t - kBounce) / (1.0 - kBounce);
    const double height = t < kBounce ? kBatHeight + (kTableHeight - kBatHeight) * u - 150.0 * u * (1.0 - u)
                                      : kTableHeight + (kBatHeight - kTableHeight) * u - 40.0 * u * (1.0 - u);
    [self place:_ball frame:CGRectMake(corner.x + along - 6.0, corner.y + height - 6.0, 12.0, 12.0)];
    for (int i = 0; i < 2; ++i) {
        const bool isHitting = (i == 1) == isToRight;
        const double near = isHitting ? std::max(t - 0.8, 0.0) / 0.2 : std::max(0.25 - t, 0.0) / 0.25;     // moves towards the ball and back
        const double x = i == 0 ? 52.0 + 12.0 * near : art::kRallySize.width - 52.0 - 12.0 * near;
        [self place:_bats[i] frame:CGRectMake(corner.x + x - art::kBatSize.width / 2.0, corner.y + 22.0, art::kBatSize.width, art::kBatSize.height)];
    }
}

@end

#endif  // TT_PLATFORM_APPLE
