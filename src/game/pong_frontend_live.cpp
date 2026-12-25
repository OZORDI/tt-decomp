/**
 * pong_frontend_live.cpp — online part of the front end: its pages, the sign-in and joining from a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * See also pong_frontend_live_search.cpp, _lobby.cpp, _start.cpp and _results.cpp.
 */

#include "pong_frontend_live_internal.hpp"

#include "dialog/dialog_manager.hpp"
#include "misc/pong_save_file.hpp"
#include "ui/hud_front_end.hpp"
#include "ui/localized_text.hpp"
#include "xam/xapi.h"

extern "C" uint32_t GetTickCount();                         // @ 0x82566F98

frontendLiveTexts g_liveTexts;                              // @ 0x82601E60

using namespace frontendLive;

namespace {

/** The console shows its own screen to sign in, and the game waits until it is gone. */
enum SignInState : int32_t { SIGNIN_NONE = 0, SIGNIN_REQUESTED = 1, SIGNIN_SHOWN = 2 };
int32_t s_signInState = SIGNIN_NONE;                        // @ 0x82606618
uint32_t s_signInDeadline = 0;                              // @ 0x8260661C
constexpr uint32_t kSignInDelay = 1500;                     // milliseconds, for the live manager to notice it
constexpr int kSignInSleep = 16;

/** Why somebody may not play online, see pongLiveManager_CheckOnline. */
enum OnlineError : int32_t {
    ERROR_NO_PRIVILEGE = 1,
    ERROR_IS_GUEST = 2,
    ERROR_NOT_SIGNED_IN = 3,
    ERROR_NOT_ON_LIVE = 4,
};

/** Numbers of the texts. */
enum DialogId : int32_t {
    DIALOG_SIGN_IN = 0x23,
    DIALOG_NOT_AUTHORIZED = 0x49,
    DIALOG_CONNECTION_LOST = 0xB9,
    DIALOG_GUEST = 0xBB,
};
constexpr int kSignInDialogType = 5;
constexpr int kErrorDialogType = 6;
constexpr int kPromptContinue = 2;          // names of the buttons
constexpr int kPromptSignIn = 6;
constexpr int kAnswerYes = 1;

constexpr int kHudJoinDelay = 5;            // frames before the old session is left for good
constexpr int kPageComplete = 4;            // STATE_ACTION of the movie, a conclusion from the use

/** Tells the user about a problem. */
void ShowError(int32_t dialogId, int controller) {
    dialogRequest request;
    request.m_type = kErrorDialogType;
    request.m_dialogId = dialogId;
    request.m_promptText = kPromptContinue;
    request.m_controller = controller;
    request.m_pausesGame = true;
    g_pDialogManager->Add(request, true, nullptr);
    g_pDialogManager->EnterDialogState();
}

void SetAllPresencesToDefault() {
    for (int i = 0; i < kControllerCount; ++i) {
        g_pLiveManager->m_presence.SetDefault(g_pLiveManager->GetGamer(i));
    }
}

}  // namespace

/** pongFrontendLive::pongFrontendLive @ 0x822FBA38 | size: 0x270 */
pongFrontendLive::pongFrontendLive() {
    constexpr uint32_t kSelector = 0x90;    // see RegisterMessageSink
    RegisterMessageSink(this, kSelector);
    m_pHudJoin = new pongLiveManager::JoinRequest();

    CopyLocalizedText("stxt_spectators_on", g_liveTexts.m_spectatorsOn, frontendLiveTexts::kSize);
    CopyLocalizedText("stxt_spectators_off", g_liveTexts.m_spectatorsOff, frontendLiveTexts::kSize);
    CopyLocalizedText("stxt_gpm_1of1", g_liveTexts.m_oneGame, frontendLiveTexts::kSize);
    CopyLocalizedText("stxt_gpm_2of3", g_liveTexts.m_threeGames, frontendLiveTexts::kSize);
    CopyLocalizedText("stxt_gpm_3of5", g_liveTexts.m_fiveGames, frontendLiveTexts::kSize);
    CopyLocalizedText("stxt_round", g_liveTexts.m_round, frontendLiveTexts::kSize);
    CopyLocalizedText("stxt_final", g_liveTexts.m_final, frontendLiveTexts::kSize);
}

