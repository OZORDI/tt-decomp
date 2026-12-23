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

    /** The current sample as an axis, -1 to 1. @ 0x821E00D8 */
    float GetAxis() const;
};

/** Eight entries of a controller, see plrSwingLogic::CheckItzButtons. */
struct ControllerUnk324 {
    struct Entry {
        uint8_t  m_unk00[12];
        uint32_t m_flags;       // +0x0C
    };
    uint8_t m_unk00[0x10];      // +0x00
    Entry   m_entries[8];       // +0x10
};

/** Record of one controller, 0x328 bytes in the original. */
struct ControllerRecord {
    uint8_t m_unk000[4];            // +0x000
    uint8_t m_bMirrorStick1A;       // +0x004  remaps codes 0x22..0x29, see RemapButton
    uint8_t m_bMirrorStick1B;       // +0x005
    uint8_t m_bMirrorStick2A;       // +0x006  remaps codes 0x2A..0x31
    uint8_t m_bMirrorStick2B;       // +0x007
    uint32_t m_layout;              // +0x008  0 to 5, use of the buttons, see gdProfileOptionsValues
    uint8_t m_unk00C[8];            // +0x00C
    int32_t m_bindingCount;         // +0x014
    uint8_t m_unk018[4];            // +0x018
    int32_t m_bindingSources[64];   // +0x01C
    uint32_t m_bindingCodes[64];    // +0x11C
    ButtonState* m_pBindingButtons[64];  // +0x21C
    ButtonState* m_pButtons;        // +0x31C
    uint8_t m_unk320[4];            // +0x320
    ControllerUnk324* m_pUnk324;    // +0x324

    int RemapButton(int button) const;      // @ 0x821E0270
    bool IsButtonDown(int button) const;    // @ 0x821E04B0
    void ApplyLayout(uint8_t side, uint8_t setting);    // @ 0x821E05A8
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
