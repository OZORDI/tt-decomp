/**
 * singles_match_end.cpp — the states of a match after a game and after the match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "singles_match_states.hpp"
#include "game/ball/pong_ball.hpp"

#include <algorithm>

#include "game/data/gd_save_values.hpp"
#include "game/data/gd_unlock_group.hpp"
#include "game/data/gd_unlock_mgr.hpp"
#include "game/dialog/dialog_manager.hpp"
#include "game/misc/pong_save_file.hpp"
#include "game/pong_controls.hpp"
#include "pong_ladder.hpp"
#include "pong_overlays.hpp"
#include "rage/game_loop_types.h"
#include "rage/time_manager.hpp"
#include "ui/hud_match.hpp"
#include "game/match/event_targets.hpp"
#include "game/match/pong_message.hpp"
#include "game/screen_transition.hpp"
#include "game/cutscene/cutscene_manager.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/pong_shell.hpp"


using namespace matchLogic;

namespace {

bool IsLastTournamentMatch() {
    return g_pTournamentData->m_currentMatch == g_pTournamentData->m_matchCount - 1;
}

}  // namespace

// ── statePostGame ───────────────────────────────────────────────────────────

/** Expanded inline in the original. */
void gmLogicSinglesMatch::statePostGame::SaveTournament() {
    const int32_t controller = g_pInputDataMgr->m_playerControllers[0];
    if (IsTournamentMatchWon()) {
        if (IsLastTournamentMatch()) {
            g_pTourneySaveData->Clear(controller);
        } else {
            g_pTourneySaveData->Store(controller);
        }
    } else if (g_pTourneySaveData->m_values[controller].m_bCanStore) {
        g_pTourneySaveData->m_values[controller].m_elapsedTime = g_pGameData->m_tournamentTime;
    }
}

/** Expanded inline in the original. */
void gmLogicSinglesMatch::statePostGame::SaveProfiles() {
    for (int player = 0; player < gdGameData::kMaxPlayers; ++player) {
        if (g_pGameData->m_controlModes[player] != gdGameData::CONTROL_HUMAN) {
            continue;
        }
        const int32_t controller = g_pInputDataMgr->m_playerControllers[player];
        const bool isImportant = IsTournament() || g_pUnlockMgr->GetUpdateCount(controller) > 0;
        g_pSaveFile->SetRequest(controller, isImportant ? pongSaveFile::REQUEST_SAVE
                                                        : pongSaveFile::REQUEST_SAVE_IF_LOADED);
    }
}

/** gmLogicSinglesMatch::statePostGame::onEnterState @ 0x8210B988 | size: 0x250 */
void gmLogicSinglesMatch::statePostGame::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    m_isFinished = false;
    m_isUnlockShown = false;
    g_pGameData->m_bPauseAllowed = false;
    rage_DebugLog("Elapsed Match Rally Time: %f", g_pGameData->m_matchTime);
    rage_DebugLog("Elapsed Circuit Rally Time: %f", g_pGameData->m_tournamentTime);
    if (GetScore()->IsMatchOver()) {
        if (GetScore()->m_matchWinner == MatchData::kNoWinner) {
            GetScore()->EndGame();
        }
        if (IsTournament()) {
            SaveTournament();
        }
        if (!g_pGameData->IsOnlineMatch()) {
            SaveProfiles();
        }
    }
    Send(msgUI::kPostGameUIBegin, kEventSendNow);
    if (!g_pCutScenePlayer->m_isPlaying) {
        Send(msgCS::kPlayCSPostGameUI, kEventSendNow);
    }
}

/** gmLogicSinglesMatch::statePostGame::onUpdate @ 0x8210BBD8 | size: 0x98 */
void gmLogicSinglesMatch::statePostGame::onUpdate() {
    const bool isUnlockDone = !m_isUnlockShown || g_pUnlockContext->m_bFinished;
    const bool isSaved = !g_pSaveFile->HasWork();
    if (m_isFinished && isUnlockDone && isSaved) {
        Leave();
    }
}

