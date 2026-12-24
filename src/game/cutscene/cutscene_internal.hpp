/**
 * cutscene_internal.hpp — declarations shared by the cut scene files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/data/gd_shot_data.hpp"
#include "game/data/xml_node_types.hpp"
#include "game/random_order.hpp"

extern "C" void rage_DebugLog(const char* format, ...);            // @ 0x8240E6D0, no-op in the shipped game

extern void* g_pShotDataMgr;            // @ 0x8271A314  gdShotDataMgr
extern int32_t g_cutSceneShotSetIndex;  // @ 0x825C46C4  which shot set is "CutScene"; -1 until it is found

/** The shots cut scenes choose from. */
inline gdShotSet* GetCutSceneShotSet() {
    return static_cast<const gdShotDataMgr*>(g_pShotDataMgr)->m_shotSets[g_cutSceneShotSetIndex];
}
