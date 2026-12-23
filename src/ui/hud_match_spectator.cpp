/**
 * hud_match_spectator.cpp — what somebody sees who watches a match, and who comes and goes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "hud_match.hpp"

#include "game/audio/pong_audio_manager.hpp"
#include "game/camera/pong_camera.hpp"
#include "game/camera/replay_data.hpp"
#include "game/cutscene/cutscene_manager.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_messages_session.hpp"
#include "game/network/pong_net_session_gamers.hpp"
#include "game/pong_motion_blur.hpp"
#include "hud_live.hpp"
#include "hud_match_internal.hpp"

using namespace hudMatch;
using pongnet::Field;
using rage::swfCONTEXT;
using rage::swfVALUE;

extern void* g_pMatchConfig;                // @ 0x8271A32C  ActiveCamera
extern void* g_pReplayMgr;                  // @ 0x8271A2EC  gdReplayMgr
extern void* g_pAudioManager;               // @ 0x82606410  pongAudioManager
extern "C" int32_t g_phFrameIndex;          // @ 0x826065DC
extern void* lbl_8260639C;                  // @ 0x8260639C  logic of the match
extern int32_t phBoundCapsule_7D90_g(void* activeCamera);       // @ 0x821E7D90  number of the camera shot
extern int32_t NextCameraShot(int32_t shot);                    // @ 0x821E7F48
extern "C" uint32_t XShowGamerCardUI(uint32_t userIndex, uint64_t xuid);        // @ 0x825670C0
extern netGamerId* PongNetRoundRobinCoordinator_CF68_g(void* sessionManager);   // @ 0x823ACF68  id of the opponent
extern "C" {
uint8_t lbl_825DEE68[] = {0};               // type descriptor of rage::snNotifyBase
uint8_t lbl_825DEE88[] = {0};               // type descriptor of rage::snNotifyGamerRemoved
}

/** The camera button has switched the set of shots, and goes to the next shot now. The name is ours. */
bool g_hasSwitchedShotSet = false;          // @ 0x8271A838

namespace {

/** Buttons for somebody who watches, in ControllerRecord::m_pButtons. */
enum SpectatorButton : int {
    BUTTON_CAMERA = 14,
    BUTTON_BACK = 15,
    BUTTON_TOGGLE_DISPLAY = 16,
    BUTTON_SELECT = 17,
};

/** States of gmLogicSpectator. What each of them is has not been worked out. */
struct MatchLogicView {
    enum State : int32_t {
        STATE_NONE = -1,
        SPECTATOR_STATE_SYNCING = 4,
        SPECTATOR_STATE_FIRST_OF_GAME = 5,
        SPECTATOR_STATE_LAST_OF_GAME = 11,
        SPECTATOR_STATE_FIRST_OF_REPLAY = 12,
        SPECTATOR_STATE_LAST_OF_REPLAY = 14,
        SPECTATOR_STATE_POST_GAME = 15,
        SPECTATOR_STATE_16 = 16,
        SPECTATOR_STATE_17 = 17,
        MATCH_STATE_32 = 32,
    };

    uint8_t m_unk00[0x0C];
    int32_t m_state;                // +0x0C
    int32_t m_nextState;            // +0x10