/** gmLogicSinglesMatch::statePostGame::OnMessage @ 0x8210BC70 | size: 0xB0 */
void gmLogicSinglesMatch::statePostGame::OnMessage(const pongMessage* message) {
    if (message->m_id != msgUI::kPostGameUIEnd) {
        return;
    }
    m_isFinished = true;
    int32_t controller;
    message->ReadArguments("i", &controller);
    if (controller >= 0 && controller < 4) {
        rage_DebugLog("Pushing Unlock Context for user %d", controller);
        g_pUnlockContext->Show(controller);
        GetContextManager()->Push(g_pUnlockContext);
        m_isUnlockShown = true;
    }
}

/** gmLogicSinglesMatch::statePostGame::Leave @ 0x8210BD58 | size: 0x138 */
void gmLogicSinglesMatch::statePostGame::Leave() {
    if (GetScore()->IsMatchOver()) {
        SetNextState(IsTournamentMatchWon() && g_pTournamentData->IsTourneyFinal() ? kPostTourneyMovie
                                                                                   : kUnlockDialog);
        return;
    }
    Send(msgGame::kGameComplete, kEventSendNow);
    Send(msgCS::kEndCurCutScene, kEventSendNow, 1);
    Send(msgGame::kSwitchSides, kEventSendNow);
    SetNextState(kPostPostGame);
}

/** gmLogicSinglesMatch::statePostGame::Abort @ 0x8210BE90 | size: 0x48 */
void gmLogicSinglesMatch::statePostGame::Abort() {
    if (m_isUnlockShown) {
        g_pUnlockContext->Finish();
        m_isUnlockShown = false;
    }
}

// ── from the last game to the results of the match ──────────────────────────

/** gmLogicSinglesMatch::statePostPostGame::onEnterState @ 0x8210BED8 | size: 0xC0 */
void gmLogicSinglesMatch::statePostPostGame::onEnterState(int /*previousState*/) {
    constexpr float kExtraTime = 0.25f;         // a writable global @ 0x825C8080
    stateBase::onEnterState(0);
    if (m_pLogic->m_isPeerGone) {
        m_pLogic->AskAboutPeer(kUnlockDialog);
    } else if (GetClient() != nullptr) {
        Sync(kPostPostGame, kExtraTime);
    } else {
        SetNextState(kPreGame);
    }
}

/** gmLogicSinglesMatch::statePostPostGame::onUpdate @ 0x8210BF98 | size: 0x68 */
void gmLogicSinglesMatch::statePostPostGame::onUpdate() {
    if (GetClient() == nullptr || !GetClient()->IsSyncing()) {
        SetNextState(kPreGame);
    }
}

/** gmLogicSinglesMatch::statePostTourneyMovie::onEnterState @ 0x8210C048 | size: 0x58 */
void gmLogicSinglesMatch::statePostTourneyMovie::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    g_pGameData->m_bPauseAllowed = false;
    SetNextState(kUnlockDialog);
}

/** gmLogicSinglesMatch::statePostTourneyMovie::OnMessage @ 0x8210C0A0 | size: 0x88 */
void gmLogicSinglesMatch::statePostTourneyMovie::OnMessage(const pongMessage* message) {
    if (message->m_id == msgUI::kPostTourneyUIEnd) {
        if (!g_pGameData->IsOnlineMatch()) {
            --g_pShell->m_nPendingUpdates;
        }
        SetNextState(kUnlockDialog);
    }
}

/** gmLogicSinglesMatch::stateUnlockDialog::onEnterState @ 0x8210C150 | size: 0x48 */
void gmLogicSinglesMatch::stateUnlockDialog::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    SetNextState(kSaveDialog);
}

