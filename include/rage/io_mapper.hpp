/**
 * io_mapper.hpp — buttons that are fed from the keys, sticks and buttons of a device
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The name of the class is not known.
 */
#pragma once

#include <cstdint>

struct ButtonState;

namespace rage {

struct ioMapper {
    static constexpr int kMaxCount = 64;
    static constexpr int32_t kDefaultPad = -1;      // in the top byte of a parameter: use m_padIndex

    /** What a button is fed from. The parameter is the key, the mask of buttons or the axis. */
    enum Source : int32_t {
        KEY = 0,
        MOUSE_AXIS = 1,             // 0: horizontal, 1: vertical
        MOUSE_MOTION = 2,           // same
        MOUSE_ALL_BUTTONS = 3,
        MOUSE_ANY_BUTTON = 4,
        MOUSE_WHEEL = 5,            // 0: up, 1: down
        PAD_ALL_BUTTONS = 6,        // see ioPad::Button
        PAD_ANY_BUTTON = 7,
        PAD_ANALOG_BUTTON = 8,
        PAD_AXIS = 9,               // see PadAxis
        KEY_AXIS = 14,              // two keys, in the first and second byte
        PAD_BUTTON_AXIS = 15        // the numbers of two buttons, likewise
    };

    /** The sticks as positions and as buttons. */
    enum PadAxis : uint32_t {
        LEFT_X, LEFT_Y, RIGHT_X, RIGHT_Y,
        LEFT_UP, LEFT_DOWN, LEFT_LEFT, LEFT_RIGHT,
        LEFT_UP_RIGHT, LEFT_UP_LEFT, LEFT_DOWN_RIGHT, LEFT_DOWN_LEFT,
        RIGHT_UP, RIGHT_DOWN, RIGHT_LEFT, RIGHT_RIGHT,
        RIGHT_UP_RIGHT, RIGHT_UP_LEFT, RIGHT_DOWN_RIGHT, RIGHT_DOWN_LEFT,
        DPAD_X, DPAD_Y
    };

    void Add(int32_t source, uint32_t parameter, ButtonState* button) {
        m_sources[m_count] = source;
        m_parameters[m_count] = parameter | 0xFF000000u;
        m_pButtons[m_count] = button;
        ++m_count;
    }

    /** Reads the device into the buttons. @ 0x8221F090 */
    void Update();

    int32_t m_count = 0;                    // +0x000
    int32_t m_padIndex = 0;                 // +0x004
    int32_t m_sources[kMaxCount];           // +0x008  see Source
    uint32_t m_parameters[kMaxCount];       // +0x108  the top byte is the controller, see kDefaultPad
    ButtonState* m_pButtons[kMaxCount];     // +0x208
};

}  // namespace rage

extern int32_t g_mouseX;  // @ 0x825F312C
extern int32_t g_mouseY;  // @ 0x825F3138
