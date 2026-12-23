/**
 * gd_input_seq.hpp — series of buttons that turn something on: "in the zone" and the cheats
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/** One button of a series. */
struct gdInputSeqStep {
    float   m_timeouts[2];      // +0x00  usable from 0 to 1; what each of them limits is not known
    int32_t m_button;           // +0x08  index into ControllerRecord::m_pButtons
};

/** What the program itself holds of a series. 0x18 bytes in the original. */
struct gdInputSeqDef {
    const char* m_pName;        // +0x00
    bool        m_isEnabled;    // +0x04
    int32_t     m_minFrames;    // +0x08
    int32_t     m_maxFrames;    // +0x0C
    int32_t     m_stepCount;    // +0x10
    const gdInputSeqStep* m_pSteps;     // +0x14
};

/** A series of buttons [vtable @ 0x82049890]. 0x1C bytes in the original. */
class gdInputSeq {
public:
    enum { kSequenceCount = 20 };

    virtual ~gdInputSeq() {}            // [0]  @ 0x8220D260, for arrays too

    /** The first `count` sequences of the game. @ 0x8220D158 */
    static gdInputSeq* CreateArray(int32_t count);
    /** Takes over a definition. A timeout outside of its limits turns the sequence off. @ 0x8220D318 */
    void Set(const gdInputSeqDef& def);

    const char* m_pName = nullptr;      // +0x04
    bool        m_isEnabled = false;    // +0x08
    bool        m_isValid = false;      // +0x09  all timeouts are within their limits
    int32_t     m_minFrames = 0;        // +0x0C  not usable if either is more than the frames per second allow
    int32_t     m_maxFrames = 0;        // +0x10
    int32_t     m_stepCount = 0;        // +0x14
    const gdInputSeqStep* m_pSteps = nullptr;   // +0x18
};
static_assert(sizeof(void*) != 4 || sizeof(gdInputSeq) == 0x1C, "gdInputSeq size");

extern const gdInputSeqDef g_inputSequences[gdInputSeq::kSequenceCount];    // @ 0x825C87F8
