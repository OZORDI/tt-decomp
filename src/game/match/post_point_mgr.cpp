/**
 * post_point_mgr.cpp — what the game shows after a point
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "post_point_mgr.hpp"

#include "../camera/inline_camera_internal.hpp"
#include "pong_message_ids.hpp"
#include "singles_match.hpp"
#include "game/match/event_targets.hpp"

extern uint32_t g_prngState[2];              // @ 0x825CA2C8  value, carry

void PostGameMessage(int messageId, int targets, int count, void* arguments);    // @ 0x8225E6E0

using namespace inlineCinematicParts;

// ── postPointMgr ────────────────────────────────────────────────────────────

void postPointMgr::ResetAll() {
    m_miniEmote.Reset();
    m_emote.Reset();
    m_replay.Reset();
    m_anticipation.Reset();
}

bool postPointMgr::IsEmoteWanted() {
    return GetIntensity().m_isCutsceneDue && !GetIntensity().m_isServeLet && !AreBothPlayersOnFire();
}

bool postPointMgr::IsWinnerShown() {
    constexpr float kLimit = 2.0f / 3.0f;       // @ 0x825D4164
    return NextRandomFraction(g_prngState) < kLimit;
}

/** postPointMgr::FinishDecisions @ 0x821D6958 | size: 0x150 */
void postPointMgr::FinishDecisions() {
    postPointMgr* pManager;
    bool isEmoteChosen;
    gmLogic* const pLogic = g_pGameLogic;
    if (pLogic->GetType() == GAME_LOGIC_MATCH) {
        static_cast<gmLogicSinglesMatch*>(pLogic)->DecideEmote();
        pManager = g_pPostPointMgr;
        isEmoteChosen = pManager->m_emote.m_isChosen;
    } else {
        pManager = g_pPostPointMgr;
        if (pManager->m_emote.m_isMade) {
            isEmoteChosen = pManager->m_emote.m_isChosen;
        } else {
            rage_DebugLog("[POSTPOINTMGR] Forcing an emote decision");
            pManager->m_emote.Set(false, 0);
            isEmoteChosen = false;
        }
    }

    GetInlineCinematics()->m_miniEmote.Decide();
    const bool isMiniEmoteChosen = pManager->m_miniEmote.m_isChosen;
    if (!pManager->m_replay.m_isMade) {
        pManager->m_replay.Set(false, 0);
    }
    const bool isReplayChosen = pManager->m_replay.m_isChosen;
    if (!pManager->m_anticipation.m_isMade) {
        pManager->m_anticipation.Set(false, 0);
    }
    rage_DebugLog("[POSTPOINTMGR] mini-emote=%d, emote=%d, replay=%d, anticipation subject was=%d", isMiniEmoteChosen,
                  isEmoteChosen, isReplayChosen, pManager->m_anticipation.m_player);
    PostGameMessage(msgGame::kPostPointSequenceDecided, kEventSendNow, 0, nullptr);
}

/** postPointMgr::Process @ 0x821D6AA8 | size: 0x1C8 */
void postPointMgr::Process(const pongMessage* pMessage) {
    switch (pMessage->m_id) {
        case msgGame::kEnterAnticipationCam: m_anticipation.Reset(); break;
        case msgGame::kEnterPrePreServe:
            m_miniEmote.Reset();
            m_emote.Reset();
            m_replay.Reset();
            break;
        case msgGame::kEnterGameState:
        case msgGame::kExitGameState: ResetAll(); break;
        case msgNet::kSinglesPeerConnectionLost:
        case msgNet::kOpponentForfeit:
        case msgNet::kOpponentForfeitSpectatorMode:
            m_replay.Reset();
            m_replay.Set(false, 0);
            m_replay.m_isFinal = true;
            break;
        default: break;
    }
}
