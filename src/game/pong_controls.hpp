/**
 * pong_controls.hpp — per-player button records
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * g_pInputDataMgr (0x8271A31C) points to one block with a record for each of
 * the four controllers. Screens and match logic poll buttons through it.
 */
#pragma once

#include <cstdint>

#include "game/data/gd_input_seq.hpp"
#include "rage/at_range_array.hpp"
#include "rage/at_array.hpp"
#include "rage/io_mapper.hpp"
#include "rage/net_callback.hpp"

/** One button, 4 bytes. Values above 0x7F count as down, after the XOR with m_flip. */
struct ButtonState {
    uint8_t m_current;      // +0x00
    uint8_t m_previous;     // +0x01
    uint8_t m_stamp;        // +0x02  of the last update, see ioMapper::Update
    uint8_t m_flip;         // +0x03  XORed into both samples before the test

    /** The current sample as an axis, -1 to 1. @ 0x821E00D8 */
    float GetAxis() const;
};

struct ControllerRecord;

/** The sequences that turn on "in the zone"; there are kSetCount sets at *0x8271A390. */
struct ControllerSequenceSet {
    enum { kSetCount = 8 };

    const char* m_pName = nullptr;  // +0x00
    int32_t     m_count = 0;        // +0x04
    gdInputSeq* m_pSequences[32] = {};  // +0x08
};

/** Watches a controller for a set of sequences. 0x21C bytes in the original. */
struct ControllerSequences {
    struct Entry {
        enum Flag : uint32_t {
            ON = 1,
            STARTED = 2,        // follows gdInputSeq::m_isEnabled
            USABLE = 4,         // the controller has the buttons of the sequence
            ENTERED = 8         // in this frame
        };

        void Restart() {
            m_time = 0.0f;
            m_step = 0;
        }
        /** Goes on to the next step or back to the start. @ 0x8220D418 */
        void Update(float seconds, const ControllerRecord& controller, const netCallback& callback);

        uint32_t    m_flags;        // +0x00
        gdInputSeq* m_pSequence;    // +0x04
        float       m_time;         // +0x08  since the last step
        int32_t     m_step;         // +0x0C
    };
    enum { kMaxSequences = 32 };

    ControllerSequences();
    void SetSequences(ControllerSequenceSet* set);
    void Restart();

    bool              m_isOn = true;        // +0x00
    netCallback       m_onEntered;          // +0x04  the event is the sequence
    ControllerRecord* m_pOwner = nullptr;   // +0x14
    ControllerSequenceSet* m_pSet = nullptr;    // +0x18
    Entry             m_entries[kMaxSequences]; // +0x1C  the first eight are for the zone
};
static_assert(sizeof(void*) != 4 || sizeof(ControllerSequences) == 0x21C, "ControllerSequences size");

/** What feeds a button of a record, see rage::ioMapper. */
struct ButtonBinding {
    int32_t  m_source;
    uint32_t m_code;
    int32_t  m_button;      // index into ControllerRecord::m_pButtons, -1 ends the list
};
/** Each layout starts at a multiple of 16 bytes. */
struct alignas(16) ButtonLayout {
    ButtonBinding m_bindings[65];    // +0x000
};
static_assert(sizeof(ButtonLayout) == 0x310, "size of ButtonLayout");
enum { kButtonLayoutCount = 6 };
extern const ButtonLayout g_buttonLayouts[kButtonLayoutCount];     // @ 0x825C6298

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
    bool m_reservedFlag = false;    // +0x00C  purpose unknown
    /** What this is for is not known: nothing that creates one has been found. */
    struct ReservedRecord {
        atArray<atArray<uint32_t>> m_lists;     // +0x00  freed @ 0x821E0C38
        float m_time;                           // +0x08  set to that of the match when the training serves a ball
    };
    ReservedRecord* m_pReservedRecord = nullptr;  // +0x010  always null
    rage::ioMapper m_mapper;            // +0x014
    ButtonState* m_pButtons = nullptr;  // +0x31C
    uint16_t m_buttonCount = 0;     // +0x320
    uint16_t m_buttonCapacity = 0;  // +0x322
    ControllerSequences* m_pSequences = nullptr;    // +0x324

    int RemapButton(int button) const;      // @ 0x821E0270
    bool IsButtonDown(int button) const;    // @ 0x821E04B0
    /** Makes the list of bindings from a layout. Expanded inline in the original. */
    void SetBindings(int layout);
    void ApplyLayout(uint8_t side, uint8_t setting);    // @ 0x821E05A8
};

inline void ControllerRecord::SetBindings(int layout) {
    m_mapper.m_count = 0;
    for (const ButtonBinding* binding = g_buttonLayouts[layout].m_bindings; binding->m_button != -1; ++binding) {
        m_mapper.Add(binding->m_source, binding->m_code, m_pButtons + binding->m_button);
    }
}

/** rage::atSingleton<gdInputDataMgr>, object at *0x8271A31C  [vtable @ 0x8203CE94], 0xCAC bytes */
struct ControllerRecords {
    virtual ~ControllerRecords() {}         // [0] @ 0x821E0A90 (deleting)

    /** Reads the controllers and looks for the sequences. @ 0x821E0B00 */
    void Update();

    union {
        int32_t m_activeIndex;          // +0x04  controller the menus listen to
        int32_t m_playerControllers[2]; // +0x04  controller of each player of a match
    };
    atRangeArray<ControllerRecord, 4> m_records;    // +0x0C  destructor @ 0x821E0BA8
};

extern ControllerRecords* g_pInputDataMgr;      // @ 0x8271A31C

// True only on the frame a button goes down. @ 0x821DFFF8
bool CheckButtonPressed(void* record);

// True only on the frame a button comes up. @ 0x821E0068
bool CheckButtonReleased(void* record);
