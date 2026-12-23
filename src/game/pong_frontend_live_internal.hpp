/**
 * pong_frontend_live_internal.hpp — what the sources of pongFrontendLive share
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "data/gd_char_data.hpp"
#include "data/gd_cr_data.hpp"
#include "data/gd_game_data.hpp"
#include "data/gd_unlock_mgr.hpp"
#include "game/pong_frontend_live.hpp"
#include "match/pong_message_ids.hpp"
#include "match/pong_overlays.hpp"
#include "network/pong_match_properties.hpp"
#include "network/pong_net.hpp"
#include "network/pong_net_events.hpp"
#include "network/pong_net_exhibition.hpp"
#include "network/pong_net_game_modes.hpp"
#include "network/pong_net_gamer_data.hpp"
#include "network/pong_net_round_robin.hpp"
#include "rage/sys_param.hpp"
#include "ui/hud_internal.hpp"
#include "ui/hud_tournament.hpp"

extern "C" uint8_t lbl_825E0B28[];                  // @ 0x825E0B28  type descriptor of PongNetExhibitionCoordinator
extern "C" uint32_t XShowFriendsUI(uint32_t userIndex);        // @ 0x825670B8
extern "C" char* rage_snprintf(char* text, size_t size, const char* format, ...);    // @ 0x820C0B40
extern int WrapInclusive(int value, int low, int high);     // @ 0x820DC4E8

// Functions of the live manager
extern void pongLiveManager_LeaveSessions(LiveManagerUnlocks* manager);     // @ 0x823ADEE0
/** Whether one of the sessions still exists. */
extern bool pongLiveManager_HasSession(LiveManagerUnlocks* manager);        // @ 0x823AE218
extern void pongLiveManager_JoinSession(LiveManagerUnlocks* manager, const rage::rlSessionInfo& session, int controller,
                                        bool unk6, bool isRanked, void* unk8);     // @ 0x823AD730
/** Whether the users in the list of the check may play online. `error` is an OnlineError. */
extern bool pongLiveManager_CheckOnline(LiveManagerUnlocks::OnlineCheck* check, int32_t* error);    // @ 0x823D3FF8

// What friends see of a gamer. The texts are those of the messages in the functions.
extern void pongPresence_SetDefault(int32_t* presence, LiveManagerUnlocks::Gamer* gamer);           // @ 0x823C8310
extern void pongPresence_SetPreparingOnline(int32_t* presence, LiveManagerUnlocks::Gamer* gamer);   // @ 0x823C91D8

namespace frontendLive {

/** The matches of an online tournament, or the one of an exhibition. */
constexpr int kMatchSession = 0;
constexpr int kSpectatorSession = 1;
constexpr int kLobbySize = 2;                       // of an exhibition
constexpr int kDefaultLevel = 4;                    // for an online match, until the host has chosen
constexpr int kTargetGame = 0x40;
constexpr const char* kNothing = "-";               // @ 0x8205BF80
constexpr int kStatusAnimation = 3;                 // of the ring of lights, see hudShell::SetStatus

/** How far a gamer is on the way from the lobby to the match, see pongnet::kGamerUnk41. */
enum LobbyStep : int32_t { STEP_NONE = 0, STEP_IN_LOBBY = 1, STEP_SYNC = 2, STEP_ARBITRATION = 3, STEP_READY = 4 };

/** Icons for the connection, by its delay in milliseconds. */
enum ConnectionIcon : int32_t { CONNECTION_NONE = 0, CONNECTION_BAD = 1, CONNECTION_MEDIUM = 2, CONNECTION_GOOD = 3 };
inline int GetConnectionIcon(int ping) {
    return ping <= 30 ? CONNECTION_GOOD : ping <= 90 ? CONNECTION_MEDIUM : CONNECTION_BAD;
}

inline LiveManagerUnlocks::Gamer* GetMenuGamer() {
    return g_pLiveManager->GetGamer(g_pInputDataMgr->m_activeIndex);
}
inline pongnet::PongNetGameModeManager* GetModes() {
    return pongnet::PongNet::Get()->m_pGameModes;
}
/** Null without an online game. */
inline pongnet::PongNetGameModeCoordinator* GetCoordinator() {
    return GetModes()->m_pCoordinator;
}
inline bool AreAllPlayersReady() {
    pongnet::PongNetGameModeCoordinator* const coordinator = GetCoordinator();
    return coordinator != nullptr && coordinator->IsReadyToStart();
}
inline bool AreAllPlayersAt(int step) {
    pongnet::PongNetGameModeCoordinator* const coordinator = GetCoordinator();
    return coordinator != nullptr && coordinator->AreAllPlayersAt(step);
}
inline int GetPlayerCount() {
    pongnet::PongNetGameModeCoordinator* const coordinator = GetCoordinator();
    return coordinator != nullptr ? coordinator->GetPlayerCount() : -1;
}
/** The coordinator of exhibitions. */
inline pongnet::PongNetExhibitionCoordinator* GetExhibition() {
    return static_cast<pongnet::PongNetExhibitionCoordinator*>(
        rlEvent_Init(GetModes()->m_pModes[pongnet::kExhibition], 0, lbl_825E0AFC, lbl_825E0B28, 0));
}

/** The coordinator of tournaments. */
inline pongnet::PongNetRoundRobinCoordinator* GetTournament() {
    return static_cast<pongnet::PongNetRoundRobinCoordinator*>(
        rlEvent_Init(GetModes()->m_pModes[pongnet::kRoundRobin], 0, lbl_825E0AFC, lbl_825E0B54, 0));
}

/** Line of the user in a list of players, by his id. */
inline bool IsMenuGamer(const netGamerId& gamer) {
    return gamer == GetMenuGamer()->m_id;
}
/** The gamer with a number in the first session, null for a free place. */
inline LiveManagerUnlocks::Gamer* GetMember(int number) {
    LiveManagerUnlocks::Gamer* const gamer = g_pLiveManager->GetSessionGamer(kMatchSession, number);
    return gamer != nullptr && gamer->m_sessions[kMatchSession].m_isMember ? gamer : nullptr;
}

inline bool IsExhibition() {
    return g_pGameData->m_gameType == gdGameData::GAME_ONLINE_EXHIBITION;
}
inline bool IsTournament() {
    return g_pGameData->m_gameType == gdGameData::GAME_ONLINE_TOURNAMENT;
}

/** Picks the users who have to be allowed to play online: all of them, or the one who uses the menus. */
inline LiveManagerUnlocks::OnlineCheck* CheckOnly(int controller) {
    LiveManagerUnlocks::OnlineCheck* const check = g_pLiveManager->m_pOnlineCheck;
    check->m_needsLive = false;
    for (bool& isUser : check->m_users) {
        isUser = false;
    }
    check->m_users[controller] = true;
    return check;
}

}  // namespace frontendLive