    bool IsInOrGoesTo(int state) const { return m_state == state || m_nextState == state; }
};

const MatchLogicView* GetLogic() {
    return static_cast<const MatchLogicView*>(lbl_8260639C);
}

void PlaySelectSound() {
    pongAudioManager* const sounds = static_cast<pongAudioManager*>(g_pAudioManager);
    sounds->Play2dSound("HUD:SELECT", sounds->m_pHudGroup, 0, 1.0f, 0.0f);
}

/** Neither a replay nor a scene is shown and nothing is loaded. Expanded inline in the original. */
bool IsQuiet() {
    return static_cast<const gdReplayMgr*>(g_pReplayMgr)->m_state != gdReplayMgr::kPlaying
           && !g_pCutScenePlayer->m_isPlaying && !pongnet::PongNet::Get()->m_loadingThread.IsActive();
}

bool IsSystemUIOpen() {
    return g_pShell->m_bSystemUIOpen != 0;
}

/** Opens the gamer card of the console, unless one of its pages is open. */
bool OpenGamerCard(const netGamerId& gamer) {
    if (IsSystemUIOpen()) {
        return false;
    }
    XShowGamerCardUI(static_cast<uint32_t>(g_pInputDataMgr->m_activeIndex), gamer.m_id);
    return true;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Pages of prompts
// ─────────────────────────────────────────────────────────────────────────────

/** hudHUD::SetSpectatorMode @ 0x822F14A8 | size: 0xB0 */
void hudHUD::SetSpectatorMode(int mode) {
    if (mode == m_spectatorMode) {
        return;
    }
    MatchFlashLock lock(this);
    m_spectatorMode = mode;
    GetFlashContext()->SetInt("SPECTATOR_MODE", m_spectatorMode != SPECTATOR_NONE ? 1 : 0);
}

/** hudHUD::SetUpSpectator @ 0x822F8750 | size: 0x4F0 (was SinglesNetworkClient_8750_g) */
void hudHUD::SetUpSpectator() {
    constexpr int kNotInAMatch = 3;         // value of gdGameData::m_unk154

    GetFlashContext()->SetInt("aspect", GetMovieAspect());
    ShowDisplay();
    const int32_t gamesToWin = g_pGameData->m_gamesToWin;
    GetFlashContext()->SetInt("gamesPerMatch", gamesToWin);
    GetFlashContext()->SetInt("reset", 1);

    if (pongnet::PongNet::Get()->m_clientIndex == pongnet::PongNet::kSpectator
        && g_pGameData->m_unk154 != kNotInAMatch) {
        const netGamerId* const gamers = GetSpectatorClient()->m_gamers;
        const int session = pongnet::IsLocalGamerWatching() ? 1 : 0;
        for (int i = 0; i < kPlayerCount; ++i) {
            constexpr int kName = 0x4C;     // in a gamer
            const char* name;
            if (void* const gamer = pongnet::FindSessionGamer(session, gamers[i])) {
                name = &Field<char>(gamer, kName);
            } else {
                name = FindGamerName(gamers[i].m_name);
                if (name == nullptr) {
                    name = "";
                }
            }
            CopyText(m_onlineNames[i], name, kLongTextSize);
            GetFlashContext()->SetArrayElement("tourneyGame_names", i, hudTournament::MakeString(m_onlineNames[i]));
        }
    } else {
        GetFlashContext()->SetString("p1_gamer_tag", "");
        GetFlashContext()->SetString("p2_gamer_tag", "");
    }

    CopyCharacterName(GetCharacter(0), m_playerNames[0]);
    GetFlashContext()->SetString("p1_name", m_playerNames[0]);
    CopyCharacterName(GetCharacter(1), m_playerNames[1]);
    GetFlashContext()->SetString("p2_name", m_playerNames[1]);

    if (m_bIsFirstEnter) {
        m_bIsFirstEnter = false;
        ShowPromptA("");
        ShowPromptB("");
        ShowPromptX("");
        ShowPromptY("");
        ShowNoSpectate("");
    }
    m_savedResults = RESULTS_NOT_SAVED;
}

/** The page after a match of a tournament. Expanded inline in the original. */
int hudHUD::GetPageForSelection(int page, int canSpectatePage) {
    int32_t selection = 0;
    swfVALUE canSpectate;
    GetFlashContext()->ReadInt("curPlayerSelection", &selection);
    GetFlashContext()->GetArrayElement("spectatorJoinFlag", selection, canSpectate);
    return canSpectate.ToBool() ? canSpectatePage : page;
}

/** hudHUD::FindSpectatorPage @ 0x822F7998 | size: 0x3D8 (was SinglesNetworkClient_7998_g). -1 for no change. */
int hudHUD::FindSpectatorPage() {
    constexpr int kKeepPage = -1;
    using Logic = MatchLogicView;

    if (IsSystemUIOpen()) {
        return SPECTATOR_PAGE_XBOX_360_HUD_SHOWN;
    }
    if (g_pShell->_unk00C == GAME_STATE_PAUSE || g_pShell->m_bDialogOpen) {
        return SPECTATOR_PAGE_PAUSED;
    }

    const bool isExhibition = g_pGameData->m_gameType == gdGameData::GAME_ONLINE_EXHIBITION;
    if (lbl_825C9A2C == GAME_LOGIC_SPECTATOR) {
        const Logic& logic = *GetLogic();
        if (logic.m_state == Logic::SPECTATOR_STATE_SYNCING && logic.m_nextState == Logic::STATE_NONE) {
            return SPECTATOR_PAGE_SYNCING;
        }
        if (logic.m_state == Logic::SPECTATOR_STATE_POST_GAME && logic.m_nextState == Logic::STATE_NONE) {
            return SPECTATOR_PAGE_POST_GAME;
        }
        if (logic.m_state >= Logic::SPECTATOR_STATE_FIRST_OF_REPLAY
            && logic.m_state <= Logic::SPECTATOR_STATE_LAST_OF_REPLAY) {
            return SPECTATOR_PAGE_REPLAY_EMOTE;
        }
        if (logic.m_state >= Logic::SPECTATOR_STATE_FIRST_OF_GAME
            && logic.m_state <= Logic::SPECTATOR_STATE_LAST_OF_GAME) {
            if (isExhibition) {
                return SPECTATOR_PAGE_DEFAULT_EXHIBITION;
            }
            if (GetResults() != RESULTS_SHOWN) {
                return SPECTATOR_PAGE_DEFAULT_TOURNAMENT;
            }
            return GetPageForSelection(SPECTATOR_PAGE_SCORE_CARDS_SHOWN, SPECTATOR_PAGE_SCORE_CARDS_SHOWN_CAN_SPECTATE);
        }
        if (logic.IsInOrGoesTo(Logic::SPECTATOR_STATE_16) || logic.IsInOrGoesTo(Logic::SPECTATOR_STATE_17)) {
            if (m_mode != MODE_POST_NET_TOURNEY) {
                return SPECTATOR_PAGE_POST_GAME;
            }
            if (isExhibition) {
                return SPECTATOR_PAGE_POST_EXHIBITION;
            }
            return GetPageForSelection(SPECTATOR_PAGE_POST_TOURNAMENT, SPECTATOR_PAGE_POST_TOURNAMENT_CAN_SPECTATE);
        }
    } else if (lbl_825C9A2C == GAME_LOGIC_MATCH) {
        if (GetLogic()->m_state != Logic::MATCH_STATE_32) {
            return GetScore()->IsMatchOver() ? static_cast<int>(SPECTATOR_PAGE_POST_GAME) : kKeepPage;
        }
        if (m_mode != MODE_POST_NET_TOURNEY) {
            return SPECTATOR_PAGE_POST_GAME;
        }
        if (GetResults() == RESULTS_SHOWN) {
            return GetPageForSelection(PLAYER_PAGE_POST_TOURNAMENT, PLAYER_PAGE_POST_TOURNAMENT_CAN_SPECTATE);
        }
    }
    return kKeepPage;
}

/** hudHUD::ChangeSpectatorPage @ 0x822F8530 | size: 0x220 (was SinglesNetworkClient_8530_g) */
void hudHUD::ChangeSpectatorPage(int oldPage, int newPage) {
    // These two lie over the page that was there before.
    if (oldPage == SPECTATOR_PAGE_XBOX_360_HUD_SHOWN || oldPage == SPECTATOR_PAGE_PAUSED) {
        PopPage();
        const int page = GetPage();
        ShowDisplay();
        if (page != newPage) {
            ReplacePage(newPage);
        }
        return;
    }
    if (newPage == SPECTATOR_PAGE_XBOX_360_HUD_SHOWN || newPage == SPECTATOR_PAGE_PAUSED) {
        m_pages.Push(newPage);
        return;
    }
    if (newPage == SPECTATOR_PAGE_DEFAULT_EXHIBITION || newPage == SPECTATOR_PAGE_DEFAULT_TOURNAMENT
        || newPage == SPECTATOR_PAGE_SYNCING) {
        if (GetResults() == RESULTS_UNKNOWN) {
            SetResults(RESULTS_HIDDEN);
        }
        ShowDisplay();
    }
    ReplacePage(newPage);
}

/** hudHUD::UpdateSpectator @ 0x822F7D70 | size: 0x4D8 (was SinglesNetworkClient_7D70_g) */
void hudHUD::UpdateSpectator() {
    MatchFlashLock lock(this);
    const int newPage = FindSpectatorPage();
    const int page = GetPage();
    if (newPage != -1 && newPage != page) {
        ChangeSpectatorPage(page, newPage);
        return;
    }

    const int results = ReadVariable("showOnlineTourneyResults");
    ButtonState* const buttons = g_pInputDataMgr->m_records[g_pInputDataMgr->m_activeIndex].m_pButtons;
    const bool isCameraPressed = CheckButtonPressed(&buttons[BUTTON_CAMERA]);
    const bool isBackPressed = CheckButtonPressed(&buttons[BUTTON_BACK]);
    const bool isTogglePressed = CheckButtonPressed(&buttons[BUTTON_TOGGLE_DISPLAY]);
    const bool isSelectPressed = CheckButtonPressed(&buttons[BUTTON_SELECT]);

    int32_t isDisplayHidden = 0;
    bool wantsGamerCard = false;
    switch (page) {
    case SPECTATOR_PAGE_DEFAULT_EXHIBITION:
        if (results != RESULTS_SHOWN) {
            SetResults(RESULTS_SHOWN);
        }
        GetFlashContext()->ReadInt("toggle_HUD", &isDisplayHidden);
        if (isSelectPressed && isDisplayHidden == 0 && ShowGamerCard()) {
            m_pages.Push(SPECTATOR_PAGE_XBOX_360_HUD_SHOWN);
        }
        if (isCameraPressed) {
            ChangeCamera();
        }
        if (isTogglePressed) {
            ToggleDisplay();
            PlaySelectSound();
        }
        break;
    case SPECTATOR_PAGE_DEFAULT_TOURNAMENT:
        GetFlashContext()->ReadInt("toggle_HUD", &isDisplayHidden);
        if (isSelectPressed && isDisplayHidden == 0) {
            ShowDisplay();
            SetResults(RESULTS_SHOWN);
            PlaySelectSound();
            ReplacePage(SPECTATOR_PAGE_SCORE_CARDS_SHOWN);
            break;
        }
        if (isCameraPressed) {
            ChangeCamera();
        }
        if (isTogglePressed) {
            ToggleDisplay();
            PlaySelectSound();
        }
        break;
    case SPECTATOR_PAGE_SCORE_CARDS_SHOWN:
    case SPECTATOR_PAGE_SCORE_CARDS_SHOWN_CAN_SPECTATE:
        if (isSelectPressed) {
            wantsGamerCard = true;
        } else if (isBackPressed && (page == SPECTATOR_PAGE_SCORE_CARDS_SHOWN || !isCameraPressed)) {
            ShowDisplay();
            SetResults(RESULTS_HIDDEN);
            ReplacePage(SPECTATOR_PAGE_DEFAULT_TOURNAMENT);
        }
        break;
    case SPECTATOR_PAGE_POST_TOURNAMENT:
    case SPECTATOR_PAGE_POST_TOURNAMENT_CAN_SPECTATE:
    case PLAYER_PAGE_POST_TOURNAMENT:
    case PLAYER_PAGE_POST_TOURNAMENT_CAN_SPECTATE: {
        const bool canSpectate =
            page == SPECTATOR_PAGE_POST_TOURNAMENT_CAN_SPECTATE || page == PLAYER_PAGE_POST_TOURNAMENT_CAN_SPECTATE;
        ShowDisplay();
        SetResults(RESULTS_SHOWN);
        if (isBackPressed) {
            AskToQuit();
        } else if (isTogglePressed && !(canSpectate && isCameraPressed)) {
            wantsGamerCard = true;
        }
        break;
    }
    default:
        break;
    }
    if (wantsGamerCard && ShowGamerCard()) {
        m_pages.Push(SPECTATOR_PAGE_XBOX_360_HUD_SHOWN);
    }
}

/** hudHUD::ShowGamerCard @ 0x822F8248 | size: 0x218 (was SinglesNetworkClient_8248_g). Of the chosen player. */
bool hudHUD::ShowGamerCard() {
    constexpr int kNotInAMatch = 3;         // value of gdGameData::m_unk154
    constexpr int kGamerId = 0x60;          // in a gamer

    MatchFlashLock lock(this);
    const int selection = ReadVariable("curPlayerSelection");
    if (g_pGameData->m_gameType == gdGameData::GAME_ONLINE_TOURNAMENT) {
        const netCachedPlayer* const player = hudTournament::FindGamer(g_watchList.m_players[selection]);
        return player != nullptr && OpenGamerCard(player->m_gamer);
    }
    if (g_pGameData->m_gameType == gdGameData::GAME_ONLINE_EXHIBITION) {
        const SpectatorNetworkClient* const client = GetSpectatorClient();
        const int session = pongnet::IsLocalGamerWatching() ? 1 : 0;
        if (pongnet::PongNet::Get()->m_clientIndex != pongnet::PongNet::kSpectator
            || g_pGameData->m_unk154 == kNotInAMatch) {
            return false;
        }
        void* const gamer = pongnet::FindSessionGamer(session, client->m_gamers[selection == 0 ? 0 : 1]);
        return gamer != nullptr && OpenGamerCard(Field<netGamerId>(gamer, kGamerId));
    }
    return false;
}

/** hudHUD::ChangeCamera @ 0x822F8460 | size: 0xD0 (was pg_8460_g). Each shot is used from both sets. */
void hudHUD::ChangeCamera() {
    ActiveCamera* const camera = static_cast<ActiveCamera*>(g_pMatchConfig);
    const int32_t shot = phBoundCapsule_7D90_g(camera);
    if (!g_hasSwitchedShotSet && (shot == 0 || shot == 2 || shot == 3)) {
        g_hasSwitchedShotSet = true;
        camera->SwitchShotSet();
    } else {
        g_hasSwitchedShotSet = false;
        camera->SelectShot(NextCameraShot(shot));
    }
    g_pMotionBlur->m_isCut[g_phFrameIndex] = true;
    pongAudioManager* const sounds = static_cast<pongAudioManager*>(g_pAudioManager);
    sounds->Play2dSound("HUD:CAMERA_CHANGE", sounds->m_pHudGroup, 0, 1.0f, 0.0f);
}

/** hudHUD::AllowsPause @ 0x822F8C40 | size: 0xD0 (was SinglesNetworkClient_8C40_g) */
bool hudHUD::AllowsPause() {
    if (ReadVariable("showOnlineTourneyResults") != RESULTS_SHOWN) {
        return true;
    }
    if (lbl_825C9A2C == GAME_LOGIC_SPECTATOR) {
        return g_pGameData->m_gameType != gdGameData::GAME_ONLINE_TOURNAMENT
               && GetLogic()->m_state < MatchLogicView::SPECTATOR_STATE_POST_GAME;
    }
    return lbl_825C9A2C != GAME_LOGIC_MATCH;
}

// ─────────────────────────────────────────────────────────────────────────────
// Variables of the movie
// ─────────────────────────────────────────────────────────────────────────────

/** hudHUD::SetResults @ 0x822F5458 | size: 0x90 (was SinglesNetworkClient_5458_g) */
void hudHUD::SetResults(int results) {
    SetVariable("showOnlineTourneyResults", results);
}

/** hudHUD::GetResults @ 0x822F54E8 | size: 0x50 (was SinglesNetworkClient_54E8_g) */
int hudHUD::GetResults() {
    return ReadVariable("showOnlineTourneyResults");
}

/** hudHUD::ShowPromptA @ 0x822F5628 | size: 0x128 (was SinglesNetworkClient_5628_g) */
void hudHUD::ShowPromptA(const char* text) {
    ShowText("sm_promptA_isvisble", "t_sm_a_prompt", m_promptA, text);
}

/** hudHUD::ShowPromptB @ 0x822F5750 | size: 0x128 (was SinglesNetworkClient_5750_g) */
void hudHUD::ShowPromptB(const char* text) {
    ShowText("sm_promptB_isvisble", "t_sm_b_prompt", m_promptB, text);
}

/** hudHUD::ShowPromptX @ 0x822F5878 | size: 0x128 (was SinglesNetworkClient_5878_g) */
void hudHUD::ShowPromptX(const char* text) {
    ShowText("sm_promptX_isvisble", "t_sm_x_prompt", m_promptX, text);
}

/** hudHUD::ShowPromptY @ 0x822F59A0 | size: 0x128 (was SinglesNetworkClient_59A0_g) */
void hudHUD::ShowPromptY(const char* text) {
    ShowText("sm_promptY_isvisble", "t_sm_y_prompt", m_promptY, text);
}

/** hudHUD::ShowNoSpectate @ 0x822F5AC8 | size: 0x128 (was SinglesNetworkClient_5AC8_g) */
void hudHUD::ShowNoSpectate(const char* text) {
    ShowText("sm_no_spectate_isvisble", "t_cannot_spectate", m_noSpectateText, text);
}

/** hudHUD::ShowLogo @ 0x822F5BF0 | size: 0x90 (was SinglesNetworkClient_5BF0_g) */
void hudHUD::ShowLogo() {
    SetVariable("sm_logo_isvisble", 1);
}

/** hudHUD::ShowDisplay @ 0x822F5C80 | size: 0x90 (was SinglesNetworkClient_5C80_g) */
void hudHUD::ShowDisplay() {
    SetVariable("toggle_HUD", 0);
}

/** hudHUD::HidePromptA @ 0x822F5D10 | size: 0x90 (was SinglesNetworkClient_5D10_g) */
void hudHUD::HidePromptA() {
    SetVariable("sm_promptA_isvisble", 0);
}

/** hudHUD::HidePromptB @ 0x822F5DA0 | size: 0x90 (was SinglesNetworkClient_5DA0_g) */
void hudHUD::HidePromptB() {
    SetVariable("sm_promptB_isvisble", 0);
}

/** hudHUD::HidePromptX @ 0x822F5E30 | size: 0x90 (was SinglesNetworkClient_5E30_g) */
void hudHUD::HidePromptX() {
    SetVariable("sm_promptX_isvisble", 0);
}

/** hudHUD::HidePromptY @ 0x822F5EC0 | size: 0x90 (was SinglesNetworkClient_5EC0_g) */
void hudHUD::HidePromptY() {
    SetVariable("sm_promptY_isvisble", 0);
}

/** hudHUD::HideNoSpectate @ 0x822F5F50 | size: 0x90 (was SinglesNetworkClient_5F50_g) */
void hudHUD::HideNoSpectate() {
    SetVariable("sm_no_spectate_isvisble", 0);
}

/** hudHUD::HideLogo @ 0x822F5FE0 | size: 0x90 (was SinglesNetworkClient_5FE0_g) */
void hudHUD::HideLogo() {
    SetVariable("sm_logo_isvisble", 0);
}

/** hudHUD::ToggleDisplay @ 0x822F6070 | size: 0xC0 (was SinglesNetworkClient_6070_g) */
void hudHUD::ToggleDisplay() {
    MatchFlashLock lock(this);
    const int isHidden = ReadVariable("toggle_HUD");
    GetFlashContext()->SetInt("toggle_HUD", isHidden == 0 ? 1 : 0);
}

// ─────────────────────────────────────────────────────────────────────────────
// Others in the session
// ─────────────────────────────────────────────────────────────────────────────

/** hudHUD::ShowWaitingForPlayer @ 0x822F4F70 | size: 0x228 (was SinglesNetworkClient_4F70_g) */
void hudHUD::ShowWaitingForPlayer(bool isShown) {
    constexpr int kName = 0x4C;             // in a gamer

    MatchFlashLock lock(this);
    GetFlashContext()->SetInt("waiting", isShown ? 1 : 0);
    if (!isShown) {
        return;
    }
    char format[kLongTextSize];
    CopyLocalizedText("stxt_waiting", format, sizeof(format));

    char genericName[kLongTextSize];
    const char* name = nullptr;
    if (g_pGameData->IsInOnlineSession() && g_pGameData->m_unk154 == 0
        && pongnet::GetGamerRole(pongnet::GetLocalGamer()) == 0) {
        const int32_t opponent = g_pLiveManager->m_opponentPlayer;
        if (void* const gamer = pongnet::GetSessionGamer(0, opponent)) {
            name = &Field<char>(gamer, kName);
        } else if (const netCachedPlayer* const player = hudTournament::FindGamer(opponent)) {
            // The original takes a bad pointer when the opponent is not in this list either.
            name = player->m_name;
        }
    }
    if (name == nullptr) {
        CopyLocalizedText("stxt_generic_player", genericName, sizeof(genericName));
        name = genericName;
    }
    char* const text = m_texts[LINE_WAITING_FOR_PLAYER];
    rage_snprintf(text, kLongTextSize, format, name);
    GetFlashContext()->SetString("t_waiting", text);
}

/** hudHUD::UpdateWaiting @ 0x822F74A0 | size: 0x258 (was SinglesNetworkClient_74A0_g) */
void hudHUD::UpdateWaiting() {
    constexpr int kTextLimit = 0x80;

    const bool isWaiting = g_pGameData->m_gameType == gdGameData::GAME_ONLINE_TOURNAMENT
                           && m_mode == MODE_POST_NET_TOURNEY && !m_bTourneyFinished
                           && hudTournament::GetNextOpponent() == -1;
    int32_t text = WAITING_NONE;
    if (isWaiting) {
        const char* stringId;
        if (!g_watchList.CanWatch()) {
            text = WAITING_TO_FINISH;
            stringId = "stxt_waiting_to_finish";
        } else if (pongnet::IsSessionGamer(pongnet::GetLocalGamer())) {
            text = WAITING_CHOOSE_INTERNAL;
            stringId = "stxt_choose_match_internal";
        } else {
            text = WAITING_CHOOSE_EXTERNAL;
            stringId = "stxt_choose_match_external";
        }
        CopyLocalizedText(stringId, m_texts[LINE_WAITING], kTextLimit);
    }
    if (m_bWaitingShown == isWaiting && m_waitingText == text) {
        return;
    }

    MatchFlashLock lock(this);
    if (isWaiting) {
        GetFlashContext()->SetString("t_waiting", m_texts[LINE_WAITING]);
        GetFlashContext()->SetInt("waiting", 1);
    } else {
        GetFlashContext()->SetInt("waiting", 0);
    }
    m_waitingText = text;
    m_bWaitingShown = isWaiting;
}

/** hudHUD::UpdateDroppedPlayers @ 0x822F6F88 | size: 0x218 (was SinglesNetworkClient_6F88_g) */
void hudHUD::UpdateDroppedPlayers() {
    constexpr float kSecondsPerName = 2.0f;

    if (m_droppedCount <= 0 || !IsQuiet()) {
        return;
    }
    if (m_droppedTimer >= 0.0f) {
        m_droppedTimer -= g_cm_unwarpedFrameTime;
        if (!(m_droppedTimer < 0.0f)) {
            return;
        }
        m_droppedFirst = (m_droppedFirst + 1) % kMaxDropped;
        --m_droppedCount;
    }

    MatchFlashLock lock(this);
    if (m_droppedCount > 0) {
        char format[kLongTextSize];
        CopyLocalizedText("stxt_dropped_player", format, sizeof(format));
        char* const text = m_texts[LINE_DROPPED_PLAYER];
        rage_snprintf(text, kLongTextSize, format, m_droppedNames[m_droppedFirst]);
        GetFlashContext()->SetString("t_dropped_player", text);
        GetFlashContext()->SetInt("DroppedPlayer", 1);
        m_droppedTimer = kSecondsPerName;
    } else {
        GetFlashContext()->SetInt("DroppedPlayer", 0);
    }
}

/** hudHUD::UpdateSpectatorCount @ 0x822F71A0 | size: 0x218 (was SinglesNetworkClient_71A0_g) */
void hudHUD::UpdateSpectatorCount() {
    constexpr int kFirstGamer = 0xEC8;      // in a session

    if (!m_bSpectatorsChanged || !IsQuiet()) {
        return;
    }
    MatchFlashLock lock(this);
    m_bSpectatorsChanged = false;

    int count = 0;
    void* const session = pongnet::GetSession(1);
    if (void* const member = pongnet::Pointer(session, kFirstGamer)) {
        pongnet::SessionGamerNode* node = pongnet::SessionGamerNode::First(session);
        void* const firstGamer = pongnet::ToGamer(member);
        for (; node != nullptr; node = node->Next()) {
            void* const gamer = node->GetGamer();
            if (pongnet::GetGamerRole(gamer) != 0
                && pongnet::GetTournamentMatch(firstGamer) == pongnet::GetTournamentMatch(gamer)) {
                ++count;
            }
        }
    }
    if (count != m_spectatorCount) {
        m_spectatorCount = count;
        GetFlashContext()->SetInt("spectators", count);
    }
}

/** hudHUD::OnSessionEvent @ 0x822F5198 | size: 0x258 (was PongNetRoundRobinCoordinator_5198_g) */
void hudHUD::OnSessionEvent(void* session, int code, void* notification) {
    enum { NOTIFY_GAMER_ADDED = 10, NOTIFY_GAMER_REMOVED = 11 };
    constexpr int kMember = 0x04;           // in the notification
    constexpr int kController = 0x24, kName = 0x4C, kGamerId = 0x60, kIsMember = 0x1C1;     // in a gamer

    if (code != NOTIFY_GAMER_ADDED && code != NOTIFY_GAMER_REMOVED) {
        return;
    }
    if (session == pongnet::GetSession(1)) {
        m_bSpectatorsChanged = true;
        return;
    }
    if (code != NOTIFY_GAMER_REMOVED || session != pongnet::GetSession(0)) {
        return;
    }

    // Tells who of the others has left. For the opponent there is a dialog.
    void* const event = rlEvent_Init(notification, 0, lbl_825DEE68, lbl_825DEE88, 0);
    void* const gamer = pongnet::ToGamer(pongnet::Pointer(event, kMember));
    const char* const name = &Field<char>(gamer, kName);
    if (Field<int32_t>(gamer, kController) >= 0 || name[0] == '\0') {
        return;
    }
    void* const opponent = pongnet::GetSessionGamer(0, g_pLiveManager->m_opponentPlayer);
    if (opponent == nullptr || !Field<bool>(opponent, kIsMember)
        || Field<netGamerId>(gamer, kGamerId) == *PongNetRoundRobinCoordinator_CF68_g(g_pLiveManager)
        || m_droppedCount >= kMaxDropped) {
        return;
    }
    CopyText(m_droppedNames[m_droppedEnd], name, kTextSize);
    ++m_droppedCount;
    m_droppedEnd = (m_droppedEnd + 1) % kMaxDropped;
}

/** hudHUD::HandleSessionEvent @ 0x822F99C0 | size: 0x10 */
void hudHUD::HandleSessionEvent(void* hud, void* session, int code, void* notification) {
    static_cast<hudHUD*>(hud)->OnSessionEvent(session, code, notification);
}

/** hudHUD::OnNetMessage @ 0x822F53F0 | size: 0x68 (was SinglesNetworkClient_53F0_fw) */
void hudHUD::OnNetMessage(void* /*unk*/, int /*connection*/, rage::netBitBuffer* buffer) {
    if (buffer->GetHeaderValue14() == GamerUpdateMessage::s_type.m_id) {
        m_bSpectatorsChanged = true;
    }
}

/** hudHUD::HandleNetMessage @ 0x822F99D0 | size: 0x10 */
void hudHUD::HandleNetMessage(hudHUD* hud, void* unk, int connection, rage::netBitBuffer* buffer) {
    hud->OnNetMessage(unk, connection, buffer);
}
