/**
 * hud_match.cpp — the display over the picture of a match: its life and the messages it gets
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "hud_match.hpp"

#include "game/data/gd_char_data.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/data/gd_options_data.hpp"
#include "game/data/gd_stats_mgr.hpp"
#include "game/camera/replay_data.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_game_modes.hpp"
#include "hud_match_internal.hpp"
#include "movies.hpp"
#include "rage/sys_param.hpp"

using namespace hudMatch;
using pongnet::Field;
using rage::swfCONTEXT;
using rage::swfVALUE;

extern hudHUD* g_pMatchHud;                 // @ 0x82606610
extern void* g_pReplayMgr;                  // @ 0x8271A2EC  gdReplayMgr
extern int g_matchHudVersion;               // @ 0x82606518  from versions.xml
extern sysParam PARAM_nomovies;             // @ 0x825D07CC
sysParam PARAM_nohuddraw("nohuddraw");              // @ 0x825D0704
extern "C" int SinglesNetworkClient_GetPlayerID_E408(void* message, uint32_t reportError);  // @ 0x8225E408

namespace {

constexpr float kHalfPi = 1.57079637f;

/** What the messages of this screen are filtered by, see RegisterMessageSink. */
constexpr uint32_t kMessageSelector = 0x3B6;

/** Properties of the dialogs. */
enum Dialog : int32_t {
    DIALOG_TYPE_QUIT = 6,
    DIALOG_TYPE_CHALLENGE = 10,

    DIALOG_LEAVE_TOURNAMENT = 0x93,
    DIALOG_LEAVE_MATCH = 0x94,
    DIALOG_LEAVE_WATCHED_MATCH = 0x9C,
    DIALOG_LEAVE_RANKED_MATCH = 0x9F,
    DIALOG_NEW_CHALLENGER = 0xA3,

    PROMPT_CHALLENGE = 0x13,
    ANSWER_YES = 1,
};