/** gmLogicSinglesMatch::stateUnlockDialog::onUpdate @ 0x8210C198 | size: 0xE0 */
void gmLogicSinglesMatch::stateUnlockDialog::onUpdate() {
    if (!m_isUsed) {
        return;
    }
    switch (m_step) {
    case kWaitForGame:
        if (g_pShell->m_currentState == GAME_STATE_GAME) {
            g_pUnlockContext->Show(g_pDialogManager->m_controller);
            GetContextManager()->RequestPush(g_pUnlockContext);
            m_step = kShown;
        }
        break;
    case kShown:
        if (g_pUnlockContext->m_bFinished) {
            SetNextState(kSaveDialog);
        }
        break;
    default:
        SetNextState(kSaveDialog);
        break;
    }
}

/** gmLogicSinglesMatch::stateSaveDialog::onEnterState @ 0x8210C2A0 | size: 0x48 */
void gmLogicSinglesMatch::stateSaveDialog::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    SetNextState(kPostMatch);
}

/** gmLogicSinglesMatch::stateSaveDialog::onUpdate @ 0x8210C2E8 | size: 0x58 */
void gmLogicSinglesMatch::stateSaveDialog::onUpdate() {
    if (!g_pSaveFile->HasWork()) {
        SetNextState(kPostMatch);
    }
}

// ── statePostMatch ──────────────────────────────────────────────────────────

/** gmLogicSinglesMatch::statePostMatch::onEnterState @ 0x8210C368 | size: 0x1C8 */
void gmLogicSinglesMatch::statePostMatch::onEnterState(int /*previousState*/) {
    constexpr int32_t kQuitOnline = 4, kQuitOffline = 1;

    stateBase::onEnterState(0);
    m_isFinished = false;
    m_isLeaving = false;
    const bool isOnline = g_pGameData->m_gameType == gdGameData::GAME_NET_EXHIBITION ||
                          g_pGameData->m_gameType == gdGameData::GAME_NET_TOURNAMENT;
    Send(msgGame::kEnterPostMatch, kEventSendNow);
    g_pGameData->m_bShowRematchMenu = !isOnline && !IsTournamentMatchWon();
    g_pGameData->m_bRematchChosen = false;
    g_pGameData->m_quitReason = isOnline ? kQuitOnline : kQuitOffline;
    g_pGameData->m_bPauseAllowed = false;
    Send(msgUI::kPostMatchUIBegin, kEventSendNow);
    if (!g_pCutScenePlayer->m_isPlaying) {
        Send(msgCS::kPlayCSPostMatchUI, kEventSendNow);
    }
    for (pongBallHit& shot : g_playerShots) {
        shot.m_hit.m_isLockingEnabled = false;
        shot.m_hit.m_isLocked = true;
    }
}

/** gmLogicSinglesMatch::statePostMatch::onUpdate @ 0x8210C530 | size: 0x28 */
void gmLogicSinglesMatch::statePostMatch::onUpdate() {
    if (m_isLeaving) {
        Leave();
    } else if (m_isFinished) {
        StartLeaving();
    }
}

/** gmLogicSinglesMatch::statePostMatch::OnMessage @ 0x8210C558 | size: 0x30 */
void gmLogicSinglesMatch::statePostMatch::OnMessage(const pongMessage* message) {
    if (message->m_id == msgUI::kPostMatchUIEnd) {
        m_isFinished = true;
    }
}

/** gmLogicSinglesMatch::statePostMatch::StartLeaving @ 0x8210C738 | size: 0x138 */
void gmLogicSinglesMatch::statePostMatch::StartLeaving() {
    if (m_isLeaving) {
        return;
    }
    const bool isTournamentWon = IsTournamentMatchWon() && IsLastTournamentMatch();
    if (!isTournamentWon && !g_pScreenTransitions->IsRunning()) {
        CrossFade();
    }
    m_isLeaving = true;
}

