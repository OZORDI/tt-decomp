/**
 * host_input.mm — controllers with GameController and CoreHaptics, for macOS and iOS
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. A new controller gets the player who has lost one, or else the first free one. The keyboard
 * plays for the first player and for one who has lost his controller, as long as they have none, and on iOS also the
 * controls on the screen, see touch_controls.mm. Otherwise a match would wait for a controller that never comes back.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#import <CoreHaptics/CoreHaptics.h>
#import <GameController/GameController.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <mutex>

#include "../button_script.hpp"
#include "platform/apple/flick_detector.hpp"
#include "platform/apple/motion_controls.hpp"
#include "platform/apple/touch_controls.hpp"
#include "platform/host_input.h"
#include "platform/host_renderer.hpp"

namespace {

/** One motor. Its pattern has no end, only the strength changes. */
struct Motor {
    CHHapticEngine*                    m_engine = nil;
    id<CHHapticPatternPlayer>  m_player = nil;
    uint16_t                           m_speed = 0;
};

struct Pad {
    GCController* m_controller = nil;
    bool          m_isLost = false;    // it had a controller
    double        m_startTime = 0.0;   // of the controller, in seconds
    Motor         m_motors[2];    // left with the low frequency, right with the high one

    motion::FlickDetector m_flicks;
    bool                  m_isMotionRead = false;
    double                m_motionTime = 0.0;      // of the last reading, in seconds
    double                m_motionStartTime = 0.0;
    bool                  m_isMotionSeen = false;  // one that is not 0
    bool                  m_isMotionMissed = false;    // the log says so
};

std::mutex& s_mutex = *new std::mutex;    // never destroyed, other threads can outlive the static objects
Pad        s_pads[kHostPadCount];

void StopMotors(Pad& pad) {
    for (Motor& motor : pad.m_motors) {
        [motor.m_player stopAtTime:CHHapticTimeImmediate error:nil];
        [motor.m_engine stopWithCompletionHandler:nil];
        motor = {};
    }
}

/** The player for a new controller, or kHostPadCount. */
int FindFreePad() {
    const auto isWaiting = [](const Pad& pad) { return pad.m_controller == nil && pad.m_isLost; };
    const auto isFree = [](const Pad& pad) { return pad.m_controller == nil; };
    Pad* const end = s_pads + kHostPadCount;
    Pad* const waiting = std::find_if(s_pads, end, isWaiting);
    return static_cast<int>((waiting != end ? waiting : std::find_if(s_pads, end, isFree)) - s_pads);
}

void GiveController(int player, GCController* controller, double time) {
    Pad& pad = s_pads[player];
    pad.m_controller = controller;
    pad.m_isLost = false;
    pad.m_startTime = time;
    pad.m_isMotionRead = pad.m_isMotionSeen = pad.m_isMotionMissed = false;
    controller.playerIndex = static_cast<GCControllerPlayerIndex>(player);
    std::fprintf(stderr, "[input] player %d has the controller %s\n", player + 1, controller.vendorName.UTF8String);
}

/** A controller that connects again can be there twice for a moment. Then the new one has got another player. */
void TakeNewerController(int player, NSArray<GCController*>* controllers, double time) {
    constexpr double kLongestOverlap = 5.0;    // seconds
    for (int i = player + 1; i < kHostPadCount; ++i) {
        Pad& other = s_pads[i];
        if (other.m_controller != nil && [controllers containsObject:other.m_controller] &&
            time - other.m_startTime < kLongestOverlap) {
            GCController* const controller = other.m_controller;
            StopMotors(other);
            other.m_controller = nil;
            GiveController(player, controller, time);
            return;
        }
    }
}

/** Drops controllers that are gone and gives new ones to a player. */
void UpdatePads() {
    const double time = NSProcessInfo.processInfo.systemUptime;
    NSArray<GCController*>* const controllers = GCController.controllers;
    for (int i = 0; i < kHostPadCount; ++i) {
        Pad& pad = s_pads[i];
        if (pad.m_controller != nil && ![controllers containsObject:pad.m_controller]) {
            std::fprintf(stderr, "[input] the controller of player %d is gone\n", i + 1);
            StopMotors(pad);
            pad.m_controller = nil;
            pad.m_isLost = true;
            TakeNewerController(i, controllers, time);
        }
    }
    for (GCController* controller in controllers) {
        const auto holds = [controller](const Pad& pad) { return pad.m_controller == controller; };
        if (controller.extendedGamepad == nil || std::any_of(s_pads, s_pads + kHostPadCount, holds)) {
            continue;
        }
        if (const int player = FindFreePad(); player < kHostPadCount) {
            GiveController(player, controller, time);
        }
    }
}

