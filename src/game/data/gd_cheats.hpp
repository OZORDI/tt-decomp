/**
 * gd_cheats.hpp — the cheats that are entered in the main menu
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "gd_unlock_mgr.hpp"

/** Object at *0x8271A368. It has no members: the states are in g_cheatStates. */
class gdCheatMgr {
public:
    /** Turns those cheats on or off whose buttons have been pressed on a controller. @ 0x821F2C10 */
    void CheckCheats(int controller);
};

extern gdCheatMgr* g_pCheatMgr;                 // @ 0x8271A368
