/**
 * hud_match_update.cpp — the work of the display for each frame of a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "hud_match.hpp"

#include "game/audio/pong_announcer.hpp"
#include "game/audio/pong_audio_manager.hpp"
#include "game/camera/pong_camera.hpp"
#include "game/camera/pong_camera_graph.hpp"
#include "game/camera/replay_data.hpp"
#include "game/data/gd_char_data.hpp"
#include "game/screen_transition.hpp"
#include "hud_match_internal.hpp"
#include "hud_pause.hpp"
#include "movies.hpp"

using namespace hudMatch;
using rage::swfCONTEXT;

extern void* g_pAudioManager;               // @ 0x82606410  pongAudioManager
extern void* g_pCameraMgr;                  // @ 0x8260641C  pongCameraMgr
extern void* g_pReplayMgr;                  // @ 0x8271A2EC  gdReplayMgr
extern "C" float g_cm_frameTime;            // @ 0x825CAEC0  in seconds of the match
extern uint8_t g_cameraSideFlag0;           // @ 0x826064CD
extern uint8_t g_cameraSideFlag1;           // @ 0x826064CE
extern uint8_t game_6530();                 // @ 0x82396530  whether it is a ranked match of a network tournament
void game_CD78(void* replayManager, int player);    // @ 0x821CCD78  starts the replay a player has asked for

namespace {

/** Buttons of ControllerRecord::m_pButtons. */
enum Button : int {
    BUTTON_PAUSE = 0,
    BUTTON_ACCEPT = 2,
    BUTTON_REPLAY = 5,
    BUTTON_REPLAY_CONTROLS = 6,
    BUTTON_REPLAY_RESTART = 7,
    BUTTON_REPLAY_SPEED = 8,
    BUTTON_REPLAY_NEXT_CAMERA = 9,
    BUTTON_REPLAY_PREVIOUS_CAMERA = 10,
    BUTTON_JOIN = 12,
};
constexpr float kReplayButtonDelay = 0.25f; // seconds after a point; @ 0x825C8080, a writable global in the original
constexpr float kTourneySortKey = 4.0f;     // @ 0x825C90BC, the same

bool IsPressed(int controller, int button) {
    return CheckButtonPressed(&g_pInputDataMgr->m_records[controller].m_pButtons[button]);
}

gdReplayMgr* GetReplay() {
    return static_cast<gdReplayMgr*>(g_pReplayMgr);
}

/** Tells the part of the game that waits for the end of a page. */
void Post(int message, int argumentCount = 0, void* arguments = nullptr) {
    PostGameMessage(message, kTargetMenus, argumentCount, arguments);
}

}  // namespace