/** pongFrontendLive::~pongFrontendLive @ 0x822FBCA8 | size: 0xA8 — does not take the sink off the list */
pongFrontendLive::~pongFrontendLive() {
    delete m_pHudJoin;
    m_pHudJoin = nullptr;
}

/** pongFrontendLive::Process @ 0x822FD3F0 | size: 0x190 */
void pongFrontendLive::Process(const pongMessage* message) {
    // The front end is the only state that clears the picture.
    if (message->m_id == msgUI::kUserSignedOut) {
        int32_t controller;
        Message_ReadArguments(message, "i", &controller);
        m_hasAskedToSignIn[controller] = false;
    } else if (message->m_id == msgUI::kUserSignedOffline && g_pShell->m_bClearColor && g_pGameData->IsInOnlineSession()) {
        int32_t controller;
        Message_ReadArguments(message, "i", &controller);
        if (controller == g_pInputDataMgr->m_activeIndex) {
            m_hasLostLive = true;
        }
    }

    if (g_pShell->m_bClearColor) {
        if (message->m_id == msgNet::kStartLobbyCountdown) {
            float time;
            Message_ReadArguments(message, "f", &time);
            StartCountdown(time);
        } else if (message->m_id == msgNet::kCancelLobbyCountdown) {
            m_isCountdownRunning = false;
            m_countdownStart = 0.0f;
        }
    }
}

/** pongFrontendLive::Update @ 0x822FBD50 | size: 0x400 */
void pongFrontendLive::Update(hudFrontEnd* hud) {
    m_pMovie = hud->m_pFlashContext;
    m_page = hud->m_page;

    if (m_hasLostLive) {
        if (!IsPageComplete()) {
            return;
        }
        m_hasLostLive = false;
        m_pMovie->SetInt("onlineAuthorized", 0);
        if (g_pGameData->IsInOnlineSession()) {
            if (m_isInLimbo) {
                m_isInLimbo = false;
                HideStatus();
            }
            m_lobbyState = LOBBY_NONE;
            ClearLobby();
            GoToPage(FE_MAIN);
            ShowError(DIALOG_CONNECTION_LOST, g_pInputDataMgr->m_activeIndex);
            return;
        }
    }

    pongLiveManager* const live = g_pLiveManager;
    if (live->m_hasJoinRequest) {
        rage_DebugLog("Join from Hud -- Begin handling request");
        m_hudJoinStep = HUDJOIN_LEAVING;
        m_hudJoinDelay = kHudJoinDelay;
        *m_pHudJoin = live->m_joinRequest;
        live->m_hasJoinRequest = false;
    }
    if (m_hudJoinStep != HUDJOIN_NONE) {
        UpdateHudJoin();
    }

    if (hud->HasPageChanged()) {
        OnPageChanged(hud);
    }
    switch (m_page) {
    case FE_MAIN:
        m_pMovie->SetInt("GLOBAL_ONLINE_ENABLED", 1);
        if (ReadInt("requestOnline") != 0) {
            UpdateSignIn();
        }
        break;
    case FE_MATCH_RESULTS:
        UpdateResults();
        break;
    case FE_SEARCH:
        if (m_searchState == SEARCH_PINGS) {
            UpdatePings();
        } else {
            UpdateSearch();
        }
        break;
    default:
        break;
    }
    UpdateLobbyState();
    m_pMovie = nullptr;
}

