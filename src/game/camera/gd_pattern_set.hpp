/**
 * gd_pattern_set.hpp — Named event patterns that select a replay camera
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#pragma once

#include <cstdint>

/** One condition of a pattern. The four functions that build the patterns fill in m_function. */
struct gdPatternCondition {
    uint32_t m_function;     // +0x00  guest address, see pong_camera_conditions.hpp
    uint32_t m_unk04;        // +0x04  guest address of a function that does nothing (0x8240E6D0)
    uint32_t m_callback[4];  // +0x08  a callback object; by default it calls the same function
};
static_assert(sizeof(gdPatternCondition) == 24, "gdPatternCondition size");

/**
 * gdPatternSet — vtable @ 0x8204911C.
 *
 * The conditions have to be met one after the other. 0x821F9A28 tests them.
 */
class gdPatternSet {
public:
    gdPatternSet(const char* pName, bool unk20, uint32_t unk24)
        : m_pName(pName), m_unk20(unk20), m_unk24(unk24) {}
    virtual ~gdPatternSet();                                  // [0] @ 0x821F9920, body 0x821F9970

    void AddCondition(gdPatternCondition condition);          // @ 0x821F99D0

    // An array that grows by 16. The original is 8 bytes.
    gdPatternCondition* m_pConditions = nullptr;  // +0x04
    uint16_t            m_conditionCount = 0;     // +0x08
    uint16_t            m_conditionCapacity = 0;  // +0x0A
    float               m_unk0C = 0.0f;           // +0x0C
    float               m_unk10 = 99999.0f;       // +0x10  this and the next two are set by the camera transition
    float               m_unk14 = 0.0f;           // +0x14
    float               m_unk18 = 0.0f;           // +0x18
    const char*         m_pName;                  // +0x1C
    bool                m_unk20;                  // +0x20
    uint32_t            m_unk24;                  // +0x24

private:
    gdPatternCondition* AppendCondition();        // @ 0x8220B9B0
};

/** What owns the sets. Only the array is known. */
struct gdPatternSetOwner {
    uint32_t       m_unk00;
    gdPatternSet** m_ppSets;    // +0x04
    uint16_t       m_count;     // +0x08
    uint16_t       m_capacity;  // +0x0A

    /** Adds a set without conditions. The float is not used. @ 0x821F9DE8 */
    gdPatternSet* AddPatternSet(const char* pName, float unused, bool unk20, uint32_t unk24);
};

/** A condition whose callback does nothing. @ 0x821F3498 */
gdPatternCondition MakePatternCondition(uint32_t function);
