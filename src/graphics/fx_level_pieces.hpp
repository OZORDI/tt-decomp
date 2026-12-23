/**
 * fx_level_pieces.hpp — the parts of the current level that can be seen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/level/lvl_level.hpp"
#include "game/level/lvl_level_mgr.hpp"
#include "game/pong_drawable.hpp"
#include "physics/ph_update_object.hpp"
#include "rage/game_loop_types.h"

extern gameLoop* g_pShell;    // @ 0x825EAB30

/** Calls function(pongDrawable&) for each piece of the current level that is visible. Expanded inline in the original. */
template <class Function>
void ForEachVisiblePiece(Function function) {
    const lvlLevelMgr& levels = *static_cast<const lvlLevelMgr*>(g_pLevelMgr);
    const lvlLevel* const pLevel = g_pShell->m_bClearColor ? levels.m_pFrontEndLevel : levels.m_pLevel;
    if (pLevel == nullptr) {
        return;
    }
    for (int i = 0; i < pLevel->m_pieceCount; ++i) {
        constexpr int kIsVisible = 34;
        lvlLevelPiece* const pPiece = pLevel->m_pPieces[i];
        if (phGuestVCall<kIsVisible, bool>(pPiece)) {
            function(*phGuestPtr<pongDrawable>(phGuestPtr<phDemoObject>(pPiece->m_pObject)->m_pDrawable));
        }
    }
}
