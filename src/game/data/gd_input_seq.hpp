/**
 * gd_input_seq.hpp — series of buttons that turn something on: "in the zone" and the cheats
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "platform/layout.h"
#include "rage/data/dat_base.hpp"

/** One button of a series. */
struct gdInputSeqStep {
    float   m_minSeconds;       // +0x00  since the step before; any button of the range earlier than this starts again
    float   m_maxSeconds;       // +0x04  after this it starts again; both have to be from 0 to 1
    int32_t m_button;           // +0x08  index into gdInputData::m_pButtons
};

/** What the program itself holds of a series. 0x18 bytes in the original. */
struct gdInputSeqDef {
    const char* m_pName;        // +0x00
    bool        m_isEnabled;    // +0x04
    int32_t     m_firstButton;  // +0x08
    int32_t     m_lastButton;   // +0x0C
    int32_t     m_stepCount;    // +0x10
    const gdInputSeqStep* m_pSteps;     // +0x14
};

/** A series of buttons [vtable @ 0x82049890]. 0x1C bytes in the original. */
class gdInputSeq : public rage::datBase {
public:
    enum { kSequenceCount = 20 };

    ~gdInputSeq() override {}           // [0]  @ 0x8220D260, for arrays too

    /** The first `count` sequences of the game. @ 0x8220D158 */
    static gdInputSeq* CreateArray(int32_t count);
    /** Takes over a definition. A timeout outside of its limits turns the sequence off. @ 0x8220D318 */
    void Set(const gdInputSeqDef& def);

    const char* m_pName = nullptr;      // +0x04
    bool        m_isEnabled = false;    // +0x08
    bool        m_isValid = false;      // +0x09  all timeouts are within their limits
    int32_t     m_firstButton = 0;      // +0x0C  the range of gdInputData::m_pButtons that is looked at
    int32_t     m_lastButton = 0;       // +0x10
    int32_t     m_stepCount = 0;        // +0x14
    const gdInputSeqStep* m_pSteps = nullptr;   // +0x18
};
TT_ASSERT_SIZE(gdInputSeq, 0x1C);

extern const gdInputSeqDef g_inputSequences[gdInputSeq::kSequenceCount];    // @ 0x825C87F8
