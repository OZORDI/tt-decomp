/**
 * gd_options_data.hpp — options of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Only the members whose use is known are named.
 */
#pragma once

#include <cstdint>

/** What the options screens change.  [vtable @ 0x8204A588] */
struct gdOptionsValues {
    void* m_pVtable;            // +0x00
    int32_t m_difficulty;       // +0x04  xmlNodeStructDifficulty: 0 easy .. 3 all-star
    int32_t m_unk08[3];         // +0x08
    int32_t m_musicTrack;       // +0x14
    int32_t m_volumes[5];       // +0x18
    int32_t m_language;         // +0x2C
    int32_t m_unk30;            // +0x30
    bool m_bHelpTips;           // +0x34
    bool m_unk35;               // +0x35
    int32_t m_unk38[2];         // +0x38
};

/** rage::atSingleton<gdOptionsData>, object at *0x8271A364  [vtable @ 0x8204A594] */
struct gdOptionsData {
    void* m_pVtable;            // +0x00
    void* m_pSinkVtable;        // +0x04
    gdOptionsValues m_values;   // +0x08
};

extern gdOptionsData* g_pOptionsData;   // @ 0x8271A364
