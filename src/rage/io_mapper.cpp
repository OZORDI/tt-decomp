/**
 * io_mapper.cpp — buttons that are fed from the keys, sticks and buttons of a device
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The console has no keyboard and no mouse: nothing writes their state, but the
 * mappers still read it.
 */

#include "rage/io_mapper.hpp"

#include <cmath>

#include "game/pong_controls.hpp"
#include "rage/io_pad.hpp"

extern "C" {
extern int32_t g_mouseX;                // @ 0x825F312C
extern int32_t g_mouseY;                // @ 0x825F3138
extern uint8_t g_bInitComplete;         // @ 0x825EE296
}
extern float g_inverseScreenWidth;      // @ 0x825EBD14
extern float g_inverseScreenHeight;     // @ 0x825EBD1C

uint8_t g_keyStates[2][256] = {};       // @ 0x825F2E28  this frame and the last one
int32_t g_keyStateIndex = 0;            // @ 0x825F3128  which of the two is current
int32_t g_mouseMotionX = 0;             // @ 0x825F3140
int32_t g_mouseMotionY = 0;             // @ 0x825F3130
uint32_t g_mouseButtons = 0;            // @ 0x825F313C
int32_t g_mouseWheel = 0;               // @ 0x825F3144
uint8_t g_mapperStamp = 0;              // @ 0x825EE295  changes with every update