/** hudHUD::Update @ 0x822EE2F0 | size: 0x12A8 (was io_E2F0) */
void hudHUD::Update() {
    if (g_pGameData->m_gameType == gdGameData::GAME_ONLINE_TOURNAMENT) {
        UpdateRound(true);
    }
    MatchFlashLock lock(this);
    if (m_replayButtonTimer >= 0.0f && m_replayButtonTimer < kReplayButtonDelay) {
        m_replayButtonTimer += g_cm_unwarpedFrameTime;
        if (m_replayButtonTimer >= kReplayButtonDelay) {
            ShowReplayButton(true);
        }
    }
    Advance(g_cm_unwarpedFrameTime);
    swfCONTEXT* const movie = GetFlashContext();
    UpdateMetersAlpha();
    movie->SetInt("METERS_ALPHA",
                  static_cast<int32_t>(m_metersAlpha < 0.0f ? m_metersAlpha - 0.5f : m_metersAlpha + 0.5f));
    UpdateGamertags();
    UpdateReplayControls();
    UpdateDroppedPlayers();
    UpdateSpectatorCount();
    UpdateTimeUp();
    UpdateWaiting();
    UpdateScoreCard();

    bool isSkipping[kPlayerCount] = {false, false};
    int pausingPlayer = -1;
    int replayingPlayer = -1;
    if (!g_pShell->m_bDialogOpen && !g_pShell->m_bSystemUIOpen) {
        ReadControllers(isSkipping, pausingPlayer, replayingPlayer);
        FindChallenger();
    }
    for (int i = 0; i < kPlayerCount; ++i) {
        const bool canJoin = !g_pGameData->IsOnlineMatch() && !IsHuman(i) && m_challenger == -1;
        GetFlashContext()->SetInt(i == 0 ? "pressStartP1" : "pressStartP2", canJoin ? 1 : 0);
    }

    const int serveMeter = ReadVariable("toggleServeMeter");
    if (!g_pGameData->m_bQuitRequested) {
        PlaceServeMeter();
        UpdateMeters();
    }
    if (serveMeter > 0 && (GetScore()->IsGameOver() || GetScore()->IsMatchOver())) {
        ShowServeMeter(movie, false);
    }

    if (ReadVariable("iNewChallengerMsgDone") == 1) {
        movie->SetInt("iNewChallengerMsgDone", 0);
        int32_t challenger = m_challenger;
        Post(msgUI::kChallengeComplete, 1, &challenger);
    }
    if (ReadVariable("iGameWonMsgDone") == 1) {
        movie->SetInt("iGameWonMsgDone", 0);
        Post(msgUI::kGameWonComplete);
    }

    const bool isAnySkipping = isSkipping[0] || isSkipping[1];
    switch (m_mode) {
    case MODE_POST_GAME:
        UpdatePostGame(isAnySkipping);
        break;
    case MODE_POST_MATCH:
        UpdatePostMatch(isAnySkipping);
        break;
    case MODE_REMATCH_MENU:
        UpdateRematchMenu();
        break;
    case MODE_POST_TOURNEY:
        UpdatePostTourney(isSkipping);
        break;
    case MODE_POST_NET_TOURNEY:
        UpdatePostNetTourney();
        break;
    default:
        break;
    }

    if (isAnySkipping) {
        if (GetHumanCount() < 2) {
            int32_t player = -1;
            PostGameMessage(msgCS::kCutSceneSkip, kTargetGame, 1, &player);
        } else {
            for (int32_t i = 0; i < kPlayerCount; ++i) {
                if (isSkipping[i]) {
                    int32_t player = i;
                    PostGameMessage(msgCS::kCutSceneSkip, kTargetGame, 1, &player);
                }
            }
        }
    }
    if (pausingPlayer > -1 && g_pGameData->m_unk18[2] != 0 && AllowsPause() && g_pShell->_unk00C == GAME_STATE_GAME
        && !g_pGameData->m_bCanResume && !hudPause::CanResume()) {
        PauseMatch(pausingPlayer);
    } else if (replayingPlayer > -1 && m_replayButtonTimer >= kReplayButtonDelay) {
        game_CD78(g_pReplayMgr, replayingPlayer);
        PostGameMessage(msgNet::kUserReplayEnabled, kTargetGame, 0, nullptr);
    }

    m_bAntialiased = m_mode != MODE_GAME_PLAY && m_mode != MODE_REPLAY && m_mode != MODE_MATCH_INTRO
                     && m_mode != MODE_NONE;
    if (m_spectatorMode == SPECTATOR_WATCHING || m_spectatorMode == SPECTATOR_WAITING) {
        UpdateSpectator();
    }
}

/** Expanded inline in the original. */
void hudHUD::ReadControllers(bool (&isSkipping)[kPlayerCount], int& pausingPlayer, int& replayingPlayer) {
    if (lbl_825C9A2C == GAME_LOGIC_MATCH) {
        for (int i = 0; i < kPlayerCount; ++i) {
            if (!IsHuman(i)) {
                continue;
            }
            const int controller = g_pInputDataMgr->m_playerControllers[i];
            isSkipping[i] = IsPressed(controller, BUTTON_ACCEPT);
            if (pausingPlayer == -1 && IsPressed(controller, BUTTON_PAUSE)) {
                pausingPlayer = i;
            } else if (replayingPlayer == -1 && IsPressed(controller, BUTTON_REPLAY) && !game_6530()
                       && !GetScore()->m_unk64) {
                replayingPlayer = i;
            }
        }
    } else if (lbl_825C9A2C == GAME_LOGIC_SPECTATOR) {
        if (IsPressed(g_pInputDataMgr->m_activeIndex, BUTTON_PAUSE)) {
            pausingPlayer = 0;
        }
        isSkipping[0] = IsPressed(g_pInputDataMgr->m_activeIndex, BUTTON_ACCEPT);
    }
}