int16_t ToAxis(float value) {
    return static_cast<int16_t>(std::clamp(value, -1.0f, 1.0f) * 32767.0f);
}

uint8_t ToTrigger(float value) {
    return static_cast<uint8_t>(std::clamp(value, 0.0f, 1.0f) * 255.0f);
}

/** Up is positive on the console, and also here. */
void ReadController(GCExtendedGamepad* gamepad, XINPUT_GAMEPAD& pad) {
    const struct {
        GCControllerButtonInput* m_button;
        uint16_t                 m_mask;
    } buttons[] = {
        {gamepad.dpad.up, XINPUT_GAMEPAD_DPAD_UP},
        {gamepad.dpad.down, XINPUT_GAMEPAD_DPAD_DOWN},
        {gamepad.dpad.left, XINPUT_GAMEPAD_DPAD_LEFT},
        {gamepad.dpad.right, XINPUT_GAMEPAD_DPAD_RIGHT},
        {gamepad.buttonMenu, XINPUT_GAMEPAD_START},
        {gamepad.buttonOptions, XINPUT_GAMEPAD_BACK},
        {gamepad.leftThumbstickButton, XINPUT_GAMEPAD_LEFT_THUMB},
        {gamepad.rightThumbstickButton, XINPUT_GAMEPAD_RIGHT_THUMB},
        {gamepad.leftShoulder, XINPUT_GAMEPAD_LEFT_SHOULDER},
        {gamepad.rightShoulder, XINPUT_GAMEPAD_RIGHT_SHOULDER},
        {gamepad.buttonA, XINPUT_GAMEPAD_A},
        {gamepad.buttonB, XINPUT_GAMEPAD_B},
        {gamepad.buttonX, XINPUT_GAMEPAD_X},
        {gamepad.buttonY, XINPUT_GAMEPAD_Y},
    };
    for (const auto& button : buttons) {
        if (button.m_button.isPressed) {
            pad.wButtons |= button.m_mask;
        }
    }
    pad.bLeftTrigger = ToTrigger(gamepad.leftTrigger.value);
    pad.bRightTrigger = ToTrigger(gamepad.rightTrigger.value);
    pad.sThumbLX = ToAxis(gamepad.leftThumbstick.xAxis.value);
    pad.sThumbLY = ToAxis(gamepad.leftThumbstick.yAxis.value);
    pad.sThumbRX = ToAxis(gamepad.rightThumbstick.xAxis.value);
    pad.sThumbRY = ToAxis(gamepad.rightThumbstick.yAxis.value);
}

/** Apple advises to switch the sensors on only while they are needed. Some controllers do that by themselves. */
void SwitchMotion(Pad& pad, bool isOn) {
    GCMotion* const sensors = pad.m_controller.motion;
    if (sensors != nil && sensors.sensorsRequireManualActivation && sensors.sensorsActive != isOn) {
        sensors.sensorsActive = isOn;
    }
    if (pad.m_isMotionRead != isOn) {
        pad.m_isMotionRead = isOn;
        pad.m_flicks.Reset();
        pad.m_motionTime = pad.m_motionStartTime = NSProcessInfo.processInfo.systemUptime;
    }
}

/** Not every controller has sensors, and drivers that imitate one can leave their numbers at 0. */
void WatchMotion(Pad& pad, const motion::Sample& sample, double time) {
    constexpr double kLongestSilence = 3.0;    // seconds
    const float* const numbers = sample.m_acceleration;
    pad.m_isMotionSeen = pad.m_isMotionSeen || numbers[0] != 0.0f || numbers[1] != 0.0f || numbers[2] != 0.0f;
    if (!pad.m_isMotionSeen && !pad.m_isMotionMissed && time - pad.m_motionStartTime > kLongestSilence) {
        pad.m_isMotionMissed = true;
        std::fprintf(stderr, "[input] Motion Controls: the controller %s sends no movement\n",
                     pad.m_controller.vendorName.UTF8String);
    }
}