// ─────────────────────────────────────────────────────────────────────────────
// Parts of pongFrontendLive that the original has expanded inline
// ─────────────────────────────────────────────────────────────────────────────

/** The original takes an uninitialised number when the movie has no such variable. */
inline int pongFrontendLive::ReadInt(const char* variable) {
    const rage::swfVALUE* const value = m_pMovie->FindVariable(variable);
    return value != nullptr ? value->ToInt() : 0;
}

inline bool pongFrontendLive::ReadBool(const char* variable) {
    const rage::swfVALUE* const value = m_pMovie->FindVariable(variable);
    return value != nullptr && value->ToBool();
}

inline void pongFrontendLive::SetBool(const char* variable, bool value) {
    if (rage::swfVALUE* const target = m_pMovie->FindOrAddVariable(variable)) {
        target->m_bool = value;
        target->m_type = rage::SWF_VALUE_BOOL;
    }
}

inline void pongFrontendLive::SetLine(const char* variable, int line, int32_t value) {
    m_pMovie->SetArrayElement(variable, line, rage::swfVALUE(value));
}

inline void pongFrontendLive::SetLine(const char* variable, int line, const char* text) {
    m_pMovie->SetArrayElement(variable, line, rage::swfVALUE(text));
}

/** The user wants to see his list of friends. */
inline bool pongFrontendLive::WantsFriends() {
    return ReadBool("SHOW_FRIENDS_LIST");
}

inline void pongFrontendLive::ShowFriends() {
    SetBool("SHOW_FRIENDS_LIST", false);
    XShowFriendsUI(static_cast<uint32_t>(g_pInputDataMgr->m_activeIndex));
}

/** What the user has asked for has been done, or is not possible. */
inline void pongFrontendLive::ClearCommands() {
    SetBool("SHOW_GAMER_TAG", false);
    SetBool("SHOW_FRIENDS_LIST", false);
}

inline void pongFrontendLive::StopCountdown() {
    m_isCountdownRunning = false;
}

inline void pongFrontendLive::SetPreviousPage(int32_t page) {
    rage_debugLog("PreEnterLobbyState = %d", page);
    m_previousPage = page;
}

/** Takes the ring of lights away. */
inline void pongFrontendLive::HideStatus() {
    g_pShellContext->m_pHud->SetStatus(-1, -1, nullptr);
}

/** Shows only the ring of lights until something has happened. */
inline void pongFrontendLive::EnterLimbo(int32_t lobbyState) {
    rage_debugLog("Entering limbo, state = %s", lobbyState == LOBBY_JOINING ? "LOBBY_STATE_JOINING" : "LOBBY_STATE_STARTING");
    m_isInLimbo = true;
    m_lobbyState = lobbyState;
}
