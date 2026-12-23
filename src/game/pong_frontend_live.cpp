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

extern "C" uint32_t GetTickCount();                         // @ 0x82566F98
extern "C" void pg_SleepYield(int milliseconds);            // @ 0x82566C80
extern void xam_C3E8_g(void* manager);                      // @ 0x823AC3E8  updates the live manager
extern void pongLiveManager_ShowSignIn(LiveManagerUnlocks* manager);    // @ 0x823AE468
extern void pongPresence_SetPreparingExhibition(int32_t* presence, LiveManagerUnlocks::Gamer* gamer);   // @ 0x823C9008
extern void pongPresence_SetPreparingTournament(int32_t* presence, LiveManagerUnlocks::Gamer* gamer);   // @ 0x823C90F0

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
    request.m_unk34 = true;
    g_pDialogManager->Add(request, true, nullptr);
    g_pDialogManager->EnterDialogState();
}

void SetAllPresencesToDefault() {
    for (int i = 0; i < kControllerCount; ++i) {
        pongPresence_SetDefault(g_pLiveManager->m_presence, g_pLiveManager->GetGamer(i));
    }
}

}  // namespace

/** pongFrontendLive::pongFrontendLive @ 0x822FBA38 | size: 0x270 */
pongFrontendLive::pongFrontendLive() {
    constexpr uint32_t kSelector = 0x90;    // see RegisterMessageSink
    RegisterMessageSink(this, kSelector);
    m_pHudJoin = new LiveManagerUnlocks::JoinRequest();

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

/** pongFrontendLive::OnMessage @ 0x822FD3F0 | size: 0x190 */
void pongFrontendLive::OnMessage(const pongMessage* message) {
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
            GoToPage(PAGE_MAIN_MENU);
            ShowError(DIALOG_CONNECTION_LOST, g_pInputDataMgr->m_activeIndex);
            return;
        }
    }

    LiveManagerUnlocks* const live = g_pLiveManager;
    if (live->m_hasJoinRequest) {
        rage_debugLog("Join from Hud -- Begin handling request");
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
    case PAGE_MAIN_MENU:
        m_pMovie->SetInt("GLOBAL_ONLINE_ENABLED", 1);
        if (ReadInt("requestOnline") != 0) {
            UpdateSignIn();
        }
        break;
    case PAGE_RESULTS:
        UpdateResults();
        break;
    case PAGE_SEARCH:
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
    rage_debugLog("FlashState Changed (%d ---> %d)", previousPage, page);
    if (m_hudJoinStep != HUDJOIN_NONE) {
        rage_debugLog("Ignoring flash state change -- Join from Hud in progress");
        return;
    }

    const auto checkOnline = [this] {
        int32_t error;
        if (!pongLiveManager_CheckOnline(CheckOnly(g_pInputDataMgr->m_activeIndex), &error)) {
            AskToSignIn();
        }
    };

    switch (page) {
    case PAGE_START:
        SetAllPresencesToDefault();
        break;

    case PAGE_MAIN_MENU:
        OnMainMenu();
        break;

    case PAGE_OPTIONS:
        checkOnline();
        break;

    case PAGE_53:
        if (previousPage == PAGE_MAIN_MENU) {
            checkOnline();
        }
        break;

    case PAGE_EXHIBITION:
        checkOnline();
        pongPresence_SetPreparingExhibition(g_pLiveManager->m_presence, GetMenuGamer());
        g_pGameData->m_unk14E = false;
        g_pGameData->m_bTimedPoints = false;
        break;

    case PAGE_TOURNAMENT:
        checkOnline();
        pongPresence_SetPreparingTournament(g_pLiveManager->m_presence, GetMenuGamer());
        g_pGameData->m_unk14E = false;
        g_pGameData->m_bTimedPoints = false;
        break;

    case PAGE_ONLINE_MENU:
        pongPresence_SetPreparingOnline(g_pLiveManager->m_presence, GetMenuGamer());
        g_pGameData->m_unk14E = true;
        PublishCharacter();
        break;

    case PAGE_SEARCH:
        if (previousPage == PAGE_QUICK_CONFIRMED) {
            SetPreviousPage(PAGE_QUICK_MATCH);
            StartQuickMatch();
        } else {
            const bool isSpectator = previousPage == PAGE_SPECTATE_CONFIRMED;
            SetPreviousPage(isSpectator ? PAGE_SPECTATE : PAGE_CUSTOM_MATCH);
            rage_debugLog(isSpectator ? "Spectator Settings Confirmed..." : "Custom Match Settings Confirmed...");
            g_pGameData->m_unk154 = 0;
            g_pGameData->m_unk14D = false;
            pongMatchQuery query;
            FillQuery(query, isSpectator);
            pongnet::SetGamerRole(GetMenuGamer(), isSpectator ? pongnet::kRoleSpectatorOnly : pongnet::kRolePlayer);
            StartSearch(isSpectator ? SEARCH_SPECTATE : SEARCH_CUSTOM, query);
        }
        break;

    case PAGE_42:
        rage_debugLog("Custom Match...");
        ClearLobby();
        break;

    case PAGE_HOST_MATCH:
        SetPreviousPage(PAGE_CREATE_MATCH);
        HostMatch();
        break;

    case PAGE_JOIN_RESULT:
        if (pongnet::IsLocalGamerWatching()) {
            WatchResult(ReadInt("currentMatchSelection"));
        } else {
            JoinResult(ReadInt("currentMatchSelection"));
        }
        break;

    case PAGE_HOST_SYSTEM_LINK:
    case PAGE_JOIN_SYSTEM_LINK: {
        const bool isHost = page == PAGE_HOST_SYSTEM_LINK;
        rage_debugLog(isHost ? "hosting system link..." : "joining system link...");
        g_pGameData->m_unk154 = isHost ? 1 : 2;
        g_pGameData->m_unk14D = isHost;
        if (!g_pGameData->m_bCharactersForced) {
            PublishCharacter();
        }
        if (!g_pGameData->m_bLevelForced) {
            g_pGameData->m_level = kDefaultLevel;
        }
        break;
    }

    case PAGE_LOBBY:
        pongnet::SetGamerUnk41(GetMenuGamer(), STEP_IN_LOBBY);
        StopCountdown();
        m_lobbyState = LOBBY_IN_LOBBY;
        break;

    case PAGE_33:
    case PAGE_41:
    case PAGE_49:
    case PAGE_4A:
    case PAGE_52:
    case PAGE_58:
        GetModes()->Stop();
        pongLiveManager_LeaveSessions(g_pLiveManager);
        StopCountdown();
        m_lobbyState = LOBBY_NONE;
        break;

    case PAGE_AFTER_MATCH:
        g_pSaveFile->SetRequest(g_pInputDataMgr->m_activeIndex, pongSaveFile::REQUEST_SAVE_IF_LOADED);
        m_lobbyState = LOBBY_AFTER_MATCH;
        PrepareScreens();
        m_screen = 0;
        ShowScreen(0);
        break;

    default:
        break;
    }
}