/** pongFrontendLive::OnPageChanged @ 0x822FC150 | size: 0x820 */
void pongFrontendLive::OnPageChanged(hudFrontEnd* hud) {
    const int32_t page = hud->m_page;
    const int32_t previousPage = hud->m_previousPage;
    rage_DebugLog("FlashState Changed (%d ---> %d)", previousPage, page);
    if (m_hudJoinStep != HUDJOIN_NONE) {
        rage_DebugLog("Ignoring flash state change -- Join from Hud in progress");
        return;
    }

    const auto checkOnline = [this] {
        int32_t error;
        if (!pongLiveManager_CheckOnline(CheckOnly(g_pInputDataMgr->m_activeIndex), &error)) {
            AskToSignIn();
        }
    };

    switch (page) {
    case FE_TITLE:
        SetAllPresencesToDefault();
        break;

    case FE_MAIN:
        OnMainMenu();
        break;

    case FE_OPTIONS:
        checkOnline();
        break;

    case FE_TRAINING:
        if (previousPage == FE_MAIN) {
            checkOnline();
        }
        break;

    case FE_EXHIBITION_ONE:
        checkOnline();
        g_pLiveManager->m_presence.SetPreparingExhibition(GetMenuGamer());
        g_pGameData->m_bXboxLive = false;
        g_pGameData->m_bTimedPoints = false;
        break;

    case FE_TOURNAMENT:
        checkOnline();
        g_pLiveManager->m_presence.SetPreparingTournament(GetMenuGamer());
        g_pGameData->m_bXboxLive = false;
        g_pGameData->m_bTimedPoints = false;
        break;

    case FE_ONLINE:
        g_pLiveManager->m_presence.SetPreparingOnlineMatch(GetMenuGamer());
        g_pGameData->m_bXboxLive = true;
        PublishCharacter();
        break;

    case FE_SEARCH:
        if (previousPage == FE_CHOOSE_MODE_TO_SEARCH) {
            SetPreviousPage(FE_QUICK_CC);
            StartQuickMatch();
        } else {
            const bool isSpectator = previousPage == FE_SPECTATE_TO_SEARCH;
            SetPreviousPage(isSpectator ? FE_SPECTATE : FE_CUSTOM);
            rage_DebugLog(isSpectator ? "Spectator Settings Confirmed..." : "Custom Match Settings Confirmed...");
            g_pGameData->m_systemLinkRole = 0;
            g_pGameData->m_bHost = false;
            pongMatchQuery query;
            FillQuery(query, isSpectator);
            pongnet::SetGamerRole(GetMenuGamer(), isSpectator ? pongnet::kRoleSpectatorOnly : pongnet::kRolePlayer);
            StartSearch(isSpectator ? SEARCH_SPECTATE : SEARCH_CUSTOM, query);
        }
        break;

    case FE_QUICK_CC_TO_CUSTOM:
        rage_DebugLog("Custom Match...");
        ClearLobby();
        break;

    case FE_CREATE_TO_LOBBY:
        SetPreviousPage(FE_CREATE);
        HostMatch();
        break;

    case FE_MATCH_RESULTS_TO_LOBBY:
        if (g_pLiveManager->IsLocalGamerWatching()) {
            WatchResult(ReadInt("currentMatchSelection"));
        } else {
            JoinResult(ReadInt("currentMatchSelection"));
        }
        break;

    case FE_ONLINE_TO_POST_DEV_LINK:
    case FE_ONLINE_TO_JOIN_DEV_LINK: {
        const bool isHost = page == FE_ONLINE_TO_POST_DEV_LINK;
        rage_DebugLog(isHost ? "hosting system link..." : "joining system link...");
        g_pGameData->m_systemLinkRole = isHost ? 1 : 2;
        g_pGameData->m_bHost = isHost;
        if (!g_pGameData->m_bCharactersForced) {
            PublishCharacter();
        }
        if (!g_pGameData->m_bLevelForced) {
            g_pGameData->m_level = kDefaultLevel;
        }
        break;
    }

    case FE_LOBBY:
        pongnet::SetGamerStep(GetMenuGamer(), STEP_IN_LOBBY);
        StopCountdown();
        m_lobbyState = LOBBY_IN_LOBBY;
        break;

    case FE_LOBBY_TO_MATCH_RESULTS:
    case FE_LOBBY_TO_QUICK_CC:
    case FE_LOBBY_TO_CREATE:
    case FE_POST_LOBBY_TO_ONLINE:
    case FE_LOBBY_TO_CUSTOM:
    case FE_LOBBY_TO_SPECTATE:
        GetModes()->Stop();
        g_pLiveManager->LeaveSessions();
        StopCountdown();
        m_lobbyState = LOBBY_NONE;
        break;

    case FE_POST_LOBBY:
        g_pSaveFile->SetRequest(g_pInputDataMgr->m_activeIndex, pongSaveFile::REQUEST_SAVE_IF_LOADED);
        m_lobbyState = LOBBY_AFTER_MATCH;
        PrepareScreens();
        m_screen = 0;
        PopulatePostLobbyScreen(0);
        break;

    default:
        break;
    }
}

