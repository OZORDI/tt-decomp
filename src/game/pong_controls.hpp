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

/** Series of buttons that are looked for on a controller, see player_mgr.cpp. The first eight are for the zone. */
struct ControllerUnk324 {
    enum { kMaxEntries = 32, ENTERED = 8 };
    struct Entry {
        uint8_t  m_unk00[12];
        uint32_t m_flags;       // +0x0C
    };
    uint8_t m_unk00[0x10];      // +0x00
    Entry   m_entries[kMaxEntries];     // +0x10
};

/** The meaning of the source numbers is not established: 6 goes with one bit, 8 and 9 with a number. */
struct ButtonBinding {
    int32_t  m_source;
    uint32_t m_code;
    int32_t  m_button;      // index into ControllerRecord::m_pButtons, -1 ends the list
};
enum { kButtonLayoutCount = 6 };
extern const ButtonBinding g_buttonLayouts[kButtonLayoutCount][65];     // @ 0x825C6298, 0x310 bytes each

/** Record of one controller, 0x328 bytes in the original. */
struct ControllerRecord {
    uint8_t m_unk000[4];            // +0x000
    uint8_t m_bMirrorStick1A;       // +0x004  remaps codes 0x22..0x29, see RemapButton
    uint8_t m_bMirrorStick1B;       // +0x005
    uint8_t m_bMirrorStick2A;       // +0x006  remaps codes 0x2A..0x31
    uint8_t m_bMirrorStick2B;       // +0x007
    uint32_t m_layout;              // +0x008  0 to 5, use of the buttons, see gdProfileOptionsValues
    uint8_t m_unk00C[4];            // +0x00C
    /** Something with a time at +0x08 that the training sets to that of the match when the ball is served. */
    struct Unknown010 {
        uint8_t m_unk00[8];         // +0x00
        float m_time;               // +0x08
    };
    Unknown010* m_pUnk010;          // +0x010  may be null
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
    /** Makes the list of bindings from a layout. Expanded inline in the original. */
    void SetBindings(int layout);
    void ApplyLayout(uint8_t side, uint8_t setting);    // @ 0x821E05A8
};

inline void ControllerRecord::SetBindings(int layout) {
    m_bindingCount = 0;
    for (const ButtonBinding* binding = g_buttonLayouts[layout]; binding->m_button != -1; ++binding) {
        const int32_t index = m_bindingCount;
        m_bindingSources[index] = binding->m_source;
        m_bindingCodes[index] = binding->m_code | 0xFF000000u;
        m_pBindingButtons[index] = m_pButtons + binding->m_button;
        ++m_bindingCount;
    }
}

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
