/**
 * pong_frontend_live_start.cpp — online part of the front end: from the countdown in the lobby to the match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * All players go through the steps of LobbyStep together: they wait for each other, agree on the session and
 * report that they are ready. If somebody is lost on the way the session is left.
 */

#include "pong_frontend_live_internal.hpp"

#include "dialog/dialog_manager.hpp"
#include "network/pong_match_properties.hpp"
#include "network/pong_net_events.hpp"
#include "network/pong_net_message_requester.hpp"
#include "network/pong_net_message_queue.hpp"
#include "network/pong_net_tuning.hpp"
#include "rage/network/rl_gamer.hpp"
#include "ui/localized_text.hpp"

extern "C" uint32_t GetTickCount();                         // @ 0x82566F98
extern void SinglesNetworkClient_2968_g(void* manager);     // @ 0x823B2968  writes the members into m_gamerCache

// For tests of what happens when something goes wrong.
sysParam g_lobbyTimer("lobbytimer");                        // @ 0x825D0754  seconds
sysParam g_lobbyCreateFail("lobbycreatefail");              // @ 0x825D0768
sysParam g_lobbyJoinFail("lobbyjoinfail");                  // @ 0x825D077C
sysParam g_lobbySyncFail("lobbysyncfail");                  // @ 0x825D0790
sysParam g_lobbyArbFail("lobbyarbfail");                    // @ 0x825D07A4
sysParam g_lobbyReadyFail("lobbyreadyfail");                // @ 0x825D07B8

using namespace frontendLive;