/** Looks for a button on a controller nobody plays with. Expanded inline in the original. */
void hudHUD::FindChallenger() {
    if (m_challenger != -1 || GetHumanCount() >= 2 || g_pGameData->IsOnlineMatch()) {
        return;
    }
    for (int controller = 0; controller < kControllerCount; ++controller) {
        bool isInUse = false;
        for (int i = 0; i < kPlayerCount && !isInUse; ++i) {
            isInUse = g_pInputDataMgr->m_playerControllers[i] == controller && IsHuman(i);
        }
        if (!isInUse && (IsPressed(controller, BUTTON_JOIN) || IsPressed(controller, BUTTON_ACCEPT))) {
            m_challenger = controller;
            AskChallenger(g_pInputDataMgr->m_activeIndex);
            break;
        }
    }
}

/** Expanded inline in the original, like the next four. */
void hudHUD::UpdatePostGame(bool isSkipping) {
    if (ReadVariable("iPostGameMsgDone") == 1) {
        if (!m_bPostGameDone) {
            m_bPostGameDone = true;
            int32_t controller = m_bUnlocksShown ? m_unlockController : -1;
            Leave(msgUI::kPostGameUIEnd, 1, &controller);
        }
        return;
    }
    bool isOver = isSkipping;
    if (!isOver) {
        m_skipDelay -= g_cm_frameTime;
        isOver = m_skipDelay < 0.0f;
    }
    if (isOver) {
        GetFlashContext()->SetInt("iSkipPostGameMsg", 1);
    }
    if (!m_bUnlocksShown && m_unlockController >= 0 && ReadVariable("iShowUnlockables") > 0) {
        GetFlashContext()->SetInt("iShowUnlockables", 0);
        m_bUnlocksShown = true;
    }
}

void hudHUD::UpdatePostMatch(bool isSkipping) {
    if (ReadVariable("iPostMatchMsgDone") != 1) {
        bool isOver = isSkipping;
        if (!isOver && g_pGameData->m_bCanResume) {
            m_postMatchDelay -= g_cm_unwarpedFrameTime;
            isOver = m_postMatchDelay <= 0.0f;
        }
        if (isOver) {
            GetFlashContext()->SetInt("iSkipPostMatchMsg", 1);
        }
        return;
    }
    if (m_bPostMatchDone) {
        return;
    }
    m_bPostMatchDone = true;

    if (g_pGameData->m_unk18[1] != 0) {
        m_mode = MODE_REMATCH_MENU;
        if (g_pGameData->m_gameType == gdGameData::GAME_TOURNAMENT) {
            GetFlashContext()->SetInt("iShowTournamentMenu", 0);
            rage_debugLog("Starting post match tournament rematch menu");
        } else {
            GetFlashContext()->SetInt("iShowRematchMenu", 0);
            rage_debugLog("Starting post match rematch menu");
        }
    } else if (g_pGameData->m_gameType == gdGameData::GAME_ONLINE_TOURNAMENT) {
        m_mode = MODE_POST_NET_TOURNEY;
        GetFlashContext()->SetInt("hideScorecards", 0);
        if (m_spectatorMode != SPECTATOR_WATCHING) {
            m_spectatorMode = SPECTATOR_WAITING;
            GetFlashContext()->SetInt("SPECTATOR_MODE", 1);
            SetResults(RESULTS_SHOWN);
        } else if (m_savedResults != RESULTS_NOT_SAVED) {
            SetResults(m_savedResults);
            m_savedResults = RESULTS_NOT_SAVED;
        }
        rage_debugLog("Sending internal message: final score is ready");
        PostGameMessagef(msgGame::kScoreUpdated, kTargetGame | kTargetMenus, "i", 1);
    } else {
        Leave(msgUI::kPostMatchUIEnd);
    }
}