/** A flick of the controller moves the right stick, as long as the thumb does not. */
void ReadMotion(Pad& pad, XINPUT_GAMEPAD& state) {
    const bool isWanted = motion::IsWanted();
    SwitchMotion(pad, isWanted);
    if (!isWanted) {
        return;
    }
    const double time = NSProcessInfo.processInfo.systemUptime;
    motion::Sample sample = {};
    if (GCMotion* const sensors = pad.m_controller.motion) {
        const GCAcceleration acceleration = sensors.acceleration;    // with gravity; not every controller tells them apart
        const GCRotationRate rotation = sensors.rotationRate;
        sample = {{static_cast<float>(acceleration.x), static_cast<float>(acceleration.y), static_cast<float>(acceleration.z)},
                  {static_cast<float>(rotation.x), static_cast<float>(rotation.y), static_cast<float>(rotation.z)}};
    }
    WatchMotion(pad, sample, time);
    const motion::Stick stick = pad.m_flicks.Update(sample, static_cast<float>(time - pad.m_motionTime));
    pad.m_motionTime = time;

    constexpr int kStickAtRest = 32767 / 4;
    if (std::abs(state.sThumbRX) < kStickAtRest && std::abs(state.sThumbRY) < kStickAtRest &&
        (stick.m_x != 0 || stick.m_y != 0)) {
        state.sThumbRX = ToAxis(static_cast<float>(stick.m_x));
        state.sThumbRY = ToAxis(static_cast<float>(stick.m_y));
    }
}

/**
 * Left stick: W A S D. Right stick: T F G H. Cross: arrows. A: space or K, B: L, X: J, Y: I, start: return, back: tab,
 * shoulders: Q and E, triggers: 1 and 3.
 */
void ReadKeyboard(GCKeyboardInput* keyboard, XINPUT_GAMEPAD& pad) {
    const auto isDown = [keyboard](GCKeyCode code) { return [keyboard buttonForKeyCode:code].isPressed; };
    const struct {
        GCKeyCode m_key;
        uint16_t  m_mask;
    } keys[] = {
        {GCKeyCodeUpArrow, XINPUT_GAMEPAD_DPAD_UP},
        {GCKeyCodeDownArrow, XINPUT_GAMEPAD_DPAD_DOWN},
        {GCKeyCodeLeftArrow, XINPUT_GAMEPAD_DPAD_LEFT},
        {GCKeyCodeRightArrow, XINPUT_GAMEPAD_DPAD_RIGHT},
        {GCKeyCodeReturnOrEnter, XINPUT_GAMEPAD_START},
        {GCKeyCodeTab, XINPUT_GAMEPAD_BACK},
        {GCKeyCodeKeyQ, XINPUT_GAMEPAD_LEFT_SHOULDER},
        {GCKeyCodeKeyE, XINPUT_GAMEPAD_RIGHT_SHOULDER},
        {GCKeyCodeSpacebar, XINPUT_GAMEPAD_A},
        {GCKeyCodeKeyK, XINPUT_GAMEPAD_A},
        {GCKeyCodeKeyL, XINPUT_GAMEPAD_B},
        {GCKeyCodeKeyJ, XINPUT_GAMEPAD_X},
        {GCKeyCodeKeyI, XINPUT_GAMEPAD_Y},
    };
    for (const auto& key : keys) {
        if (isDown(key.m_key)) {
            pad.wButtons |= key.m_mask;
        }
    }
    const auto axis = [&isDown](GCKeyCode less, GCKeyCode more) {
        return ToAxis((isDown(more) ? 1.0f : 0.0f) - (isDown(less) ? 1.0f : 0.0f));
    };
    pad.sThumbLX = axis(GCKeyCodeKeyA, GCKeyCodeKeyD);
    pad.sThumbLY = axis(GCKeyCodeKeyS, GCKeyCodeKeyW);
    pad.sThumbRX = axis(GCKeyCodeKeyF, GCKeyCodeKeyH);
    pad.sThumbRY = axis(GCKeyCodeKeyG, GCKeyCodeKeyT);
    pad.bLeftTrigger = isDown(GCKeyCodeOne) ? 255 : 0;
    pad.bRightTrigger = isDown(GCKeyCodeThree) ? 255 : 0;
}

/** Also with an engine that the system has stopped: the next speed starts it again, with a new player. */
void WatchEngine(CHHapticEngine* engine) {
    __weak CHHapticEngine* const weakEngine = engine;
    void (^const forgetPlayer)() = ^{
        std::lock_guard<std::mutex> lock(s_mutex);
        for (Pad& pad : s_pads) {
            for (Motor& motor : pad.m_motors) {
                if (motor.m_engine != nil && motor.m_engine == weakEngine) {
                    motor.m_player = nil;
                    motor.m_speed = 0;
                }
            }
        }
    };
    engine.resetHandler = forgetPlayer;
    engine.stoppedHandler = ^(CHHapticEngineStoppedReason) { forgetPlayer(); };
}

