/**
 * pong_controls.hpp — per-player button records
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * g_pInputDataMgr (0x8271A31C) points to one block with a record for each of
 * the four controllers. Screens and match logic poll buttons through it.
 */
#pragma once

#include <cstdint>

#include "rage/at_array.hpp"

/** One button, 4 bytes. Values above 0x7F count as down, after the XOR with m_flip. */
struct ButtonState {
    uint8_t m_current;      // +0x00
    uint8_t m_previous;     // +0x01
    uint8_t m_stamp;        // +0x02  of the last update, see ioMapper::Update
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

/** An input sequence, 0x1C bytes in the original [vtable @ 0x82049890]. */
struct gdInputSeq {
    void*       m_pVtable;
    const char* m_pName;        // +0x04
    uint8_t     m_unk08[4];     // +0x08
    int32_t     m_minFrames;    // +0x0C  not usable if either is more than the frames per second allow
    int32_t     m_maxFrames;    // +0x10
    uint8_t     m_unk14[8];     // +0x14
};
static_assert(sizeof(void*) != 4 || sizeof(gdInputSeq) == 0x1C, "gdInputSeq size");

/** The sequences that turn on "in the zone"; there are kSetCount sets at *0x8271A390. */
struct ControllerSequenceSet {
    enum { kSetCount = 8 };

    const char* m_pName = nullptr;  // +0x00
    int32_t     m_count = 0;        // +0x04
    gdInputSeq* m_pSequences[32] = {};  // +0x08
};

/** The meaning of the source numbers is not established: 6 goes with one bit, 8 and 9 with a number. */
struct ButtonBinding {
    int32_t  m_source;
    uint32_t m_code;
    int32_t  m_button;      // index into ControllerRecord::m_pButtons, -1 ends the list
};
enum { kButtonLayoutCount = 6 };
extern const ButtonBinding g_buttonLayouts[kButtonLayoutCount][65];     // @ 0x825C6298, 0x310 bytes each

/** gdInputData, the record of one controller  [vtable @ 0x82041468], 0x328 bytes in the original. */
struct ControllerRecord {
    enum { kButtonCount = 58 };

    ControllerRecord();                         //     @ 0x821E0138
    virtual ~ControllerRecord() {               // [0] @ 0x821E01F8 (deleting)
        if (m_buttonCapacity != 0) {
            delete[] m_pButtons;
        }
    }
    ControllerRecord(const ControllerRecord&) = delete;
    ControllerRecord& operator=(const ControllerRecord&) = delete;

    uint8_t m_bMirrorStick1A = 0;   // +0x004  remaps codes 0x22..0x29, see RemapButton
    uint8_t m_bMirrorStick1B = 0;       // +0x005
    uint8_t m_bMirrorStick2A = 0;       // +0x006  remaps codes 0x2A..0x31
    uint8_t m_bMirrorStick2B = 0;       // +0x007
    uint32_t m_layout = 0;          // +0x008  0 to 5, use of the buttons, see gdProfileOptionsValues
    bool m_unk00C = false;          // +0x00C
    /** What this is for is not known: nothing that creates one has been found. */
    struct Unknown010 {
        atArray<atArray<uint32_t>> m_unk00;     // +0x00  freed @ 0x821E0C38
        float m_time;                           // +0x08  set to that of the match when the training serves a ball
    };
    Unknown010* m_pUnk010 = nullptr;    // +0x010  always null
    int32_t m_bindingCount = 0;     // +0x014
    int32_t m_index = 0;            // +0x018  number of the controller
    int32_t m_bindingSources[64];   // +0x01C
    uint32_t m_bindingCodes[64];    // +0x11C
    ButtonState* m_pBindingButtons[64];  // +0x21C
    ButtonState* m_pButtons = nullptr;  // +0x31C
    uint16_t m_buttonCount = 0;     // +0x320
    uint16_t m_buttonCapacity = 0;  // +0x322
    ControllerUnk324* m_pUnk324 = nullptr;  // +0x324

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

/** rage::atSingleton<gdInputDataMgr>, object at *0x8271A31C  [vtable @ 0x8203CE94], 0xCAC bytes */
struct ControllerRecords {
    virtual ~ControllerRecords() {}         // [0] @ 0x821E0A90 (deleting; the records: 0x821E0BA8)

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
