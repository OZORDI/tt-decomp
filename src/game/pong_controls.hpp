/**
 * pong_controls.hpp — per-player button records
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * g_pInputDataMgr (0x8271A31C) points to one block with a record for each of
 * the four controllers. Screens and match logic poll buttons through it.
 */
#pragma once

#include <cstdint>

/** One button, 4 bytes. Values above 0x7F count as down, after the XOR with m_flip. */
struct ButtonState {
    uint8_t m_current;      // +0x00
    uint8_t m_previous;     // +0x01
    uint8_t m_unk02;        // +0x02
    uint8_t m_flip;         // +0x03  XORed into both samples before the test
};

/** Record of one controller, 0x328 bytes in the original. */
struct ControllerRecord {
    uint8_t m_unk000[4];            // +0x000
    uint8_t m_bMirrorStick1A;       // +0x004  remaps codes 0x22..0x29, see RemapButton
    uint8_t m_bMirrorStick1B;       // +0x005
    uint8_t m_bMirrorStick2A;       // +0x006  remaps codes 0x2A..0x31
    uint8_t m_bMirrorStick2B;       // +0x007
    int32_t m_config;               // +0x008  use of the buttons, see gdProfileOptionsValues
    uint8_t m_unk00C[0x310];        // +0x00C
    ButtonState* m_pButtons;        // +0x31C
    uint8_t m_unk320[8];            // +0x320

    int RemapButton(int button) const;      // @ 0x821E0270
    bool IsButtonDown(int button) const;    // @ 0x821E04B0
};

struct ControllerRecords {
    uint32_t m_unk00;               // +0x00
    union {
        int32_t m_activeIndex;          // +0x04  controller the menus listen to
        int32_t m_playerControllers[2]; // +0x04  controller of each player of a match
    };
    ControllerRecord m_records[4];  // +0x0C
};

// True only on the frame a button goes down. @ 0x821DFFF8
bool CheckButtonPressed(void* record);

// True only on the frame a button comes up. @ 0x821E0068
bool CheckButtonReleased(void* record);