/** pongFrontendLive::OnMainMenu @ 0x822FC970 | size: 0x110 */
void pongFrontendLive::OnMainMenu() {
    g_pGameData->m_unk14E = false;
    g_pGameData->m_bTimedPoints = false;
    g_pGameData->m_unk150 = false;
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
        LiveManagerUnlocks::OnlineCheck* const check = CheckOnly(controller);
        check->m_needsLive = true;
        if (!pongLiveManager_CheckOnline(check, &error)) {
            rage_debugLog("online NOT authorized, requesting signin ui (errorCode = %d)", error);
            s_signInState = SIGNIN_REQUESTED;
            pongLiveManager_ShowSignIn(g_pLiveManager);
            return;
        }
    } else if (s_signInState == SIGNIN_REQUESTED) {
        if (g_pShell->m_bSystemUIOpen) {
            rage_debugLog("signin ui is showing");
            s_signInState = SIGNIN_SHOWN;
        }
        return;
    } else {
        if (s_signInState != SIGNIN_SHOWN || g_pShell->m_bSystemUIOpen) {
            return;
        }
        rage_debugLog("signin ui is hidden");
        s_signInState = SIGNIN_NONE;
        s_signInDeadline = GetTickCount() + kSignInDelay;
        while (GetTickCount() < s_signInDeadline) {
            xam_C3E8_g(g_pLiveManager);
            pg_SleepYield(kSignInSleep);
        }
        if (!pongLiveManager_CheckOnline(g_pLiveManager->m_pOnlineCheck, &error)) {
            rage_debugLog("online STILL NOT authorized, showing error dialog! (errorCode = %d)", error);
            m_pMovie->SetInt("requestOnline", 0);
            ShowError(error == ERROR_IS_GUEST ? DIALOG_GUEST : DIALOG_NOT_AUTHORIZED, controller);
            return;
        }
    }
    rage_debugLog("online authorized!");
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
    request.m_unk34 = true;
    g_pDialogManager->Add(request, true, nullptr);
    g_pDialogManager->EnterDialogState();
}

