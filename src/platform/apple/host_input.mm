/**
 * host_input.mm — controllers with GameController and CoreHaptics, for macOS and iOS
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. A new controller gets the first free player. The keyboard plays for the first player as
 * long as that one has no controller, and on iOS also the controls on the screen, see touch_controls.mm.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#import <CoreHaptics/CoreHaptics.h>
#import <GameController/GameController.h>

#include <algorithm>
#include <cstdio>
#include <mutex>

#include "../button_script.hpp"
#include "platform/apple/touch_controls.hpp"
#include "platform/host_input.h"
#include "platform/host_renderer.hpp"

namespace {

/** One motor. The system lets a pattern run for 30 seconds at most, so it is repeated. */
struct Motor {
    CHHapticEngine*                    m_engine = nil;
    id<CHHapticAdvancedPatternPlayer>  m_player = nil;
    uint16_t                           m_speed = 0;
};

struct Pad {
    GCController* m_controller = nil;
    Motor         m_motors[2];    // left with the low frequency, right with the high one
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

/** Drops controllers that are gone and gives new ones to the first free player. */
void UpdatePads() {
    NSArray<GCController*>* const controllers = GCController.controllers;
    for (Pad& pad : s_pads) {
        if (pad.m_controller != nil && ![controllers containsObject:pad.m_controller]) {
            StopMotors(pad);
            pad.m_controller = nil;
        }
    }
    for (GCController* controller in controllers) {
        const auto holds = [controller](const Pad& pad) { return pad.m_controller == controller; };
        if (controller.extendedGamepad == nil || std::any_of(s_pads, s_pads + kHostPadCount, holds)) {
            continue;
        }
        for (int i = 0; i < kHostPadCount; ++i) {
            if (s_pads[i].m_controller == nil) {
                s_pads[i].m_controller = controller;
                controller.playerIndex = static_cast<GCControllerPlayerIndex>(i);
                break;
            }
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
                                                             relativeTime:0.0 duration:30.0];
    NSError* error = nil;
    CHHapticPattern* const pattern = [[CHHapticPattern alloc] initWithEvents:@[event] parameters:@[] error:&error];
    motor.m_player = pattern != nil ? [motor.m_engine createAdvancedPlayerWithPattern:pattern error:&error] : nil;
    motor.m_player.loopEnabled = YES;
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
        bool isConnected = false;
        if (GCController* const controller = s_pads[user].m_controller) {
            ReadController(controller.extendedGamepad, *pPad);
            isConnected = true;
        } else if (GCKeyboardInput* const keyboard = user == 0 ? GCKeyboard.coalescedKeyboard.keyboardInput : nil) {
            ReadKeyboard(keyboard, *pPad);
            isConnected = true;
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
            return user == 0 && GCKeyboard.coalescedKeyboard != nil;
        }
        SetMotor(pad, 0, lowFrequency);
        SetMotor(pad, 1, highFrequency);
        return true;
    }
}

#endif  // TT_PLATFORM_APPLE
