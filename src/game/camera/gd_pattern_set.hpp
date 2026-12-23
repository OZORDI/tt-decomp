/**
 * gd_pattern_set.hpp — Named event patterns that select a replay camera
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#pragma once

#include <cstdint>

#include "pong_camera_conditions.hpp"

/** A callback object. Nothing calls the ones of the patterns. */
struct gdPatternCallback {
    void (*m_pfnFunction)();                             // +0x00
    uint32_t m_unk04;                                    // +0x04
    uint32_t m_unk08;                                    // +0x08
    void (*m_pfnInvoke)(gdPatternCallback* pCallback);   // +0x0C
};

/** One condition of a pattern. */
struct gdPatternCondition {
    CameraConditionFn* m_pCondition;  // +0x00
    void (*m_pUnk04)();               // +0x04  a function that does nothing (0x8240E6D0)
    gdPatternCallback  m_callback;    // +0x08  by default it calls the same function
};

/** gdPatternSet — vtable @ 0x8204911C. A pattern: conditions that are tested against the events of the match. */
class gdPatternSet {
public:
    /** What the pattern waits for in the view of the camera. */
    enum ViewEvent : uint32_t {
        kNoViewEvent = 0,
        kEnteringView = 1,
        kExitingView = 2,
    };

    gdPatternSet(const char* pName, bool needsAll, ViewEvent viewEvent)
        : m_pName(pName), m_needsAll(needsAll), m_viewEvent(viewEvent) {}
    virtual ~gdPatternSet() = default;                // [0] @ 0x821F9920, body 0x821F9970

    void AddCondition(gdPatternCondition condition);  // @ 0x821F99D0

    /** Whether the conditions are met. The conditions move the time of the query. @ 0x821F9A28 */
    bool Test(EventQuery* pQuery, gdTimeline* pTimeline) const;

    static constexpr float kNoOffset = 99999.0f;      // @ 0x82079B4C

    /** An array that grows by 16. */
    struct ConditionArray {
        gdPatternCondition* m_pItems = nullptr;       // +0x00
        uint16_t            m_count = 0;              // +0x04
        uint16_t            m_capacity = 0;           // +0x06

        ~ConditionArray() { delete[] m_pItems; }

        /** Adds a condition for the caller to fill in. @ 0x8220B9B0 */
        gdPatternCondition* Append();
    };

    ConditionArray      m_conditions;                 // +0x04
    float               m_defaultOffset = 0.0f;       // +0x0C  how far ahead of the query the test starts
    float               m_offset = kNoOffset;         // +0x10  replaces the default; the camera transition sets it
    float               m_param = 0.0f;               // +0x14  third argument of the conditions
    float               m_tolerance = 0.0f;           // +0x18  fourth argument of the conditions
    const char*         m_pName;                      // +0x1C
    bool                m_needsAll;                   // +0x20  false if one condition is enough
    ViewEvent           m_viewEvent;                  // +0x24

private:
    float GetOffset() const { return m_offset < kNoOffset ? m_offset : m_defaultOffset; }
};

/** gdPatternBank — vtable @ 0x8203D22C, all the patterns. */
class gdPatternBank {
public:
    virtual ~gdPatternBank();                         // [0] @ 0x821CAD70, body 0x821F9CD8

    /** Adds a pattern without conditions. The float is not used. @ 0x821F9DE8 */
    gdPatternSet* AddPatternSet(const char* pName, float unused, bool needsAll, gdPatternSet::ViewEvent viewEvent);

    /** The pattern with this name, with its own offset, or null. @ 0x8220B928 */
    gdPatternSet* Find(const char* pName) const;

    // An array that grows by 16. The original is 8 bytes.
    gdPatternSet** m_ppSets = nullptr;                // +0x04
    uint16_t       m_setCount = 0;                    // +0x08
    uint16_t       m_setCapacity = 0;                 // +0x0A
};

/** A condition whose callback does nothing. @ 0x821F3498 */
gdPatternCondition MakePatternCondition(CameraConditionFn* pCondition);

// The game data manager calls these to fill the bank.
void AddPointPatterns(gdPatternBank* pBank);          // @ 0x821F9EA8
void AddShotPatterns(gdPatternBank* pBank);           // @ 0x821FD648
void AddCounterPatterns(gdPatternBank* pBank);        // @ 0x822024A0
void AddViewPatterns(gdPatternBank* pBank);           // @ 0x82206D60