/** pongFrontendLive::OnSignInAnswered @ 0x822FE1E0 | size: 0x60 */
void pongFrontendLive::OnSignInAnswered() {
    int32_t error;
    if (g_pDialogManager->m_unk0C == kAnswerYes && !pongLiveManager_CheckOnline(g_pLiveManager->m_pOnlineCheck, &error)) {
        pongLiveManager_ShowSignIn(g_pLiveManager);
    }
}

/** pongFrontendLive::UpdateHudJoin @ 0x82300A88 | size: 0x19C */
void pongFrontendLive::UpdateHudJoin() {
    switch (m_hudJoinStep) {
    case HUDJOIN_LEAVING: {
        pongnet::PongNetGameModeManager* const modes = GetModes();
        if (modes->m_mode != pongnet::kNoMode && modes->m_pCoordinator != nullptr) {
            rage_debugLog("Join from Hud -- Exiting old lobby");
            modes->Stop();
            pongLiveManager_LeaveSessions(g_pLiveManager);
            StopCountdown();
        }
        rage_debugLog("Join From Hud -- Delay = %d", m_hudJoinDelay - 1);
        --m_hudJoinDelay;
        if (m_hudJoinDelay <= 0 && !g_pSaveFile->HasWork()) {
            m_hudJoinStep = HUDJOIN_READY;
        }
        break;
    }
    case HUDJOIN_READY:
        if (!pongLiveManager_HasSession(g_pLiveManager)) {
            rage_debugLog("Join from Hud -- Joining new session");
            JoinFromHud(m_pHudJoin->m_session, m_pHudJoin->m_controller, m_pHudJoin->m_unk64);
            m_hudJoinStep = HUDJOIN_JOINING;
        }
        break;
    case HUDJOIN_JOINING:
        if (m_lobbyState == LOBBY_IN_LOBBY) {
            rage_debugLog("Join from Hud -- Completed");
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
    g_pGameData->m_unk154 = 0;
    g_pGameData->m_unk14D = false;
    g_pGameData->m_unk14E = true;
    EnterLimbo(LOBBY_JOINING);
    GoToPage(PAGE_CONNECTING);
    g_pShellContext->ShowStatus(-1, kStatusAnimation, "stxt_limbo_connecting");
    m_isQuickMatch = false;
    SetPreviousPage(PAGE_QUICK_MATCH);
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
    pongLiveManager_JoinSession(g_pLiveManager, session, controller, unk, false, nullptr);
    GetModes()->Start(pongnet::kProxy, NetworkClient::kClient);
    for (int i = 0; i < kControllerCount; ++i) {
        LiveManagerUnlocks::Gamer* const gamer = g_pLiveManager->GetGamer(i);
        if (i == controller) {
            pongPresence_SetPreparingOnline(g_pLiveManager->m_presence, gamer);
        } else {
            pongPresence_SetDefault(g_pLiveManager->m_presence, gamer);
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
        rage_debugLog("Waiting for complete transition before exiting limbo...");
        return false;
    }
    rage_debugLog("Exiting limbo to flashState %d, lobbyState %d", page, lobbyState);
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
        rage_debugLog("JumpToFlashState = %d", page);
        m_pMovie->SetInt("GLOBAL_GOTO_STATE", page);
    }
}
