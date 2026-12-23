/**
 * match_logic_common.hpp — what gmLogicSinglesMatch and gmLogicSpectator have in common
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Only for the files of the two classes.
 */
#pragma once

#include <cstdint>

#include "game/ball/pong_ball.hpp"
#include "game/camera/inline_cinematics.hpp"
#include "game/camera/pong_camera.hpp"
#include "game/camera/pong_camera_graph.hpp"
#include "game/camera/replay_data.hpp"
#include "game/cutscene/cutscene_manager.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_stats_mgr.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/screen_transition.hpp"
#include "match_score.hpp"
#include "pong_message_ids.hpp"
#include "post_point_mgr.hpp"

extern void* g_pMatchData;                      // @ 0x825EAB2C  MatchScore
extern void* g_pReplayMgr;                      // @ 0x8271A2EC  gdReplayMgr
extern void* g_pPostPointMgr;                   // @ 0x8271A2FC  postPointMgr
extern void* g_pBallPredictManager;             // @ 0x8271A2F8
extern uint32_t g_gameBallStatePtr;             // @ 0x8271A2F4  the ball instance is at +0x00
extern void* g_pCameraMgr;                      // @ 0x8260641C  pongCameraMgr
extern void* g_pLightShaftMgr;                  // @ 0x82606684  fxLightShaftMgr
extern void* lbl_82606688;                      // @ 0x82606688  fxAmbientMgr
extern uint8_t g_pauseFlag;                     // @ 0x82606670
extern uint8_t g_canSkipCutScenes;              // @ 0x825C2CDB
extern int32_t g_cutSceneFocusPlayer;           // @ 0x825C76B4  whom the next cut scene is about

extern float   g_postPointDelay;                // @ 0x825C9A18  seconds that statePostPoint takes
extern float   g_pointEndTimeLeft;              // @ 0x825C9A1C  of the match, when the point ended; -1 without a limit
extern float   g_replayRequestTime;             // @ 0x825C9A20  when a player asked for the replay; FLT_MAX if none did
extern uint8_t g_isLet;                         // @ 0x826063A2  the serve is repeated, nobody gets a point

void PostGameMessage(int messageId, int targets, int count, void* arguments);   // @ 0x8225E6E0
void PostGameMessagef(int messageId, int targets, const char* format, ...);     // @ 0x8225E480
void game_3860(void* gameState, int unused, const char* caller);                // @ 0x821D3860
/** Tells the sequence after the point about the replay. */
void util_CE00(void* pReplay);                  // @ 0x821CCE00
extern "C" void nop_8240E6D0(const char* format, ...);      // debug text, compiled out

namespace matchLogic {

/** Targets of a message, apart from the players' own 1 and 2. */
enum Targets : int {
    kSendNow = 0x40,
    kSendLater = 0x80,
    kSendBoth = kSendNow | kSendLater,
};

inline void Send(int messageId, int targets) {
    PostGameMessage(messageId, targets, 0, nullptr);
}
inline void Send(int messageId, int targets, int32_t argument) {
    PostGameMessage(messageId, targets, 1, &argument);
}

inline MatchScore* GetScore() {
    return static_cast<MatchScore*>(g_pMatchData);
}
inline postPointMgr* GetPostPointMgr() {
    return static_cast<postPointMgr*>(g_pPostPointMgr);
}
inline gdReplayMgr* GetReplay() {
    return static_cast<gdReplayMgr*>(g_pReplayMgr);
}
inline const pongBallInstance* GetBall() {
    return static_cast<const pongBallInstance*>(
        pongnet::FromGuest(*static_cast<const uint32_t*>(pongnet::FromGuest(g_gameBallStatePtr))));
}
/** Marks the sounds of the ball for the time from the serve to the end of statePostPoint. */
inline void SetBallAudioUnk338(bool value) {
    if (void* const pAudio = pongnet::FromGuest(GetBall()->m_pAudio)) {
        static_cast<pongBallAudio*>(pAudio)->m_unk338 = value;
    }
}
/** The effects that are switched off outside a match. */
inline void EnableLightEffects() {
    constexpr int kLightShaftsEnabled = 0x64, kAmbientEnabled = 0x0C;
    pongnet::Field<bool>(g_pLightShaftMgr, kLightShaftsEnabled) = true;
    pongnet::Field<bool>(lbl_82606688, kAmbientEnabled) = true;
}

inline int32_t OtherPlayer(int32_t player) { return player == 0 ? 1 : 0; }

/** The ball touches the side of the table, or the paddle, of the player who has hit or will hit. */
inline bool IsOwnBounce(uint16_t message, int32_t hitter) {
    return (message == msgBall::kBounceTableA && hitter == 0) || (message == msgBall::kBounceTableB && hitter == 1);
}
inline bool IsOtherBounce(uint16_t message, int32_t hitter) {
    return (message == msgBall::kBounceTableA && hitter == 1) || (message == msgBall::kBounceTableB && hitter == 0);
}
inline bool IsOwnPaddle(uint16_t message, int32_t hitter) {
    return (message == msgBall::kBouncePaddleA && hitter == 0) || (message == msgBall::kBouncePaddleB && hitter == 1);
}
/** Forgets that the replay was asked for. */
inline void CancelReplayRequests() {
    gdReplayMgr* const pReplay = GetReplay();
    pReplay->m_unk68CFD = false;
    pReplay->m_unk68CFC = false;
    pReplay->m_unk68CFB = false;
    util_CE00(pReplay);
}

/** Starts the replay of the last point, or only of its end. */
inline void StartReplay() {
    gdReplayMgr* const pReplay = GetReplay();
    if (!pReplay->m_unk68CFB) {
        // Without segments the original gives the address before the list.
        const int count = pReplay->HasSegments() ? pReplay->m_pSegments->GetCount() : 0;
        replaySegment* const pLast = &(*pReplay->m_pSegments)[0] + (count - 1);
        static_cast<pongCameraMgr*>(g_pCameraMgr)->m_pCinematics->FindReplayStart(&pLast->m_start);
    }
    if (pReplay->m_unk68CFC) {
        pReplay->m_unk68D00 = g_pStatsMgr->m_pointWinner;
    }
    util_CE00(pReplay);
    if (GetReplay()->m_isInitialized) {
        GetReplay()->m_requestedState = gdReplayMgr::kPlaying;
    }
}

/** The point is over; the other player serves if he has served often enough. */
inline void ChooseNextServer() {
    MatchScore* const pScore = GetScore();
    if (pScore->m_pointWinner != MatchScore::kNoWinner && pScore->IsServeChange()) {
        pScore->m_server = OtherPlayer(pScore->m_server);
    }
    pScore->m_pointWinner = MatchScore::kNoWinner;
    pScore->m_isPointOver = false;
}

inline void CrossFade() {
    g_pScreenTransitions->Start(pongScrnTransitionMgr::TRANSITION_FREEZE_AND_CROSS_FADE, true);
}

}  // namespace matchLogic