namespace {

constexpr int kMatchPage = 0;                   // given to the movie when the match starts
constexpr int kSearchTime = 15000;              // see StartQuickMatch
constexpr float kNoCountdown = -1.0f;

// Values of m_unk8C and m_unk90 of a session
constexpr int kAgreed = 2;
constexpr int kNotAgreed = 3;

/** The connection of a session is there. Expanded inline in the original. */
bool HasNetSession(int index) {
    return g_pLiveManager->GetNetSession(index)->m_pState != nullptr;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Countdown
// ─────────────────────────────────────────────────────────────────────────────

/** pongFrontendLive::StartCountdown @ 0x82301C48 | size: 0x80 */
void pongFrontendLive::StartCountdown(float time) {
    m_countdownStart = time;
    m_isCountdownRunning = true;
    LiveManagerUnlocks::Gamer* const gamer = GetMenuGamer();
    if (gamer != nullptr && gamer->m_index >= 0 && gamer->m_isShared) {
        gamer->m_changes |= pongnet::kGamerStatisticsChanged;
    }
}

/** pongFrontendLive::ShowCountdown @ 0x82301CC8 | size: 0xE0 — or tells the players how to start it */
void pongFrontendLive::ShowCountdown() {
    m_countdownText[0] = '\0';
    if (m_isCountdownRunning) {
        const float seconds = GetCountdown();
        if (seconds > 0.0f) {
            rage_snprintf(m_countdownText, kTextSize, "%d", static_cast<int>(seconds));
        }
    } else if (AreAllPlayersReady()) {
        CopyLocalizedText("stxt_press_start", m_countdownText, kTextSize);
    }
}

/** pongFrontendLive::GetCountdown @ 0x82301DA8 | size: 0xC0 — the seconds that are left, -1 without a countdown */
float pongFrontendLive::GetCountdown() {
    if (!m_isCountdownRunning) {
        return kNoCountdown;
    }
    const pongnet::PongNet* const net = pongnet::PongNet::Get();
    const float now = net->m_pClocks[1]->GetFrameTime();
    if (!(now >= m_countdownStart)) {
        return kNoCountdown;
    }
    float seconds = net->m_pTuning->m_lobbyCountdownSeconds;
    g_lobbyTimer.Get(seconds);
    const float left = seconds - (now - m_countdownStart);
    return left > 0.0f ? left : 0.0f;
}

// ─────────────────────────────────────────────────────────────────────────────
// Steps to the match
// ─────────────────────────────────────────────────────────────────────────────

/** pongFrontendLive::EnterSync @ 0x82301E68 | size: 0xD0 */
void pongFrontendLive::EnterSync() {
    rage_debugLog("EnterLobbySync");
    pongnet::SetGamerUnk41(GetMenuGamer(), STEP_SYNC);
    SinglesNetworkClient_2968_g(g_pLiveManager);
    EnterLimbo(LOBBY_STARTING);
    GoToPage(PAGE_CONNECTING);
    g_pShellContext->ShowStatus(-1, kStatusAnimation, "stxt_limbo_connecting");
}

/** pongFrontendLive::UpdateSync @ 0x82301F38 | size: 0x168 */
void pongFrontendLive::UpdateSync() {
    if (g_lobbySyncFail.IsSet()) {
        rage_debugLog("-lobbysyncfail, forcing peer to drop from session");
        Fail(FAILURE_STARTING);
        return;
    }
    if (!AreAllPlayersAt(STEP_IN_LOBBY)) {
        Fail(FAILURE_STARTING);
        return;
    }
    if (AreAllPlayersAt(STEP_SYNC)) {
        rage_debugLog("EnterLobbyArb");
        pongnet::SetGamerUnk41(GetMenuGamer(), STEP_ARBITRATION);
        if (GetCoordinator() != nullptr) {
            GetCoordinator()->StartSession();
        }
    }
}

/** pongFrontendLive::UpdateArbitration @ 0x823020A0 | size: 0x1D8 */
void pongFrontendLive::UpdateArbitration() {
    if (g_lobbyArbFail.IsSet()) {
        rage_debugLog("-lobbyarbfail, forcing peer to drop from session");
        Fail(FAILURE_STARTING);
        return;
    }
    if (!AreAllPlayersAt(STEP_IN_LOBBY)) {
        rage_debugLog("Someone dropped out during session start or arbitration phase! Booting player out of session.");
        Fail(FAILURE_STARTING);
        return;
    }

    const LiveManagerUnlocks::Session& session = g_pLiveManager->m_sessions[kMatchSession];
    if (session.m_unk90 == kAgreed && session.m_unk8C == kAgreed) {
        const auto* const opponent = static_cast<const LiveManagerUnlocks::Gamer*>(
            pongnet::GetSessionGamer(kMatchSession, g_pLiveManager->m_opponentPlayer));
        const bool hasOpponent = opponent != nullptr && opponent->m_sessions[kMatchSession].m_isMember;
        if (hasOpponent && AreAllPlayersAt(STEP_ARBITRATION)) {
            rage_debugLog("EnterLobbyReady");
            pongnet::SetGamerUnk41(GetMenuGamer(), STEP_READY);
            return;
        }
    }
    if (session.m_unk90 == kNotAgreed || session.m_unk8C == kNotAgreed) {
        rage_debugLog("Session start or arbitration failed! Booting player out of session.");
        Fail(FAILURE_STARTING);
    }
}

/** pongFrontendLive::UpdateReady @ 0x82302278 | size: 0x128 */
void pongFrontendLive::UpdateReady() {
    if (g_lobbyReadyFail.IsSet()) {
        rage_debugLog("-lobbyreadyfail, forcing peer to drop from session");
        Fail(FAILURE_STARTING);
        return;
    }
    if (!AreAllPlayersAt(STEP_IN_LOBBY)) {
        rage_debugLog("Someone dropped out after session start/arbitration phase! Booting player out of session.");
        Fail(FAILURE_STARTING);
        return;
    }
    if (AreAllPlayersAt(STEP_READY)) {
        LeaveLimbo(kMatchPage, LOBBY_MATCH);
    }
}

/** pongFrontendLive::UpdateLobbyState @ 0x823026E0 | size: 0x1C8 */
void pongFrontendLive::UpdateLobbyState() {
    if (m_mustLeave) {
        rage_debugLog("Kicking user from lobby/limbo to %d", m_previousPage);
        if (LeaveLimbo(m_previousPage, LOBBY_NONE)) {
            m_mustLeave = false;
        }
        return;
    }
    const auto* const user = reinterpret_cast<const rage::rlGamer*>(GetMenuGamer());
    if (user == nullptr || !user->IsOnline()) {
        return;
    }
    switch (m_lobbyState) {
    case LOBBY_JOINING:
        UpdateJoining();
        break;
    case LOBBY_IN_LOBBY:
        if (pongnet::IsLocalGamerWatching()) {
            UpdateSpectatorLobby();
        } else {
            UpdateLobby();
        }
        break;
    case LOBBY_STARTING:
        UpdateStarting();
        break;
    case LOBBY_AFTER_MATCH:
        UpdateAfterMatch();
        break;
    case LOBBY_FAILED:
        UpdateFailure();
        break;
    default:
        break;
    }
}

/** pongFrontendLive::UpdateJoining @ 0x823028A8 | size: 0x470 — until the session is open, or cannot be opened */
void pongFrontendLive::UpdateJoining() {
    using SessionEntry = pongnet::PongNetGameModeCoordinator::SessionEntry;

    const pongnet::PongNetGameModeManager* const modes = GetModes();
    const bool isProxy = modes->m_mode == pongnet::kProxy;
    const bool isHost = modes->IsHost();
    const bool isWatching = pongnet::IsLocalGamerWatching();
    const pongnet::PongNetGameModeCoordinator* const coordinator = modes->m_pCoordinator;
    const int session = isWatching ? kSpectatorSession : kMatchSession;

    const bool mustFail = (isHost && g_lobbyCreateFail.IsSet() && HasNetSession(session)) ||
                          (!isHost && g_lobbyJoinFail.IsSet() && HasNetSession(session));
    // Somebody who watches also needs the state of the tournament and that of the match.
    const SessionMessageRequester* const tournament = g_pLiveManager->m_pRequester;
    const bool isTournamentLate = isWatching && tournament->m_status == SessionMessageRequester::kTimedOut;
    const bool hasTournament = !isWatching || tournament->m_status == SessionMessageRequester::kReceived;
    const bool isMatchLate = isWatching && coordinator->m_pRequester->m_status == SessionMessageRequester::kTimedOut;
    const bool hasMatch = !isWatching || coordinator->m_pRequester->m_status == SessionMessageRequester::kReceived;

    const int32_t state = coordinator->m_sessions[session].m_state;
    if (state != SessionEntry::kNotified1Or7 && !mustFail && !isTournamentLate && !isMatchLate) {
        const bool isOpen = state == SessionEntry::kNotified6;
        if (isProxy) {
            if (isOpen) {
                // Now it is known what will be played.
                pongMatchProperties properties;
                pongLiveManager_GetMatchProperties(g_pLiveManager, &properties);
                ApplyProperties(properties, isProxy);
                if (session == kSpectatorSession) {
                    PostGameMessage(msgNet::kSignalExternalSpectatorSessionJoin, kTargetGame, 0, nullptr);
                }
            }
        } else if (isOpen && hasTournament && hasMatch) {
            LeaveLimbo(PAGE_LOBBY, LOBBY_IN_LOBBY);
        }
        return;
    }

    if (!isHost && m_isQuickMatch) {
        const uint32_t now = GetTickCount();
        if (now < m_deadline) {
            ++m_result;
            if (m_result < g_pLiveManager->m_foundCount) {
                pongLiveManager_LeaveSessions(g_pLiveManager);
                JoinResult(m_result);
                return;
            }
        } else {
            rage_debugLog("Quick Match timed out after %d ms... giving up", now - m_deadline + kSearchTime);
        }
    }
    if (m_hudJoinStep == HUDJOIN_JOINING) {
        rage_debugLog("Join from Hud -- Failed");
        m_hudJoinStep = HUDJOIN_NONE;
    }
    if (isHost) {
        Fail(FAILURE_HOSTING);
    } else {
        Fail(m_isQuickMatch ? FAILURE_NOTHING_FOUND : FAILURE_JOINING);
    }
}

/** pongFrontendLive::UpdateStarting @ 0x82302D18 | size: 0x198 */
void pongFrontendLive::UpdateStarting() {
    const int step = pongnet::GetGamerValue(GetMenuGamer(), pongnet::kGamerUnk41);
    switch (step) {
    case STEP_SYNC:
        UpdateSync();
        break;
    case STEP_ARBITRATION:
        UpdateArbitration();
        break;
    case STEP_READY:
        UpdateReady();
        break;
    default:
        if (!pongnet::IsLocalGamerWatching()) {
            rage_debugLog("Invalid LOBBY_STATE_STARTING gamer state (%d)!", step);
        } else if (IsTournament() && pongnet::IsLocalGamerWatching()) {
            // The match that he has chosen may go on already.
            const bool canStart = AreAllPlayersReady();
            m_pMovie->SetInt("GLOBAL_HOST_START_READY", canStart);
            if (canStart) {
                LeaveLimbo(kMatchPage, LOBBY_MATCH);
            }
        }
        break;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Failures
// ─────────────────────────────────────────────────────────────────────────────

/** pongFrontendLive::Fail @ 0x82302EB0 | size: 0x100 */
void pongFrontendLive::Fail(int32_t failure) {
    m_failure = failure;
    m_lobbyState = LOBBY_FAILED;
    m_isFailureShown = false;
    m_isFailureAnswered = false;
    HideStatus();
    GetModes()->Stop();
    pongLiveManager_LeaveSessions(g_pLiveManager);
    StopCountdown();
}

/** pongFrontendLive::UpdateFailure @ 0x82302FB0 | size: 0x170 */
void pongFrontendLive::UpdateFailure() {
    constexpr int kAnswerYes = 1;
    constexpr int kAnswerNo = 2;

    if (!IsPageComplete()) {
        return;
    }
    if (!m_isFailureShown) {
        ShowFailure();
        return;
    }
    if (!m_isFailureAnswered) {
        return;
    }
    if (m_failure != FAILURE_NOTHING_FOUND) {
        LeaveLimbo(m_previousPage, LOBBY_NONE);
        return;
    }
    if (m_failureAnswer == kAnswerYes) {
        rage_debugLog("Search failed -- user chose to create new match");
        LeaveLimbo(PAGE_CREATE_MATCH, LOBBY_NONE);
    } else if (m_failureAnswer == kAnswerNo) {
        rage_debugLog("Search failed -- user didn't want to create match");
        LeaveLimbo(m_previousPage, LOBBY_NONE);
    } else if (m_failureAnswer == 0) {
        rage_debugLog("CreateNewMatch Dialog aborted?");
    }
    m_lobbyState = LOBBY_NONE;
}

/** pongFrontendLive::ShowFailure @ 0x82303120 | size: 0x208 */
void pongFrontendLive::ShowFailure() {
    constexpr int kErrorDialogType = 6;

    /** Numbers of the text and of the names of the buttons. */
    struct Text {
        int32_t m_dialogId;
        int32_t m_promptText;
        int32_t m_buttonCount;
    };
    static constexpr Text kTexts[] = {
        { 0xB0, 2, 1 },         // FAILURE_HOSTING
        { 0x50, 2, 1 },         // FAILURE_JOINING
        { 0x22, 1, 2 },         // FAILURE_NOTHING_FOUND: asks whether to make a match
        { 0xBA, 2, 1 },         // FAILURE_NOTHING_TO_WATCH
        { 0xB1, 2, 1 },         // FAILURE_STARTING
        { 0xAE, 0xF, 1 },       // FAILURE_MATCH_OVER
    };

    m_isFailureShown = true;
    dialogRequest request;
    if (m_failure >= 0 && m_failure <= FAILURE_MATCH_OVER) {
        request.m_dialogId = kTexts[m_failure].m_dialogId;
        request.m_promptText = kTexts[m_failure].m_promptText;
        request.m_buttonCount = kTexts[m_failure].m_buttonCount;
    }
    request.m_type = kErrorDialogType;
    request.m_callback.m_function = reinterpret_cast<void*>(&pongFrontendLive::OnFailureAnswered);
    request.m_callback.m_object = this;
    request.m_callback.m_kind = netCallback::kWithEvent;
    request.m_controller = g_pInputDataMgr->m_activeIndex;
    request.m_unk34 = true;
    g_pDialogManager->Add(request, true, nullptr);
    g_pDialogManager->EnterDialogState();
}

/** pongFrontendLive::OnFailureAnswered @ 0x82303328 | size: 0x20 */
void pongFrontendLive::OnFailureAnswered(pongFrontendLive* live) {
    live->m_isFailureAnswered = true;
    live->m_failureAnswer = g_pDialogManager->m_unk0C;
}