/** A text that is given to the movie once. */
struct HudText {
    const char* m_id;               // in the string table
    const char* m_variable;         // of the movie
    int m_line;                     // of hudHUD::m_texts
    int m_lineCount;
};
const HudText kTexts[] = {
    {"stxt_score", "stxt_score", 0, 1},
    {"stxt_service", "stxt_service", 1, 1},
    {"stxt_fault", "t_fault", 2, 1},
    {"stxt_match_point", "t_match_point", 3, 1},
    {"stxt_game_point", "t_game_point", 4, 1},
    {"stxt_deuce", "t_deuce", 5, 1},
    {"stxt_out", "t_out", 6, 1},
    {"stxt_let", "t_let", 7, 1},
    {"stxt_net", "t_net", 8, 1},
    {"stxt_wins", "t_wins", 9, 1},
    {"stxt_final_score", "t_final_score", 10, 1},
    {"stxt_game_over", "t_game_over", 11, 1},
    {"stxt_match_over", "t_match_over", 12, 1},
    {"stxt_continue", "t_continue", 13, 1},
    {"stxt_rematch", "t_rematch", 14, 1},
    {"stxt_character_select", "t_character_select", 15, 1},
    {"stxt_hud_quit", "t_quit", 16, 1},
    {"stxt_stats_title", "t_stats_title", 17, 1},
    {"stxt_games_won", "t_games_won", 18, 1},
    {"stxt_replay_button", "t_replay_button", 56, 1},
    {"stxt_longest_rally", "t_longest_rally", 19, 1},
    {"stxt_points_from_serves", "t_point_off_serves", 36, 1},
    {"stxt_itz_shots", "t_itz_shots", 21, 1},
    {"stxt_points_from_itzs", "t_points_from_itz", 37, 1},
    {"stxt_returned_itzs", "t_returned_itz_shots", 38, 1},
    {"stxt_forehand_shots", "t_forehand_shots", 24, 1},
    {"stxt_backhand_shots", "t_backhand_shots", 25, 1},
    {"stxt_points_from_forehand", "t_points_off_forehand", 39, 1},
    {"stxt_points_from_backhand", "t_points_off_backhand", 40, 1},
    {"stxt_points_from_topspin", "t_points_from_topspin", 28, 1},
    {"stxt_points_from_rightspin", "t_points_from_sidespin_rt", 41, 1},
    {"stxt_points_from_leftspin", "t_points_from_sidespin_lft", 42, 1},
    {"stxt_points_from_backspin", "t_points_from_backspin", 31, 1},
    {"stxt_points_from_smash", "t_smash_points", 43, 1},
    {"stxt_smash_shots", "t_smash_shots", 44, 1},
    {"stxt_num_saves", "t_number_of_saves", 45, 1},
    {"stxt_points_from_saves", "t_points_from_saves", 33, 1},
    {"stxt_largest_point_lead", "t_largest_point_lead", 34, 1},
    {"stxt_deuces", "t_deuce_situations", 46, 1},
    {"stxt_skip_replay", "t_skip_replay", 57, 1},
    {"stxt_rally", "t_rally", 58, 1},
    {"stxt_intensity", "t_intensity", 59, 1},
    {"stxt_focus", "t_focus", 60, 1},
    {"stxt_accept", "t_accept", 61, 1},
    {"stxt_soft_shots", "t_soft_shots", 62, 1},
    {"stxt_faults", "t_faults", 63, 1},
    {"stxt_tourney_movie_title", "t_Endtourney_title", 64, 1},
    {"stxt_tie_game", "t_tie_game", 70, 1},
    {"stxt_tie_round", "t_tie_round", 71, 1},
    {"stxt_view_unlocked", "t_view_unlocked", 72, 2},
    {"stxt_final", "t_final", 74, 1},
    {"stxt_new_challenger", "t_new_challenger", 75, 1},
    {"stxt_press_start_to_join", "t_press_start", 76, 1},
    {"stxt_tournament_finished", "t_tournamnet_finished", 77, 2},
    {"stxt_tournament_tied", "t_tournament_tied", 79, 2},
    {"stxt_replay_slowmo", "t_slow_motion", 85, 1},
    {"stxt_replay_next_cam", "t_next_camera", 86, 1},
    {"stxt_replay_prev_cam", "t_previous_camera", 87, 1},
    {"stxt_replay_restart", "t_restart_replay", 88, 1},
    {"stxt_replay_controls", "t_replay_controls", 89, 1},
    {"stxt_wins_the_game", "t_wins_game", 81, 1},
    {"stxt_wins_the_match", "t_wins_match", 82, 1},
    {"stxt_wins_tournament", "t_wins_tournament", 83, 1},
    {"stxt_wins_the_circuit", "t_wins_circuit", 84, 1},
    {"stxt_spectator_count", "t_spectators", 55, 1},
    {"stxt_hud_time_expired", "t_time_up", 90, 1},
    {"stxt_aces", "t_aces", 91, 1},
    {"stxt_matches_won", "t_matches_won", 92, 2},
};

/** Makes the functions of an element of the spectator's pages from two methods. */
template <void (hudHUD::*Method)(const char*)> void CallWithText(void* hud, const char* text) {
    (static_cast<hudHUD*>(hud)->*Method)(text);
}
template <void (hudHUD::*Method)()> void CallShow(void* hud, const char* /*text*/) {
    (static_cast<hudHUD*>(hud)->*Method)();
}
template <void (hudHUD::*Method)()> void CallHide(void* hud) {
    (static_cast<hudHUD*>(hud)->*Method)();
}

void Connect(SpectatorHudElement& element, hudHUD* hud, void (*show)(void*, const char*), void (*hide)(void*)) {
    element.m_pShowObject = hud;
    element.m_pShow = show;
    element.m_pHideObject = hud;
    element.m_pHide = hide;
}

dialogRequest MakeRequest(hudHUD* hud, void (*onAnswer)(hudHUD*), int type, int id, int prompt, int controller) {
    dialogRequest request;
    request.m_type = type;
    request.m_dialogId = id;
    request.m_promptText = prompt;
    request.m_buttonCount = 2;
    request.m_callback.m_object = hud;
    request.m_callback.m_function = reinterpret_cast<void*>(onAnswer);
    request.m_callback.m_kind = netCallback::kPlain;
    request.m_controller = controller;
    return request;
}

