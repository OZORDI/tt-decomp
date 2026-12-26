/**
 * io_pad.hpp — state of the controllers of the console
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The names of the class and its members are not known.
 */
#pragma once

#include <cstddef>
#include <cstdint>

namespace rage {

struct ioPad {
    /** Bits of m_buttons. */
    enum Button : uint32_t {
        LEFT_TRIGGER = 0x0001,
        RIGHT_TRIGGER = 0x0002,
        LEFT_SHOULDER = 0x0004,
        RIGHT_SHOULDER = 0x0008,
        BUTTON_Y = 0x0010,
        BUTTON_B = 0x0020,
        BUTTON_A = 0x0040,
        BUTTON_X = 0x0080,
        BUTTON_BACK = 0x0100,
        LEFT_THUMB = 0x0200,
        RIGHT_THUMB = 0x0400,
        BUTTON_START = 0x0800,
        DPAD_UP = 0x1000,
        DPAD_RIGHT = 0x2000,
        DPAD_DOWN = 0x4000,
        DPAD_LEFT = 0x8000
    };
    /** Places in m_analogButtons. The others are never written on this console. */
    enum AnalogButton { ANALOG_LEFT_TRIGGER = 10, ANALOG_RIGHT_TRIGGER = 11 };
    static constexpr uint8_t kStickCenter = 0x80;

    /** Reads the controller and sends new speeds to its motors. @ 0x8221FA50 */
    void Update();
    /** Updates every controller, then calls the functions of g_ioUpdateCallbacks. @ 0x8221EFB8 */
    static void UpdateAll();

    /** Position of a stick from -1 to 1, down and right are positive. */
    float GetLeftX() const { return StickToFloat(m_leftX); }        // @ 0x820DEFF8
    float GetLeftY() const { return StickToFloat(m_leftY); }        // @ 0x820DF050
    float GetRightX() const { return StickToFloat(m_rightX); }      // @ 0x8221F038
    float GetRightY() const { return StickToFloat(m_rightY); }      // @ 0x8216BBF0

    uint8_t m_reservedAtStart[4];       // +0x00  purpose unknown
    uint32_t m_buttons;                 // +0x04  see Button
    uint32_t m_previousButtons;         // +0x08
    uint8_t m_leftX;                    // +0x0C  0 to 255
    uint8_t m_leftY;                    // +0x0D
    uint8_t m_rightX;                   // +0x0E
    uint8_t m_rightY;                   // +0x0F
    uint8_t m_analogButtons[12];        // +0x10  0 to 255, see AnalogButton
    bool m_bConnected;                  // +0x1C
    bool m_bMotorsEnabled;              // +0x1D  otherwise the motors get speed 0
    bool m_bMotorsChanged;              // +0x1E  the speeds have not been sent yet
    uint16_t m_motorSpeeds[2];          // +0x20  left and right

private:
    static float StickToFloat(uint8_t position) {
        const float value = (static_cast<float>(position) - 127.5f) * 0.007874015718698502f;    // 1 / 127
        if (value < -1.0f) {
            return -1.0f;
        }
        return value > 1.0f ? 1.0f : value;
    }
};
static_assert(sizeof(ioPad) == 0x24, "ioPad");
static_assert(offsetof(ioPad, m_motorSpeeds) == 0x20, "ioPad layout");

using ioUpdateCallback = void (*)();
enum { IO_PAD_COUNT = 4, IO_UPDATE_CALLBACK_COUNT = 4 };

}  // namespace rage

extern rage::ioPad g_ioPads[rage::IO_PAD_COUNT];  // @ 0x82619AF0  rage::ioPad per controller
extern rage::ioUpdateCallback g_ioUpdateCallbacks[rage::IO_UPDATE_CALLBACK_COUNT];   // @ 0x825F2E18