/** gmLogicSinglesMatch::statePostMatch::Leave @ 0x8210C5B0 | size: 0x188 */
void gmLogicSinglesMatch::statePostMatch::Leave() {
    const int32_t winner = GetScore()->m_matchWinner;
    g_pGameData->m_bCanResume = false;
    g_pGameData->m_bMatchRestarted = false;
    if (g_pGameData->m_gameType == gdGameData::GAME_NET_TOURNAMENT) {
        Send(msgGame::kMatchComplete, kEventSendNow, winner);
        return;
    }
    if (IsTournamentMatchWon()) {
        if (IsLastTournamentMatch()) {
            SetNextState(kPostTourney);
        } else {
            ++g_pTournamentData->m_currentMatch;
            Send(msgGame::kMatchComplete, kEventSendNow, winner);
        }
        return;
    }
    Send(msgGame::kMatchComplete, kEventSendNow, winner);
    if (g_pGameData->m_bRematchChosen) {
        // The players change sides for another match.
        g_pGameData->m_bFarSideAtStart[0] = !g_pGameData->m_bFarSideAtStart[0];
        g_pGameData->m_bFarSideAtStart[1] = !g_pGameData->m_bFarSideAtStart[1];
        g_pGameData->m_bRestartMatch = true;
    }
}

// ── statePostTourney ────────────────────────────────────────────────────────

/** gmLogicSinglesMatch::statePostTourney::onEnterState @ 0x8210C870 | size: 0x88 */
void gmLogicSinglesMatch::statePostTourney::onEnterState(int /*previousState*/) {
    stateBase::onEnterState(0);
    m_isDialogShown = false;
    m_isFinished = false;
    if (g_pGameData->IsOnlineMatch()) {
        Finish();
    } else {
        m_time = 0.0f;
        m_duration = 3.0f;                      // a writable global @ 0x825C2EA0
    }
}

/** gmLogicSinglesMatch::statePostTourney::onUpdate @ 0x8210C8F8 | size: 0x1B0 */
void gmLogicSinglesMatch::statePostTourney::onUpdate() {
    constexpr int32_t kDialogType = 1, kDialogId = 0x96, kPromptText = 3;

    if (m_isFinished) {
        return;
    }
    hudHUD* const pHud = g_pMatchHud;
    m_time = std::clamp(g_timeManager.m_realFrameTime + m_time, 0.0f, m_duration);
    const float brightness = 1.0f - m_time / m_duration;
    const bool isLocked = pHud->LockFlash();
    pHud->m_backgroundBrightness = brightness;
    if (isLocked) {
        pHud->UnlockFlash();
    }
    if (!(brightness <= 0.0f) || m_isDialogShown) {
        return;
    }

    const int32_t controller = g_pInputDataMgr->m_playerControllers[0];
    const gdUnlockItemData* const pItem = g_pUnlockMgr->GetGroup(GROUP_GAME_MODES)->FindItem("allstar");
    const gdUnlockItemData::State& state = pItem->m_states[controller];
    if (state.m_bLocked || !state.m_bNew) {
        Finish();
        return;
    }
    dialogRequest request;
    request.m_type = kDialogType;
    request.m_dialogId = kDialogId;
    request.m_promptText = kPromptText;
    request.m_controller = controller;
    g_pDialogManager->Add(request, true, nullptr);
    g_pDialogManager->EnterDialogState();
    m_isDialogShown = true;
}

/** gmLogicSinglesMatch::statePostTourney::Abort @ 0x8210CAE0 | size: 0x18 */
void gmLogicSinglesMatch::statePostTourney::Abort() {
    m_isDialogShown = false;
    m_isFinished = true;
}

/** gmLogicSinglesMatch::statePostTourney::OnMessage @ 0x8210CAA8 | size: 0x38 */
void gmLogicSinglesMatch::statePostTourney::OnMessage(const pongMessage* message) {
    if (message->m_id == msgGame::kExitDialog && m_isDialogShown) {
        Finish();
    }
}

/** gmLogicSinglesMatch::statePostTourney::Finish @ 0x8210CB10 | size: 0x78 */
void gmLogicSinglesMatch::statePostTourney::Finish() {
    if (!m_isFinished) {
        m_isDialogShown = false;
        Send(msgCS::kEndCurCutScene, kEventSendNow, 1);
        Send(msgGame::kTourneyComplete, kEventSendNow);
        m_isFinished = true;
    }
}
