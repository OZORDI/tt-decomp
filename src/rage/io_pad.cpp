/**
 * io_pad.cpp — state of the controllers of the console
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/io_pad.hpp"

#include "xam/input.h"

alignas(16) rage::ioPad g_ioPads[rage::IO_PAD_COUNT] = {};  // @ 0x82619AF0

/** Nothing in the game sets one. */
rage::ioUpdateCallback g_ioUpdateCallbacks[rage::IO_UPDATE_CALLBACK_COUNT] = {};     // @ 0x825F2E18

extern "C" {

/** XInputGetState @ 0x82567080 | size: 0x10 */
uint32_t XInputGetState(uint32_t userIndex, XINPUT_STATE* state) {
    return XamInputGetState(userIndex, 0, state);
}

/** XInputSetState @ 0x82567090 | size: 0x18 */
uint32_t XInputSetState(uint32_t userIndex, const XINPUT_VIBRATION* vibration) {
    return XamInputSetState(userIndex, 0, vibration, 0, 0, 0);
}

/** @ 0x8221EFB8 under its name in the C code. */
void SinglesNetworkClient_TickAll(void) {
    rage::ioPad::UpdateAll();
}

}  // extern "C"

namespace rage {

namespace {

constexpr uint8_t kTriggerThreshold = 0x40;

/** What the buttons of the console are called by the game,. */
constexpr struct {
    uint16_t m_xinput;
    uint32_t m_button;
} kFaceButtons[] = {
    {XINPUT_GAMEPAD_A, ioPad::BUTTON_A},
    {XINPUT_GAMEPAD_B, ioPad::BUTTON_B},
    {XINPUT_GAMEPAD_X, ioPad::BUTTON_X},
    {XINPUT_GAMEPAD_Y, ioPad::BUTTON_Y},
    {XINPUT_GAMEPAD_LEFT_SHOULDER, ioPad::LEFT_SHOULDER},
    {XINPUT_GAMEPAD_RIGHT_SHOULDER, ioPad::RIGHT_SHOULDER},
    {XINPUT_GAMEPAD_START, ioPad::BUTTON_START},
    {XINPUT_GAMEPAD_BACK, ioPad::BUTTON_BACK},
    {XINPUT_GAMEPAD_LEFT_THUMB, ioPad::LEFT_THUMB},
    {XINPUT_GAMEPAD_RIGHT_THUMB, ioPad::RIGHT_THUMB},
    {XINPUT_GAMEPAD_DPAD_UP, ioPad::DPAD_UP},
    {XINPUT_GAMEPAD_DPAD_DOWN, ioPad::DPAD_DOWN},
    {XINPUT_GAMEPAD_DPAD_LEFT, ioPad::DPAD_LEFT},
    {XINPUT_GAMEPAD_DPAD_RIGHT, ioPad::DPAD_RIGHT},
};

/** Position of a stick from 0 to 255. */
uint8_t ToByte(int16_t position) {
    return static_cast<uint8_t>((position >> 8) + ioPad::kStickCenter);
}

}  // namespace

/** ioPad::Update @ 0x8221FA50 | size: 0x304 */
void ioPad::Update() {
    const int index = static_cast<int>(this - g_ioPads);

    m_previousButtons = m_buttons;
    m_buttons = 0;
    m_leftX = m_leftY = m_rightX = m_rightY = kStickCenter;

    XINPUT_STATE state;
    if (XInputGetState(index, &state) != ERROR_SUCCESS) {
        m_bConnected = false;
        return;
    }
    const XINPUT_GAMEPAD& controller = state.Gamepad;
    m_bConnected = true;
    m_leftX = ToByte(controller.sThumbLX);
    m_leftY = ~ToByte(controller.sThumbLY);
    m_rightX = ToByte(controller.sThumbRX);
    m_rightY = ~ToByte(controller.sThumbRY);

    for (const auto& button : kFaceButtons) {
        if ((controller.wButtons & button.m_xinput) != 0) {
            m_buttons |= button.m_button;
        }
    }
    if (controller.bLeftTrigger >= kTriggerThreshold) {
        m_buttons |= LEFT_TRIGGER;
    }
    if (controller.bRightTrigger >= kTriggerThreshold) {
        m_buttons |= RIGHT_TRIGGER;
    }
    m_analogButtons[ANALOG_LEFT_TRIGGER] = controller.bLeftTrigger;
    m_analogButtons[ANALOG_RIGHT_TRIGGER] = controller.bRightTrigger;

    if (m_bMotorsChanged) {
        XINPUT_VIBRATION vibration;
        vibration.wLeftMotorSpeed = m_bMotorsEnabled ? m_motorSpeeds[0] : 0;
        vibration.wRightMotorSpeed = m_bMotorsEnabled ? m_motorSpeeds[1] : 0;
        if (XInputSetState(index, &vibration) == ERROR_SUCCESS) {
            m_bMotorsChanged = false;
        }
    }
}

/** ioPad::UpdateAll @ 0x8221EFB8 | size: 0x80 */
void ioPad::UpdateAll() {
    for (ioPad& controller : g_ioPads) {
        controller.Update();
    }
    for (const ioUpdateCallback callback : g_ioUpdateCallbacks) {
        if (callback != nullptr) {
            callback();
        }
    }
}

}  // namespace rage