void hudHUD::UpdateRematchMenu() {
    /** Values of gdGameData::m_quitReason. */
    enum { QUIT_MATCH = 1, QUIT_TO_CHARACTERS = 2 };
    enum { CHOICE_REMATCH = 0, CHOICE_CHARACTERS = 1, CHOICE_QUIT = 2 };
    enum { TOURNAMENT_CHOICE_CONTINUE = 0, TOURNAMENT_CHOICE_QUIT = 1 };

    const bool isTournament = g_pGameData->m_gameType == gdGameData::GAME_TOURNAMENT;
    const char* const doneVariable = isTournament ? "iTournamentDone" : "iRematchDone";
    if (ReadVariable(doneVariable) == 1) {
        int32_t choice = 0;
        if (isTournament) {
            GetFlashContext()->ReadInt("iTournamentSelection", &choice);
            if (choice == TOURNAMENT_CHOICE_CONTINUE) {
                g_pGameData->m_unk18[0] = true;
            } else if (choice == TOURNAMENT_CHOICE_QUIT) {
                g_pGameData->m_quitReason = QUIT_MATCH;
            }
        } else {
            GetFlashContext()->ReadInt("iRematchSelection", &choice);
            if (choice == CHOICE_REMATCH) {
                g_pGameData->m_unk18[0] = true;
            } else if (choice == CHOICE_CHARACTERS) {
                g_pGameData->m_quitReason = QUIT_TO_CHARACTERS;
            } else if (choice == CHOICE_QUIT) {
                g_pGameData->m_quitReason = QUIT_MATCH;
            }
        }
        GetFlashContext()->SetInt(doneVariable, 0);
        Leave(msgUI::kPostMatchUIEnd);
    }
    if (g_pGameData->m_unk18[0] != 0 && !g_pScreenTransitions->IsRunning()) {
        g_pScreenTransitions->Start(pongScrnTransitionMgr::TRANSITION_FREEZE_AND_CROSS_FADE, true);
    }
}

void hudHUD::UpdatePostTourney(const bool (&isSkipping)[kPlayerCount]) {
    m_sortKey = kTourneySortKey;
    if (ReadVariable("iPostTourneyMsgDone") == 1) {
        g_pMovieMgr->Play(MOVIE_NONE, false, false, 0.0f);
        g_pMovieMgr->m_runsWhenFrozen = false;
        m_sortKey = 1.0f;
        GetFlashContext()->SetInt("iPostTourneyMsgDone", 0);
        Leave(msgUI::kPostTourneyUIEnd);
    } else if (!m_bMovieStarted) {
        int32_t startsMovie = 0;
        GetFlashContext()->ReadInt("iPostTourneyStartMovie", &startsMovie);
        if (startsMovie > 0) {
            char name[0x20];
            rage_snprintf(name, sizeof(name), "%s_wins", GetModelName(GetCharacter(m_tourneyWinner)));
            g_pMovieMgr->Play(name, false, 0.0f);
            g_pMovieMgr->m_runsWhenFrozen = true;
            m_bMovieStarted = true;
        }
    } else if (!g_pMovieMgr->IsPlaying() || isSkipping[m_tourneyWinner]) {
        GetFlashContext()->SetInt("iSkipPostTourneyMsg", 1);
    }
}

