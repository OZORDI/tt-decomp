/**
 * post_point_mgr.cpp — what the game shows after a point
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "post_point_mgr.hpp"

#include "../camera/inline_camera_internal.hpp"
#include "match_score.hpp"
#include "pong_message_ids.hpp"

extern void* g_pMatchData;                   // @ 0x825EAB2C  MatchScore
extern void* g_pPostPointMgr;                // @ 0x8271A2FC  postPointMgr
extern void* lbl_8260639C;                   // @ 0x8260639C  network coordinator
extern int32_t g_selectedCharacterIndex;     // @ 0x825C76B8  here the player who won the point, despite the name
extern uint32_t g_prngState[2];              // @ 0x825CA2C8  value, carry

int  WrapInclusive(int value, int low, int high);    // @ 0x820DC4E8
void PostGameMessage(int messageId, int targets, int count, void* arguments);    // @ 0x8225E6E0

using namespace inlineCinematicParts;

/** postPointCutsceneState::DecideEmote @ 0x8210B6A0 | size: 0x258 */
void postPointCutsceneState::DecideEmote() {
    constexpr float kWinnerOrLoserLimit = 2.0f / 3.0f;       // @ 0x825D4164
    const MatchScore* const pScore = static_cast<const MatchScore*>(g_pMatchData);
    const bool isOver = pScore->IsMatchOver() || pScore->IsGameOver();
    const bool isWanted = GetIntensity().m_isEmoteWanted && !GetIntensity().m_unk67 && !AreBothPlayersOnFire();
    const bool isChosen = FieldAt<int32_t>(pScore, 0x12C) != -1 && (isWanted || isOver);

    int32_t player = -1;
    if (isChosen) {
        const int32_t winner = g_selectedCharacterIndex;
        if (!isOver && !(NextRandomFraction(g_prngState) < kWinnerOrLoserLimit)) {
            player = 1 - winner;
        } else if (!pScore->IsMatchOver()) {
            player = winner;
        } else if (m_lastPlayer != -1) {
            player = m_lastPlayer == winner ? WrapInclusive(m_lastPlayer + 1, 0, 1) : -1;
        } else {
            const int32_t matchWinner = pScore->m_unk68;
            player = matchWinner == 0 || matchWinner == 1 ? matchWinner : winner;
        }
    }
    static_cast<postPointMgr*>(g_pPostPointMgr)->m_emote.Set(isChosen, player);
}

// ── postPointMgr ────────────────────────────────────────────────────────────

void postPointMgr::ResetAll() {
    m_miniEmote.Reset();
    m_emote.Reset();
    m_replay.Reset();
    m_anticipation.Reset();
}

/** postPointMgr::FinishDecisions @ 0x821D6958 | size: 0x150 */
void postPointMgr::FinishDecisions() {
    postPointMgr* pManager;
    bool isEmoteChosen;
    if (!pongGuest::CallVirtual<bool>(lbl_8260639C, 19)) {
        postPointCutsceneState* const pState =
            ReadGuestPtr<postPointCutsceneState>(ReadGuestPtr<void>(lbl_8260639C, 0x08), 0x68);
        pState->m_lastPlayer = -1;
        pState->DecideEmote();
        pManager = static_cast<postPointMgr*>(g_pPostPointMgr);
        isEmoteChosen = pManager->m_emote.m_isChosen;
    } else {
        pManager = static_cast<postPointMgr*>(g_pPostPointMgr);
        if (pManager->m_emote.m_isMade) {
            isEmoteChosen = pManager->m_emote.m_isChosen;
        } else {
            nop_8240E6D0("[POSTPOINTMGR] Forcing an emote decision");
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
    nop_8240E6D0("[POSTPOINTMGR] mini-emote=%d, emote=%d, replay=%d, anticipation subject was=%d", isMiniEmoteChosen,
                 isEmoteChosen, isReplayChosen, pManager->m_anticipation.m_player);
    PostGameMessage(msgGame::kPostPointSequenceDecided, 0x40, 0, nullptr);
}

/** postPointMgr::OnMessage @ 0x821D6AA8 | size: 0x1C8 */
void postPointMgr::OnMessage(const pongMessage* pMessage) {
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
