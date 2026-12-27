/**
 * host_play.cpp — whether a person can play now
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The rules of a match and of the training are state machines, and their states tell it: from
 * the moment before a serve until the ball is lost. The machine of the whole program tells of the pause menu and dialogs.
 * The scenes between two points (pongInlineCinematics) are no help: one also runs while the ball is thrown up for a serve.
 */
#include "host_play.hpp"

#include "game/camera/replay_data.hpp"
#include "game/match/gm_logic.hpp"
#include "game/match/pong_context.hpp"
#include "game/match/singles_match.hpp"
#include "game/match/swing_practice.hpp"
#include "game/player/pong_player_internal.hpp"
#include "game/screen_transition.hpp"

namespace {

bool IsPointRunning() {
    const int state = g_pGameLogic->m_currentState;
    if (g_gameLogicType == GAME_LOGIC_MATCH) {
        return state >= gmLogicSinglesMatch::kPreServe && state <= gmLogicSinglesMatch::kReturnHit;
    }
    // Between two balls of a drill the player goes on.
    return g_gameLogicType == GAME_LOGIC_TRAINING && state >= gmLogicSwingPractice::kAim;
}

bool IsTransition() {
    return g_pScreenTransitions != nullptr && g_pScreenTransitions->IsRunning();
}

bool IsReplay() {
    return g_pReplayMgr != nullptr && g_pReplayMgr->m_state == gdReplayMgr::kPlaying;
}

}  // namespace

hostPlay_State hostPlay_Get(int controller) {
    hostPlay_State found;
    if (g_pGameLogic == nullptr || GameShell() == nullptr || GameShell()->m_currentState != GAME_STATE_GAME ||
        !GameShell()->m_bInMatch || IsReplay()) {
        return found;
    }
    found.m_isDrill = g_gameLogicType == GAME_LOGIC_TRAINING && IsPointRunning();
    found.m_isCut = IsTransition() && !found.m_isDrill;
    if (IsTransition() || !IsPointRunning()) {
        return found;
    }
    for (int slot = 0; slot < 2; ++slot) {
        const pongPlayer* const pPlayer = plrPlayerMgr::GetPlayer(slot);
        if (pPlayer != nullptr && MatchSlots()->m_controlModes[slot] == gdGameData::CONTROL_HUMAN &&
            PlayerRecordIndex(slot) == controller) {
            found.m_isRunning = true;
            found.m_focusMeter = pPlayer->m_swingLogic.m_focusMeter.m_value * 0.001f;
            found.m_isOnFire = pPlayer->m_swingLogic.m_isOnFire != 0;
        }
    }
    return found;
}
