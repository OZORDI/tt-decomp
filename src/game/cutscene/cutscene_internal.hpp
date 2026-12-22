/**
 * cutscene_internal.hpp — declarations shared by the cut scene files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/data/gd_shot_data.hpp"
#include "game/data/xml_tree.hpp"

extern void rage_debugLog(const void* fmt, ...);            // @ 0x8240E6D0, no-op in the shipped game
extern "C" char* rage_strDuplicate(const char* text);       // @ 0x820C29E0
extern "C" void rage_free(void* block);                     // @ 0x820C00C0

extern void* g_pShotDataMgr;            // @ 0x8271A314  gdShotListsView
extern int32_t g_cutSceneShotSetIndex;  // @ 0x825C46C4  which shot set is "CutScene"; -1 until it is found
extern uint32_t g_prngState[2];         // @ 0x825CA2C8  value, carry

/** The shots cut scenes choose from. */
inline gdShotSet* GetCutSceneShotSet() {
    gdNamedShot* const set = static_cast<const gdShotListsView*>(g_pShotDataMgr)->m_ppShotSets[g_cutSceneShotSetIndex];
    return reinterpret_cast<gdShotSet*>(set);
}

/** Next value of the game's random number generator, 31 bits. Expanded inline in the original. */
inline int32_t NextRandom() {
    const uint64_t product = static_cast<uint64_t>(g_prngState[0]) * 0x5CDCFAA7u + g_prngState[1];
    g_prngState[0] = static_cast<uint32_t>(product);
    g_prngState[1] = static_cast<uint32_t>(product >> 32);
    return static_cast<int32_t>(g_prngState[0] & 0x7FFFFFFF);
}