/** pongFrontendLive::OnMainMenu @ 0x822FC970 | size: 0x110 */
void pongFrontendLive::OnMainMenu() {
    g_pGameData->m_bXboxLive = false;
    g_pGameData->m_bTimedPoints = false;
    g_pGameData->m_bHasSpectators = false;
    pongnet::SetGamerRole(GetMenuGamer(), pongnet::kRolePlayer);
    CheckOnly(g_pInputDataMgr->m_activeIndex);
    m_pMovie->SetInt("onlineAuthorized", 0);
    SetAllPresencesToDefault();
}

/** pongFrontendLive::UpdateSignIn @ 0x822FD580 | size: 0x2F4 — once per frame while the movie wants to go online */
void pongFrontendLive::UpdateSignIn() {
    rage::swfVALUE value;
    m_pMovie->GetArrayElement("GLOBAL_CONTROLLER", 0, value);
    const int controller = value.ToInt();
    int32_t error;

    if (s_signInState == SIGNIN_NONE) {
        pongLiveManager::OnlineCheck* const check = CheckOnly(controller);
        check->m_needsLive = true;
        if (!pongLiveManager_CheckOnline(check, &error)) {
            rage_DebugLog("online NOT authorized, requesting signin ui (errorCode = %d)", error);
            s_signInState = SIGNIN_REQUESTED;
            g_pLiveManager->ShowSignIn();
            return;
        }
    } else if (s_signInState == SIGNIN_REQUESTED) {
        if (g_pShell->m_bSystemUIOpen) {
            rage_DebugLog("signin ui is showing");
            s_signInState = SIGNIN_SHOWN;
        }
        return;
    } else {
        if (s_signInState != SIGNIN_SHOWN || g_pShell->m_bSystemUIOpen) {
            return;
        }
        rage_DebugLog("signin ui is hidden");
        s_signInState = SIGNIN_NONE;
        s_signInDeadline = GetTickCount() + kSignInDelay;
        while (GetTickCount() < s_signInDeadline) {
            g_pLiveManager->Update();
            Sleep(kSignInSleep);
        }
        if (!pongLiveManager_CheckOnline(g_pLiveManager->m_pOnlineCheck, &error)) {
            rage_DebugLog("online STILL NOT authorized, showing error dialog! (errorCode = %d)", error);
            m_pMovie->SetInt("requestOnline", 0);
            ShowError(error == ERROR_IS_GUEST ? DIALOG_GUEST : DIALOG_NOT_AUTHORIZED, controller);
            return;
        }
    }
    rage_DebugLog("online authorized!");
    m_pMovie->SetInt("onlineAuthorized", 1);
}

/** pongFrontendLive::AskToSignIn @ 0x822FE0C8 | size: 0x118 — once for each user */
void pongFrontendLive::AskToSignIn() {
    const int controller = g_pInputDataMgr->m_activeIndex;
    if (m_hasAskedToSignIn[controller]) {
        return;
    }
    m_hasAskedToSignIn[controller] = true;

    dialogRequest request;
    request.m_type = kSignInDialogType;
    request.m_dialogId = DIALOG_SIGN_IN;
    request.m_promptText = kPromptSignIn;
    request.m_buttonCount = 2;
    request.m_callback.m_function = reinterpret_cast<void*>(&pongFrontendLive::OnSignInAnswered);
    request.m_callback.m_argument = this;
    request.m_callback.m_kind = netCallback::kWithArgument;
    request.m_controller = controller;
    request.m_pausesGame = true;
    g_pDialogManager->Add(request, true, nullptr);
    g_pDialogManager->EnterDialogState();
}

/** pongFrontendLive::OnSignInAnswered @ 0x822FE1E0 | size: 0x60 */
void pongFrontendLive::OnSignInAnswered() {
    int32_t error;
    if (g_pDialogManager->m_answer == kAnswerYes && !pongLiveManager_CheckOnline(g_pLiveManager->m_pOnlineCheck, &error)) {
        g_pLiveManager->ShowSignIn();
    }
}

