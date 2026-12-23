/**
 * pong_level_view.hpp — What drawing reads from the data of the current level
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/data/gd_level_data.hpp"
#include "game/level/lvl_level_mgr.hpp"
#include "game/pong_shell.hpp"
#include "graphics/grc_state.hpp"

extern void* g_pShell;               // @ 0x825EAB30  pongShell


/** The level behind the menus is shown, and not that of the match. */
inline bool pongShowsFrontEndLevel() {
    return static_cast<const pongShell*>(g_pShell)->m_bClearColor;
}

/** Number of the level that is shown; negative = none. */
inline int32_t pongGetCurrentLevelIndex() {
    return pongShowsFrontEndLevel() ? g_pLevelDataManager->m_frontEndLevel
                                    : static_cast<const lvlLevelMgr*>(g_pLevelMgr)->m_currentLevel;
}

/** The level that is shown, or null. */
inline gdLevelData* pongGetCurrentLevel() {
    const int32_t level = pongGetCurrentLevelIndex();
    return level >= 0 ? g_pLevelDataManager->GetLevel(level) : nullptr;
}

/** Gives the ambient light of a light group to the shaders. @ 0x820FFF78 */
void pongLevel_SetAmbientCube(int group);