/** A pattern without an end whose strength is changed later. */
void StartMotor(Motor& motor, GCController* controller, bool isLeft) {
    GCDeviceHaptics* const haptics = controller.haptics;
    if (haptics == nil) {
        return;
    }
    if (motor.m_engine == nil) {
        GCHapticsLocality const side = isLeft ? GCHapticsLocalityLeftHandle : GCHapticsLocalityRightHandle;
        motor.m_engine = [haptics createEngineWithLocality:[haptics.supportedLocalities containsObject:side]
                                                               ? side : GCHapticsLocalityDefault];
        motor.m_engine.playsHapticsOnly = YES;
        WatchEngine(motor.m_engine);
    }
    if (motor.m_engine == nil || ![motor.m_engine startAndReturnError:nil]) {
        motor.m_engine = nil;
        return;
    }
    CHHapticEventParameter* const intensity =
        [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticIntensity value:1.0f];
    CHHapticEventParameter* const sharpness =
        [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticSharpness
                                                      value:isLeft ? 0.1f : 0.8f];
    CHHapticEvent* const event = [[CHHapticEvent alloc] initWithEventType:CHHapticEventTypeHapticContinuous
                                                               parameters:@[intensity, sharpness]
                                                             relativeTime:0.0 duration:GCHapticDurationInfinite];
    NSError* error = nil;
    CHHapticPattern* const pattern = [[CHHapticPattern alloc] initWithEvents:@[event] parameters:@[] error:&error];
    motor.m_player = pattern != nil ? [motor.m_engine createPlayerWithPattern:pattern error:&error] : nil;
    if (motor.m_player == nil || ![motor.m_player startAtTime:CHHapticTimeImmediate error:&error]) {
        std::fprintf(stderr, "[input] rumble: %s\n", error.localizedDescription.UTF8String);
        motor.m_player = nil;
    }
}

void SetMotor(Pad& pad, int index, uint16_t speed) {
    Motor& motor = pad.m_motors[index];
    if (motor.m_speed == speed) {
        return;
    }
    if (speed == 0) {
        [motor.m_player stopAtTime:CHHapticTimeImmediate error:nil];
        motor.m_player = nil;
        motor.m_speed = 0;
        return;
    }
    if (motor.m_player == nil) {
        StartMotor(motor, pad.m_controller, index == 0);
    }
    CHHapticDynamicParameter* const strength =
        [[CHHapticDynamicParameter alloc] initWithParameterID:CHHapticDynamicParameterIDHapticIntensityControl
                                                        value:static_cast<float>(speed) / 65535.0f relativeTime:0.0];
    [motor.m_player sendParameters:@[strength] atTime:CHHapticTimeImmediate error:nil];
    motor.m_speed = speed;
}

}  // namespace

bool hostInput_GetPad(uint32_t user, XINPUT_GAMEPAD* pPad) {
    *pPad = {};
    if (buttonScript_IsUsed()) {
        return user == 0 && buttonScript_Read(hostRenderer_GetPictureNumber(), *pPad);
    }
    std::lock_guard<std::mutex> lock(s_mutex);
    @autoreleasepool {
        UpdatePads();
        Pad& pad = s_pads[user];
        bool isConnected = false;
        if (pad.m_controller != nil) {
            ReadController(pad.m_controller.extendedGamepad, *pPad);
            ReadMotion(pad, *pPad);
            isConnected = true;
        } else if (user == 0 || pad.m_isLost) {
            GCKeyboardInput* const keyboard = GCKeyboard.coalescedKeyboard.keyboardInput;
            if (keyboard != nil) {
                ReadKeyboard(keyboard, *pPad);
            }
            isConnected = keyboard != nil || !TT_PLATFORM_IOS;    // a Mac has one, also if the system does not tell it yet
        }
#if TT_PLATFORM_IOS
        if (user == 0 && touch::Read(*pPad)) {
            isConnected = true;
        }
#endif
        return isConnected;
    }
}

bool hostInput_SetRumble(uint32_t user, uint16_t lowFrequency, uint16_t highFrequency) {
    std::lock_guard<std::mutex> lock(s_mutex);
    @autoreleasepool {
        UpdatePads();
        Pad& pad = s_pads[user];
        if (pad.m_controller == nil) {
            return user == 0 || pad.m_isLost;    // the keyboard has no motors
        }
        SetMotor(pad, 0, lowFrequency);
        SetMotor(pad, 1, highFrequency);
        return true;
    }
}

#endif  // TT_PLATFORM_APPLE