void hudHUD::UpdatePostNetTourney() {
    const netRoundRobinData* const tournament = hudTournament::GetRoundRobin();
    const bool isFinished = tournament->m_round == tournament->m_roundCount - 1 && tournament->m_isRoundCounted;
    if (isFinished && !m_bTourneyFinished) {
        m_bTourneyFinished = true;
        const int winner = tournament->GetWinner();
        Post(msgUI::kPostNetTourneyUIBegin);
        if (winner < 0) {
            SetFlag("iTourneyTied");
        } else if (const netCachedPlayer* const gamer = hudTournament::FindGamer(winner)) {
            ShowTourneyWinner(gamer->m_name);
        }
    }
    if (m_bTourneyFinished) {
        int32_t isDone = 0;
        GetFlashContext()->ReadInt("iTourneyDone", &isDone);
        const bool isSpeaking = static_cast<pongAudioManager*>(g_pAudioManager)->m_pAnnouncer->IsBusy();
        if (isDone == 1 && !isSpeaking) {
            Leave(msgUI::kPostNetTourneyUIEnd);
        }
    }
}

/** hudHUD::UpdateReplayControls @ 0x822F91C8 | size: 0x2B0 (was SinglesNetworkClient_91C8_g) */
void hudHUD::UpdateReplayControls() {
    if (m_mode != MODE_REPLAY || g_pGameData->IsOnlineMatch()) {
        return;
    }
    // Against the computer there is only one who can use the controls.
    const int player = std::min(std::max(GetReplay()->m_unk68D00, 0), 1);
    int controller = g_pGameData->m_controlModes[1] == gdGameData::CONTROL_CPU
                         ? g_pInputDataMgr->m_activeIndex
                         : g_pInputDataMgr->m_playerControllers[player];
    controller = std::min(std::max(controller, 0), kControllerCount - 1);

    if (IsPressed(controller, BUTTON_REPLAY_CONTROLS)) {
        MatchFlashLock lock(this);
        swfCONTEXT* const movie = GetFlashContext();
        int32_t isShown = 0;
        movie->ReadInt("SHOW_CONTROLS", &isShown);
        movie->SetInt("SHOW_CONTROLS", isShown == 0 ? 1 : 0);
    }
    if (IsPressed(controller, BUTTON_REPLAY_RESTART)) {
        gdReplayMgr* const replay = GetReplay();
        if (replay->m_state == gdReplayMgr::kPlaying) {
            replay->m_targetSpeed = 1.0f;
            replay->m_currentSpeed = 1.0f;
            static_cast<pongCameraMgr*>(g_pCameraMgr)->m_pCinematics->SetRequest(pongCineCamMgr::kRestartReplay);
            Post(msgGame::kRestartReplay);
        }
        return;
    }

    constexpr float kSlowdown = 0.75f;      // when the button is down all the way
    const ButtonState& speed = g_pInputDataMgr->m_records[controller].m_pButtons[BUTTON_REPLAY_SPEED];
    const float pressure = static_cast<float>(static_cast<uint8_t>(speed.m_flip ^ speed.m_current)) * (1.0f / 255.0f);
    GetReplay()->m_targetSpeed = 1.0f - std::min(std::max(pressure, 0.0f), 1.0f) * kSlowdown;
    if (IsPressed(controller, BUTTON_REPLAY_NEXT_CAMERA)) {
        g_cameraSideFlag1 = 1;
    } else if (IsPressed(controller, BUTTON_REPLAY_PREVIOUS_CAMERA)) {
        g_cameraSideFlag0 = 1;
    }
}

/** hudHUD::ShowReplayButton @ 0x822F6130 | size: 0xA0 (was SinglesNetworkClient_6130_g) */
void hudHUD::ShowReplayButton(bool isShown) {
    MatchFlashLock lock(this);
    GetFlashContext()->SetInt("replayButton", isShown ? 1 : 0);
}

/** hudHUD::UpdateTimeUp @ 0x822F73B8 | size: 0xE8 (was SinglesNetworkClient_73B8_g) */
void hudHUD::UpdateTimeUp() {
    const bool isTimeUp = g_pGameData->m_bTimedPoints && GetScore()->m_unk66;
    if (isTimeUp && !m_bTimeIsUp) {
        MatchFlashLock lock(this);
        GetFlashContext()->SetInt("iTimeUpMsg", 1);
    }
    m_bTimeIsUp = isTimeUp;
}