namespace rage {

namespace {

constexpr uint8_t kPressed = 0xFF;
constexpr uint8_t kAxisCenter = 0x80;

/** An axis made of two buttons: nothing for the first one, everything for the second one. */
uint8_t MakeAxis(bool low, bool high) {
    if (low == high) {
        return kAxisCenter;
    }
    return low ? 0 : kPressed;
}

/** A stick that is moved along one axis and hardly along the other. */
bool IsAlong(float axis, float otherAxis, float direction) {
    constexpr float kThreshold = 0.8f;
    constexpr float kMaxOther = 0.57f;
    return axis * direction > kThreshold && std::fabs(otherAxis) < kMaxOther;
}

bool IsDiagonal(float x, float y, float directionX, float directionY) {
    constexpr float kThreshold = 0.57f;
    return y * directionY > kThreshold && x * directionX > kThreshold;
}

/** The eight directions of a stick, in the order of ioMapper::PadAxis from LEFT_UP on. */
bool IsStickMoved(float x, float y, int direction) {
    switch (direction) {
    case 0: return IsAlong(y, x, -1.0f);
    case 1: return IsAlong(y, x, 1.0f);
    case 2: return IsAlong(x, y, -1.0f);
    case 3: return IsAlong(x, y, 1.0f);
    case 4: return IsDiagonal(x, y, 1.0f, -1.0f);
    case 5: return IsDiagonal(x, y, -1.0f, -1.0f);
    case 6: return IsDiagonal(x, y, 1.0f, 1.0f);
    default: return IsDiagonal(x, y, -1.0f, 1.0f);
    }
}

uint8_t ReadPadAxis(const ioPad& controller, uint32_t axis) {
    switch (axis) {
    case ioMapper::LEFT_X: return controller.m_leftX;
    case ioMapper::LEFT_Y: return controller.m_leftY;
    case ioMapper::RIGHT_X: return controller.m_rightX;
    case ioMapper::RIGHT_Y: return controller.m_rightY;
    case ioMapper::DPAD_X:
        return MakeAxis((controller.m_buttons & (ioPad::DPAD_LEFT | ioPad::DPAD_RIGHT)) == ioPad::DPAD_LEFT,
                        (controller.m_buttons & (ioPad::DPAD_LEFT | ioPad::DPAD_RIGHT)) == ioPad::DPAD_RIGHT);
    case ioMapper::DPAD_Y:
        return MakeAxis((controller.m_buttons & (ioPad::DPAD_UP | ioPad::DPAD_DOWN)) == ioPad::DPAD_UP,
                        (controller.m_buttons & (ioPad::DPAD_UP | ioPad::DPAD_DOWN)) == ioPad::DPAD_DOWN);
    default:
        break;
    }
    if (axis >= ioMapper::LEFT_UP && axis < ioMapper::RIGHT_UP) {
        return IsStickMoved(controller.GetLeftX(), controller.GetLeftY(), axis - ioMapper::LEFT_UP) ? kPressed : 0;
    }
    if (axis >= ioMapper::RIGHT_UP && axis < ioMapper::DPAD_X) {
        return IsStickMoved(controller.GetRightX(), controller.GetRightY(), axis - ioMapper::RIGHT_UP) ? kPressed : 0;
    }
    return 0;
}

uint8_t ReadMouseAxis(uint32_t axis) {
    if (axis == 0) {
        return static_cast<uint8_t>(static_cast<int64_t>(g_mouseX * g_inverseScreenWidth * 255.0f));
    }
    return axis == 1 ? static_cast<uint8_t>(static_cast<int64_t>(g_mouseY * g_inverseScreenHeight * 255.0f)) : 0;
}

uint8_t ReadMouseMotion(uint32_t axis) {
    if (axis == 0) {
        return static_cast<uint8_t>(g_mouseMotionX + kAxisCenter);
    }
    return axis == 1 ? static_cast<uint8_t>(g_mouseMotionY + kAxisCenter) : 0;
}

/** The wheel as two buttons, 0 for up and 1 for down. */
bool IsWheelTurned(uint32_t direction) {
    if (!g_bInitComplete) {
        return false;
    }
    return direction == 0 ? g_mouseWheel > 0 : direction == 1 && g_mouseWheel < 0;
}

uint8_t ReadSource(int32_t source, uint32_t parameter, const ioPad& controller) {
    const uint8_t* const keys = g_keyStates[g_keyStateIndex];
    const uint32_t first = parameter & 0xFF;
    const uint32_t second = (parameter >> 8) & 0xFF;
    switch (source) {
    case ioMapper::KEY:
        return keys[parameter] != 0 ? kPressed : 0;
    case ioMapper::MOUSE_AXIS:
        return ReadMouseAxis(parameter);
    case ioMapper::MOUSE_MOTION:
        return ReadMouseMotion(parameter);
    case ioMapper::MOUSE_ALL_BUTTONS:
        return (g_mouseButtons & parameter) == parameter ? kPressed : 0;
    case ioMapper::MOUSE_ANY_BUTTON:
        return (g_mouseButtons & parameter) != 0 ? kPressed : 0;
    case ioMapper::MOUSE_WHEEL:
        return IsWheelTurned(parameter) ? kPressed : 0;
    case ioMapper::PAD_ALL_BUTTONS:
        return (controller.m_buttons & parameter) == parameter ? kPressed : 0;
    case ioMapper::PAD_ANY_BUTTON:
        return (controller.m_buttons & parameter) != 0 ? kPressed : 0;
    case ioMapper::PAD_ANALOG_BUTTON:
        return controller.m_analogButtons[parameter];
    case ioMapper::PAD_AXIS:
        return ReadPadAxis(controller, parameter);
    case ioMapper::KEY_AXIS:
        return MakeAxis(keys[first] != 0, keys[second] != 0);
    case ioMapper::PAD_BUTTON_AXIS:
        return MakeAxis((controller.m_buttons & (1u << first)) != 0, (controller.m_buttons & (1u << second)) != 0);
    default:
        return 0;
    }
}

}  // namespace

/**
 * ioMapper::Update @ 0x8221F090 | size: 0x9C0
 *
 * A button that is fed from several sources gets the largest value. The stamp
 * keeps a button that is in the list more than once from being cleared again.
 */
void ioMapper::Update() {
    ++g_mapperStamp;
    for (int i = 0; i < m_count; ++i) {
        ButtonState* const button = m_pButtons[i];
        if (button->m_stamp != g_mapperStamp) {
            button->m_previous = button->m_current;
            button->m_current = 0;
            button->m_stamp = g_mapperStamp;
        }
    }

    for (int i = 0; i < m_count; ++i) {
        int32_t padIndex = static_cast<int32_t>(m_parameters[i]) >> 24;
        if (padIndex == kDefaultPad) {
            padIndex = m_padIndex;
        }
        const uint8_t value = ReadSource(m_sources[i], m_parameters[i] & 0xFFFFFFu, g_ioPads[padIndex]);
        if (m_pButtons[i]->m_current < value) {
            m_pButtons[i]->m_current = value;
        }
    }
}

}  // namespace rage