/** Puts a handler of messages before the others. Expanded inline in the original. */
void RegisterMessageHandler(void* liveManager, snMessageHandler* handler) {
    constexpr int kConnectionManager = 0x40;
    constexpr int kFirst = 0x2E4, kLast = 0x2E8, kCount = 0x2EC;
    uint32_t& first = Field<uint32_t>(liveManager, kFirst);

    if (first != 0) {
        auto* const next = static_cast<snMessageHandler*>(pongnet::FromGuest(first));
        handler->m_pPrevious = next->m_pPrevious;
        if (handler->m_pPrevious != nullptr) {
            handler->m_pPrevious->m_pNext = handler;
        } else {
            first = pongnet::ToGuest(handler);
        }
        next->m_pPrevious = handler;
        handler->m_pNext = next;
    } else {
        first = pongnet::ToGuest(handler);
        Field<uint32_t>(liveManager, kLast) = pongnet::ToGuest(handler);
        handler->m_pNext = nullptr;
        handler->m_pPrevious = nullptr;
    }
    ++Field<int32_t>(liveManager, kCount);
    handler->m_pManager = &Field<uint8_t>(liveManager, kConnectionManager);
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Life of the screen
// ─────────────────────────────────────────────────────────────────────────────

/** hudHUD::hudHUD @ 0x822EDB58 | size: 0x338 (was SinglesNetworkClient_DB58_g) */
hudHUD::hudHUD()
    : m_unkAC(0),
      m_server(-1),
      m_skipDelay(0.0f),
      m_challenger(-1),
      m_bIsShown(true),
      m_bIsFirstEnter(true),
      m_replayButtonTimer(-1.0f),
      m_bMetersShown(true),
      m_metersAlpha(0.0f),
      m_serveMeterScale(100),
      m_focusColors{0xB2373D, -0x2A00, static_cast<int32_t>(0xFF218C21)},
      m_specialFocusColor(static_cast<int32_t>(0xFF218C21)),
      m_winner(-1),
      m_bTourneyFinished(false),
      m_bLet(false),
      m_bCountsRally(false),
      m_serveMeterX(0.0f),
      m_serveMeterY(0.0f),
      m_unkFC(false),
      m_unk100(0.0f),
      m_unkD84(0.0f),
      m_pUnkD98(nullptr),
      m_mode(MODE_NONE),
      m_spectatorMode(SPECTATOR_NONE),
      m_unkDA8(false),
      m_bUnlocksShown(false),
      m_unlockController(-1),
      m_round(0),
      m_roundDelay(0),
      m_unkDB8(true),
      m_savedResults(RESULTS_NOT_SAVED),
      m_bPostGameDone(false),
      m_bPostMatchDone(false),
      m_droppedEnd(0),
      m_droppedFirst(0),
      m_droppedCount(0),
      m_droppedTimer(-1.0f),
      m_spectatorCount(0),
      m_bTimeIsUp(false),
      m_bWaitingShown(false),
      m_bSpectatorsChanged(false),
      m_waitingText(WAITING_NONE) {
    for (hudGamertag& gamertag : m_gamertags) {
        gamertag.ClearName();
        gamertag.Reset(false);
    }

    m_pMovieInfo = new FlashMovieInfo("Pong_HUD_001", 2000, 0x2000);
    m_pMovieInfo->m_eventCount = 100;
    m_pMovieInfo->m_objectCount = 1000;
    m_pUnkD98 = ::operator new(1);

    for (int i = 0; i < kPlayerCount; ++i) {
        m_playerNames[i][0] = '\0';
        m_pulsePhases[i] = kHalfPi;
        m_focusPulsePhases[i] = kHalfPi;
    }
    m_texts[1][0] = '\0';
    m_texts[0][0] = '\0';
    RegisterMessageSink(this, kMessageSelector);
    m_sortKey = 1.0f;
    g_pMatchHud = this;
}

/** hudHUD::~hudHUD @ 0x822EDE90 | size: 0x4C (body 0x822EDEE0, 0x130) */
hudHUD::~hudHUD() {
    g_pMatchHud = nullptr;
    delete m_pMovieInfo;
    ::operator delete(m_pUnkD98);
    for (SpectatorHudElement& element : g_spectatorHudElements) {
        element.m_pShowObject = nullptr;
        element.m_pShow = nullptr;
        element.m_pHideObject = nullptr;
        element.m_pHide = nullptr;
    }
}

/** hudHUD::LoadMovie @ 0x822EE010 | size: 0xD0 (was SinglesNetworkClient_E010_gen) */
void hudHUD::LoadMovie() {
    Load(g_matchHudVersion + 50);

    netCallback callback;
    callback.m_object = this;
    callback.m_function = reinterpret_cast<void*>(DrawMovie);
    callback.m_kind = netCallback::kWithEvent;
    ConnectSpectatorElements();
    MatchFlashLock lock(this);
    GetFlashContext()->m_drawCallback = callback;
}

/** hudHUD::ConnectSpectatorElements @ 0x822EE0E0 | size: 0x188 (was rage_E0E0) */
void hudHUD::ConnectSpectatorElements() {
    m_pages.Load();
    SpectatorHudElement* const elements = g_spectatorHudElements;
    Connect(elements[0], this, CallShow<&hudHUD::ShowLogo>, CallHide<&hudHUD::HideLogo>);
    Connect(elements[1], this, CallWithText<&hudHUD::ShowPromptA>, CallHide<&hudHUD::HidePromptA>);
    Connect(elements[2], this, CallWithText<&hudHUD::ShowPromptX>, CallHide<&hudHUD::HidePromptX>);
    Connect(elements[3], this, CallWithText<&hudHUD::ShowPromptY>, CallHide<&hudHUD::HidePromptY>);
    Connect(elements[4], this, CallWithText<&hudHUD::ShowPromptB>, CallHide<&hudHUD::HidePromptB>);
    Connect(elements[5], this, CallWithText<&hudHUD::ShowNoSpectate>, CallHide<&hudHUD::HideNoSpectate>);
}

/** hudHUD::OnEnter @ 0x822EF778 | size: 0x8B8. Starts the display for a match. */
void hudHUD::OnEnter() {
    AdvanceOneFrame();
    MatchFlashLock lock(this);
    swfCONTEXT* const movie = GetFlashContext();
    {
        FlashLock brightnessLock(this);
        m_backgroundBrightness = 1.0f;
    }

    movie->SetInt("aspect", GetMovieAspect());
    movie->SetInt("RALLY_COUNT_THRESHOLD", g_pGameData->m_rallyThreshold);
    movie->SetInt("GLOBAL_GAME_TYPE", g_pGameData->m_gameType);
    movie->SetInt("online", g_pGameData->IsOnlineMatch() ? 1 : 0);
    movie->SetInt("lang", g_pOptionsData->m_values.m_language);
    movie->SetInt("flashingFocus", 0);
    movie->SetInt("spectating", 0);

    if (lbl_825C9A2C == GAME_LOGIC_SPECTATOR) {
        SetUpSpectator();
        movie->SetArrayElement("GLOBAL_CONTROLLER", 0, swfVALUE(g_pInputDataMgr->m_activeIndex));
        movie->SetArrayElement("GLOBAL_CONTROLLER", 1, swfVALUE(-1));
    } else {
        for (int i = 0; i < kPlayerCount; ++i) {
            const int32_t controller = IsHuman(i) ? g_pInputDataMgr->m_playerControllers[i] : -1;
            movie->SetArrayElement("GLOBAL_CONTROLLER", i, swfVALUE(controller));
        }
    }
    movie->SetInt("iReset", 1);
    movie->SetInt("waiting", 0);
    ShowMeters(true, false);
    m_metersAlpha = 0.0f;
    SetPlayerNames();
    SetGames(0, 0);

    constexpr int kOnlineTournamentGames = 4;
    movie->SetInt("gamesPerMatch", g_pGameData->m_gameType == gdGameData::GAME_ONLINE_TOURNAMENT
                                       ? kOnlineTournamentGames
                                       : g_pGameData->m_gamesToWin);
    movie->SetInt("SPECTATOR_MODE", m_spectatorMode != SPECTATOR_NONE ? 1 : 0);
    m_roundNumberText[0] = '\0';
    movie->SetString("t_round_number", m_roundNumberText);
    SetResults(RESULTS_UNKNOWN);
    if (m_spectatorMode == SPECTATOR_WATCHING) {
        ReplacePage(SPECTATOR_PAGE_SYNCING);
    }

    m_skipDelay = 0.0f;
    m_unkAC = 0;
    m_server = -1;
    m_challenger = -1;
    m_bIsShown = true;
    m_replayButtonTimer = -1.0f;
    m_mode = MODE_NONE;
    m_bGamePoint = false;
    m_bMatchPoint = false;
    m_bDeuce = false;
    m_unkDA8 = false;
    m_winner = -1;
    m_bTourneyFinished = false;
    if (g_pGameData->m_gameType == gdGameData::GAME_ONLINE_TOURNAMENT) {
        UpdateRound(false);
    }
    ShowReplayButton(false);
    movie->SetInt("pressStartP1", 0);
    movie->SetInt("pressStartP2", 0);

    if (m_bIsFirstEnter) {
        m_bIsFirstEnter = false;
        EnableControllers();
        SetTexts();
    }
    SetGamertagNames(false);
    AdvanceOneFrame();

    m_droppedTimer = -1.0f;
    m_droppedEnd = 0;
    m_droppedFirst = 0;
    if (m_droppedCount > 0) {
        m_droppedCount = 0;
    }
    movie->SetInt("DroppedPlayer", 0);
    if (m_spectatorCount > 0) {
        m_spectatorCount = 0;
    }
    movie->SetInt("spectators", 0);
    m_bTimeIsUp = false;
    m_bWaitingShown = false;
    m_bSpectatorsChanged = g_pGameData->IsOnlineMatch();
    ConnectHandlers();
}

/** Expanded inline in OnEnter in the original. */
void hudHUD::SetPlayerNames() {
    for (int i = 0; i < kPlayerCount; ++i) {
        const int character = GetCharacter(i);
        if (character < 0) {
            continue;
        }
        CopyCharacterName(character, m_playerNames[i]);
        GetFlashContext()->SetArrayElement("sPlayerNames", i, swfVALUE(static_cast<const char*>(m_playerNames[i])));
    }
}

/** Expanded inline in OnEnter in the original. */
void hudHUD::ConnectHandlers() {
    if (m_matchHandler.m_pList == nullptr) {
        m_matchHandler.m_pObject = this;
        m_matchHandler.m_pFunction = HandleSessionEvent;
        snSessionEventHandler::Register(pongnet::GetSession(0), &m_matchHandler);
    }
    if (m_spectatorHandler.m_pList == nullptr) {
        m_spectatorHandler.m_pObject = this;
        m_spectatorHandler.m_pFunction = HandleSessionEvent;
        snSessionEventHandler::Register(pongnet::GetSession(1), &m_spectatorHandler);
    }
    if (m_messageHandler.m_pManager == nullptr) {
        m_messageHandler.m_pObject = this;
        m_messageHandler.m_pFunction = reinterpret_cast<void*>(HandleNetMessage);
        RegisterMessageHandler(g_pLiveManager, &m_messageHandler);
    }
}

/** hudHUD::SetTexts @ 0x822F1558 | size: 0x102C (was ref_sys_1558) */
void hudHUD::SetTexts() {
    if (GetFlashContext() == nullptr) {
        return;
    }
    for (const HudText& text : kTexts) {
        char* const buffer = m_texts[text.m_line];
        CopyLocalizedText(text.m_id, buffer, text.m_lineCount * kTextSize);
        GetFlashContext()->SetString(text.m_variable, buffer);
    }
    CopyLocalizedText("stxt_round", m_roundText, sizeof(m_roundText));
}

/** hudHUD::Draw @ 0x822F0030 | size: 0x40 */
void hudHUD::Draw() {
    if (m_bIsShown && !PARAM_nohuddraw.IsSet()) {
        hudFlashBase::Draw();
    }
}

/** hudHUD::DrawMovie @ 0x822EE268 | size: 0x88 (was SinglesNetworkClient_E268_p42) */
void hudHUD::DrawMovie(hudHUD* hud, const int32_t* callbackNumber) {
    if (*callbackNumber == 0 && hud->m_mode == MODE_POST_TOURNEY && hud->m_bMovieStarted && !PARAM_nomovies.IsSet()
        && g_pMovieMgr->m_isEnabled && g_pMovieMgr->m_pMovie != nullptr) {
        g_pMovieMgr->m_pMovie->Draw(0);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Dialogs
// ─────────────────────────────────────────────────────────────────────────────

/** hudHUD::AskChallenger @ 0x822F4B50 | size: 0x148 (was game_4B50). Somebody else wants to play. */
void hudHUD::AskChallenger(int controller) {
    dialogRequest request =
        MakeRequest(this, OnChallengeAnswer, DIALOG_TYPE_CHALLENGE, DIALOG_NEW_CHALLENGER, PROMPT_CHALLENGE, controller);
    request.m_unk34 = true;
    g_pDialogManager->Add(request, true, nullptr);
    g_pDialogManager->EnterDialogState();
}

/** hudHUD::OnChallengeAnswer @ 0x822F4C98 | size: 0x70 (was SinglesNetworkClient_4C98_g) */
void hudHUD::OnChallengeAnswer(hudHUD* hud) {
    if (g_pDialogManager->m_unk0C == ANSWER_YES) {
        hud->GetFlashContext()->SetInt("newChallenger", 1);
    } else {
        hud->m_challenger = -1;
    }
}

/** hudHUD::AskToQuit @ 0x822F6288 | size: 0x1E8 (was game_6288) */
void hudHUD::AskToQuit() {
    dialogRequest request =
        MakeRequest(this, OnQuitAnswer, DIALOG_TYPE_QUIT, DIALOG_LEAVE_MATCH, 1, g_pInputDataMgr->m_activeIndex);
    m_mode = MODE_NONE;
    pongnet::PongNetGameModeCoordinator* const coordinator = pongnet::PongNet::Get()->m_pGameModes->m_pCoordinator;
    if (pongnet::IsLocalGamerWatching()) {
        request.m_dialogId = DIALOG_LEAVE_WATCHED_MATCH;
    } else if (coordinator != nullptr && coordinator->IsFinished()) {
        request.m_dialogId = DIALOG_LEAVE_TOURNAMENT;
    } else if (pongnet::IsRankedMatch()) {
        request.m_dialogId = DIALOG_LEAVE_RANKED_MATCH;
    }
    g_pDialogManager->Add(request, true, nullptr);
    g_pDialogManager->EnterDialogState();
}

/** hudHUD::OnQuitAnswer @ 0x822F6470 | size: 0xE8 (was SinglesNetworkClient_6470_g) */
void hudHUD::OnQuitAnswer(hudHUD* hud) {
    constexpr int32_t kQuitOnlineMatch = 4;

    MatchFlashLock lock(hud);
    if (g_pDialogManager->m_unk0C == ANSWER_YES) {
        hud->m_mode = MODE_NONE;
        PostGameMessage(msgUI::kPostMatchUIEnd, kTargetMenus, 0, nullptr);
        g_pGameData->m_quitReason = kQuitOnlineMatch;
        g_pGameData->m_bQuitRequested = true;
        PostGameMessage(pongnet::IsLocalGamerWatching() ? msgGame::kQuitSpectator : msgGame::kQuitMatch, kTargetGame, 0,
                        nullptr);
    } else {
        hud->m_mode = MODE_POST_NET_TOURNEY;
        hud->SetResults(RESULTS_SHOWN);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Messages
// ─────────────────────────────────────────────────────────────────────────────

/** Tells the movie one thing that is over at once. Expanded inline in the original. */
void hudHUD::SetFlag(const char* name) {
    MatchFlashLock lock(this);
    GetFlashContext()->SetInt(name, 1);
}

/** Gives the movie one of its constants. Expanded inline in the original; the lock is the caller's. */
void hudHUD::SetMode(const char* constantName) {
    int32_t mode = 0;
    if (GetFlashContext()->ReadInt(constantName, &mode)) {
        GetFlashContext()->SetInt("iMode", mode);
    }
}

/** A player has got a point. Expanded inline in the original. */
void hudHUD::OnScore(int player) {
    MatchFlashLock lock(this);
    SetScore(player, GetScore()->m_points[player], true);
    SetRallyCommand(GetFlashContext(), RALLY_STOP);
}

/** Expanded inline in the original. */
void hudHUD::OnReplay() {
    m_mode = MODE_REPLAY;
    MatchFlashLock lock(this);
    ShowMeters(false, false);
    SetMode("iMODE_REPLAY");

    // In an online match the one who may skip the replay is chosen; the others wait.
    bool isOtherChoosing = false;
    if (g_pGameData->IsOnlineMatch()) {
        const gdReplayMgr* const replay = static_cast<const gdReplayMgr*>(g_pReplayMgr);
        if (replay->m_unk68CFC) {
            const int winner = g_pStatsMgr->m_pointWinner;
            isOtherChoosing = winner >= 0 && g_pGameData->m_controlModes[winner] == gdGameData::CONTROL_REMOTE;
        } else {
            isOtherChoosing = replay->m_unk68D00 == 1;
        }
    }
    GetFlashContext()->SetInt("hideReplayPrompt", isOtherChoosing ? 1 : 0);
    if (isOtherChoosing && lbl_825C9A2C != GAME_LOGIC_SPECTATOR) {
        ShowWaitingForPlayer(true);
    }
}

/** Offers a replay after a moment, unless one is coming anyway. Expanded inline in the original. */
void hudHUD::OnPointOver() {
    const bool isWatching = g_pGameData->m_gameType == gdGameData::GAME_ONLINE_TOURNAMENT
                            || lbl_825C9A2C == GAME_LOGIC_SPECTATOR;
    const gdReplayMgr* const replay = static_cast<const gdReplayMgr*>(g_pReplayMgr);
    const bool isReplayWanted = replay->m_unk68CFC || replay->m_unk68CFD;
    if (!isReplayWanted && !isWatching && !GetScore()->m_isForfeited && !m_bLet) {
        m_replayButtonTimer = 0.0f;
    }
}

/** hudHUD::OnMessage @ 0x822F0070 | size: 0x1398 (was SinglesNetworkClient_0070_gen) */
void hudHUD::OnMessage(const pongMessage* message) {
    switch (message->m_id) {
    case msgInline::kEnvelopeCutIn:
        if (m_bMetersShown) {
            ShowMeters(false, true);
            m_unkDA8 = true;
        }
        break;
    case msgInline::kEnvelopeCutOut:
        if (m_unkDA8) {
            ShowMeters(true, true);
        }
        break;
    case msgInline::kEnvelopeTransitionOutStart:
        if (m_unkDA8) {
            ShowMeters(true, false);
        }
        break;
    case msgGame::kEnterPreGame: {
        MatchFlashLock lock(this);
        int32_t resetsScores;
        Message_ReadArguments(message, "i", &resetsScores);
        if (resetsScores != 0) {
            for (int i = 0; i < kPlayerCount; ++i) {
                SetScore(i, 0, true);
            }
        }
        if (m_spectatorMode == SPECTATOR_WATCHING && m_savedResults != RESULTS_NOT_SAVED) {
            SetResults(m_savedResults);
            GetFlashContext()->SetInt("hideScorecards", 0);
            m_savedResults = RESULTS_NOT_SAVED;
        }
        break;
    }
    case msgGame::kGameWinnerA:
        SetGameWinner(0);
        m_winner = 0;
        break;
    case msgGame::kGameWinnerB:
        SetGameWinner(1);
        m_winner = 1;
        break;
    case msgGame::kMatchWinnerA:
        SetMatchWinner(0);
        m_winner = 0;
        break;
    case msgGame::kMatchWinnerB:
        SetMatchWinner(1);
        m_winner = 1;
        break;
    case msgGame::kMatchTie:
        m_winner = -1;
        break;
    case msgGame::kPointScoredA:
        OnScore(0);
        break;
    case msgGame::kPointScoredB:
        OnScore(1);
        break;
    case msgGame::kReadyServeA:
        SetServer(0);
        break;
    case msgGame::kReadyServeB:
        SetServer(1);
        break;
    case msgGame::kStartServeMeter: {
        MatchFlashLock lock(this);
        StartServeMeter();
        m_unk100 = 0.0f;
        break;
    }
    case msgGame::kStopServeMeter:
    case msgGame::kServeToss:
        StopServeMeter();
        break;
    case msgGame::kServeLet:
        m_replayButtonTimer = -1.0f;
        m_bLet = true;
        SetFlag("iLet");
        break;
    case msgGame::kReturnOutA:
    case msgGame::kReturnOutB:
        SetFlag("iOut");
        break;
    case msgGame::kSetScores: {
        int32_t points1 = 0;
        int32_t points2 = 0;
        Message_ReadArguments(message, "ii", &points1, &points2);
        MatchFlashLock lock(this);
        SetScore(0, points1, false);
        SetScore(1, points2, false);
        break;
    }
    case msgGame::kRallyCount: {
        int32_t count = 0;
        Message_ReadArguments(message, "i", &count);
        SetRallyCount(count);
        break;
    }
    case msgGame::kSetGames: {
        int32_t games1 = 0;
        int32_t games2 = 0;
        Message_ReadArguments(message, "ii", &games1, &games2);
        SetGames(games1, games2);
        break;
    }
    case msgGame::kEnterPreMatch: {
        m_mode = MODE_MATCH_INTRO;
        MatchFlashLock lock(this);
        SetMode("iMODE_MATCH_INTRO");
        break;
    }
    case msgGame::kEnterPreServe: {
        m_mode = MODE_GAME_PLAY;
        ShowMeters(true, false);
        ShowGamertags(true);
        for (int i = 0; i < kPlayerCount; ++i) {
            m_gamertags[i].Reset(i == 1);
        }
        MatchFlashLock lock(this);
        SetMode("iMODE_GAME_PLAY");
        SetRallyCommand(GetFlashContext(), RALLY_START);
        break;
    }
    case msgGame::kEnterReplay:
        OnReplay();
        break;
    case msgGame::kExitReplay: {
        m_mode = MODE_NONE;
        MatchFlashLock lock(this);
        SetMode("iMODE_GAME_PLAY");
        ShowWaitingForPlayer(false);
        break;
    }
    case msgGame::kEnterPostPoint:
        OnPointOver();
        break;
    case msgGame::kExitPostPtCS:
    case msgGame::kRequestReplay:
    case msgIntensity::kShowReplay:
        m_replayButtonTimer = -1.0f;
        ShowReplayButton(false);
        break;
    case msgGame::kReturnNetA:
    case msgGame::kReturnNetB:
        ShowNet();
        break;
    case msgGame::kMatchPointA:
    case msgGame::kMatchPointB:
        m_bMatchPoint = true;
        break;
    case msgGame::kGamePointA:
    case msgGame::kGamePointB:
        m_bGamePoint = true;
        break;
    case msgGame::kDeuce:
        m_bDeuce = true;
        break;
    case msgGame::kServeFault:
        SetFlag("iFault");
        break;
    case msgUI::kPostGameUIBegin:
        ShowPostGame();
        break;
    case msgUI::kPostMatchUIBegin:
        ShowPostMatch();
        break;
    case msgUI::kPostTourneyUIBegin:
        ShowPostTourney(SinglesNetworkClient_GetPlayerID_E408(const_cast<pongMessage*>(message), 1));
        break;
    case msgUI::kItemUnlocked:
        SetFlag("iUnlock");
        break;
    case msgGame::kWaitingForPeerToFinishIntro:
        ShowWaitingForPlayer(true);
        break;
    case msgGame::kDoneWaitingForPeerToFinishIntro:
        ShowWaitingForPlayer(false);
        break;
    case msgCS::kSceneStart:
        ShowMeters(false, false);
        ShowGamertags(false);
        break;
    case msgNet::kInternalSpectatorJoinSucceeded: {
        Leave(msgUI::kPostMatchUIEnd);
        MatchFlashLock lock(this);
        SetResults(RESULTS_UNKNOWN);
        break;
    }
    case msgNet::kSpectatorPostGameUIEnd:
        SetFlag("iSkipPostGameMsg");
        break;
    case msgNet::kTourneyNextMatchReady:
        Leave(msgUI::kPostMatchUIEnd);
        break;
    case msgPlyr::kEnterServeReady:
        ShowGamertags(false);
        break;
    case msgUI::kUserSignedIn:
    case msgUI::kUserSignedOut:
        SetGamertagNames(true);
        break;
    case msgUI::kJumpToPostNetTourney:
        rage_debugLog("MRB- got msgUI::kJumpToPostNetTourney -- setting hudMode = kPostNetTourney");
        m_mode = MODE_POST_NET_TOURNEY;
        break;
    default:
        break;
    }
}