/** pongFrontendLive::UpdateHudJoin @ 0x82300A88 | size: 0x19C */
void pongFrontendLive::UpdateHudJoin() {
    switch (m_hudJoinStep) {
    case HUDJOIN_LEAVING: {
        pongnet::PongNetGameModeManager* const modes = GetModes();
        if (modes->m_mode != pongnet::kNoMode && modes->m_pCoordinator != nullptr) {
            rage_DebugLog("Join from Hud -- Exiting old lobby");
            modes->Stop();
            g_pLiveManager->LeaveSessions();
            StopCountdown();
        }
        rage_DebugLog("Join From Hud -- Delay = %d", m_hudJoinDelay - 1);
        --m_hudJoinDelay;
        if (m_hudJoinDelay <= 0 && !g_pSaveFile->HasWork()) {
            m_hudJoinStep = HUDJOIN_READY;
        }
        break;
    }
    case HUDJOIN_READY:
        if (!g_pLiveManager->HasOldSession()) {
            rage_DebugLog("Join from Hud -- Joining new session");
            JoinFromHud(m_pHudJoin->m_session, m_pHudJoin->m_controller, m_pHudJoin->m_isInvite);
            m_hudJoinStep = HUDJOIN_JOINING;
        }
        break;
    case HUDJOIN_JOINING:
        if (m_lobbyState == LOBBY_IN_LOBBY) {
            rage_DebugLog("Join from Hud -- Completed");
            m_hudJoinStep = HUDJOIN_NONE;
            m_pHudJoin->Clear();
        }
        break;
    default:
        break;
    }
}

/** pongFrontendLive::JoinFromHud @ 0x82300C28 | size: 0x23C */
void pongFrontendLive::JoinFromHud(const rage::rlSessionInfo& session, int controller, bool unk) {
    g_pGameData->m_systemLinkRole = 0;
    g_pGameData->m_bHost = false;
    g_pGameData->m_bXboxLive = true;
    EnterLimbo(LOBBY_JOINING);
    GoToPage(FE_LIMBO);
    g_pShellContext->ShowStatus(-1, kStatusAnimation, "stxt_limbo_connecting");
    m_isQuickMatch = false;
    SetPreviousPage(FE_QUICK_CC);
    ClearLobby();

    SetLine("GLOBAL_CONTROLLER", 0, controller);
    g_pInputDataMgr->m_activeIndex = controller;
    PublishCharacter();
    g_pGameData->m_level = kDefaultLevel;
    m_pMovie->SetInt("onlineMode", 1);
    m_pMovie->SetInt("iCurrChooseModeSel", 0);
    m_pMovie->SetInt("numberPlayersOnline", kLobbySize);
    g_pGameData->m_gameType = gdGameData::GAME_ONLINE_EXHIBITION;
    m_pMovie->SetInt("onlineSpectate", 0);

    pongnet::SetGamerRole(GetMenuGamer(), pongnet::kRolePlayer);
    g_pLiveManager->JoinSession(session, controller, unk, false);
    GetModes()->Start(pongnet::kProxy, NetworkClient::kClient);
    for (int i = 0; i < kControllerCount; ++i) {
        pongLiveManager::Gamer* const gamer = g_pLiveManager->GetGamer(i);
        if (i == controller) {
            g_pLiveManager->m_presence.SetPreparingOnlineMatch(gamer);
        } else {
            g_pLiveManager->m_presence.SetDefault(gamer);
        }
    }
}

/** pongFrontendLive::IsPageComplete @ 0x82303348 | size: 0x54 — the movie is not between two pages */
bool pongFrontendLive::IsPageComplete() {
    return ReadInt("STATE_ACTION") == kPageComplete;
}

/** pongFrontendLive::LeaveLimbo @ 0x82302508 | size: 0x164 — false: try again later */
bool pongFrontendLive::LeaveLimbo(int32_t page, int32_t lobbyState) {
    if (!IsPageComplete()) {
        rage_DebugLog("Waiting for complete transition before exiting limbo...");
        return false;
    }
    rage_DebugLog("Exiting limbo to flashState %d, lobbyState %d", page, lobbyState);
    m_lobbyState = lobbyState;
    GoToPage(page);
    if (m_isInLimbo) {
        HideStatus();
    }
    m_isInLimbo = false;
    return true;
}

/** pongFrontendLive::GoToPage @ 0x82302670 | size: 0x70 */
void pongFrontendLive::GoToPage(int32_t page) {
    if (m_page != page) {
        rage_DebugLog("JumpToFlashState = %d", page);
        m_pMovie->SetInt("GLOBAL_GOTO_STATE", page);
    }
}
