/**
 * pong_controls.cpp — button queries on the per-controller records
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_controls.hpp"

namespace {

// Buttons 0x22..0x29 and 0x2A..0x31 are two groups of eight that behave like
// the eight directions of a stick, clockwise. Which direction comes first is
// not known.
enum {
    STICK1_FIRST = 0x22,
    STICK2_FIRST = 0x2A,
    STICK_DIRECTIONS = 8,
};

bool IsDown(uint8_t sample, uint8_t flip) {
    return (sample ^ flip) > 0x7F;
}

// Swaps directions 0/4, 1/3 and 5/7.
int MirrorA(int direction) {
    return (12 - direction) % STICK_DIRECTIONS;
}

// Swaps directions 1/7, 2/6 and 3/5.
int MirrorB(int direction) {
    return (8 - direction) % STICK_DIRECTIONS;
}

int RemapDirection(int button, int first, bool mirrorA, bool mirrorB) {
    int direction = button - first;
    if (mirrorA) {
        direction = MirrorA(direction);
    }
    if (mirrorB) {
        direction = MirrorB(direction);
    }
    return first + direction;
}

}  // namespace

/** ControllerRecord::ControllerRecord @ 0x821E0138 | size: 0xBC */
ControllerRecord::ControllerRecord() {
    m_buttonCapacity = kButtonCount;
    m_pButtons = new ButtonState[kButtonCount]();
    m_buttonCount = kButtonCount;
}

/**
 * ControllerRecord::RemapButton @ 0x821E0270 | size: 0x240
 *
 * Applies the stick mirroring of this controller to a button code. The
 * original is four jump tables.
 */
int ControllerRecord::RemapButton(int button) const {
    if (button >= STICK1_FIRST && button < STICK1_FIRST + STICK_DIRECTIONS) {
        return RemapDirection(button, STICK1_FIRST, m_bMirrorStick1A != 0, m_bMirrorStick1B != 0);
    }
    if (button >= STICK2_FIRST && button < STICK2_FIRST + STICK_DIRECTIONS) {
        return RemapDirection(button, STICK2_FIRST, m_bMirrorStick2A != 0, m_bMirrorStick2B != 0);
    }
    return button;
}

/** ControllerRecord::IsButtonDown @ 0x821E04B0 | size: 0x54 */
bool ControllerRecord::IsButtonDown(int button) const {
    const ButtonState& state = m_pButtons[RemapButton(button)];
    return IsDown(state.m_current, state.m_flip);
}

/** CheckButtonPressed @ 0x821DFFF8 | size: 0x6C */
bool CheckButtonPressed(void* record) {
    const ButtonState* state = static_cast<const ButtonState*>(record);
    return IsDown(state->m_current, state->m_flip) && !IsDown(state->m_previous, state->m_flip);
}

/** CheckButtonReleased @ 0x821E0068 | size: 0x70 */
bool CheckButtonReleased(void* record) {
    const ButtonState* state = static_cast<const ButtonState*>(record);
    return !IsDown(state->m_current, state->m_flip) && IsDown(state->m_previous, state->m_flip);
}

/** ButtonState::GetAxis @ 0x821E00D8 | size: 0x60 (was game_00D8) */
float ButtonState::GetAxis() const {
    const float value = (static_cast<float>(m_current ^ m_flip) - 127.5f) * 0.007843138f;   // 1 / 127.5
    if (value < -1.0f)
        return -1.0f;
    return value > 1.0f ? 1.0f : value;
}
