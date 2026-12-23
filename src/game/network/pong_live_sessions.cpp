/**
 * pong_live_sessions.cpp — finding, opening, joining and leaving the sessions of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_live_manager.hpp"

#include "game/pong_controls.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/network/pong_match_properties.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_message_queue.hpp"
#include "game/network/pong_net_message_requester.hpp"
#include "game/network/pong_net_session_gamers.hpp"
#include "rage/network/rl_voice.hpp"
#include "rage/network/sn_gamer.hpp"
#include "rage/sys_param.hpp"
#include "xam/input.h"

extern "C" void nop_8240E6D0(const char* format, ...);   // debug output, empty in the shipped game
extern ControllerRecords* g_pInputDataMgr;               // @ 0x8271A31C

sysParam g_forceSyslink("forcesyslink");                 // @ 0x825D0FDC

namespace {

constexpr int kMatchSession = 0;
constexpr int kSpectatorSession = 1;
constexpr int kSessionCount = 2;
const char* const kSessionNames[kSessionCount] = {"GameSession", "SpectatorSession"};   // @ 0x825C2DB0

/** With "-forcesyslink" Xbox Live is not used. */
struct SessionKind {
    int32_t m_type = rage::rlSession::kOnline;
    uint32_t m_flags = rage::rlSession::kUsesStats | rage::rlSession::kUsesArbitration;

    SessionKind() {
        if (g_forceSyslink.IsSet()) {
            m_type = rage::rlSession::kSystemLink;
            m_flags = 0;
        }
    }
};

bool IsMember(const rage::snSession* session, const pongLiveManager::Gamer& gamer) {
    return session->HasMember(gamer.GetId());
}

} // namespace

// ── finding ─────────────────────────────────────────────────────────────────

/** pongLiveManager::FindSessions @ 0x823AD528 | size: 0xDC */
void pongLiveManager::FindSessions(int controller, const rage::rlSchema& query) {
    constexpr int kSearching = 1;
    constexpr int kInterval = 500, kAttempts = 10;

    if (m_finder.IsSearching()) {
        nop_8240E6D0("FindSessions: last find is still pending...");
        return;
    }
    Gamer* const gamer = GetGamer(controller);
    ClearFoundSessions();
    m_searchState = kSearching;
    if (g_forceSyslink.IsSet()) {
        m_finder.FindSyslink(kInterval, kAttempts, nullptr);
    } else {
        m_finder.FindOnline(gamer, 1, kMaxFound, query, 0);
    }
}

/** pongLiveManager::ClearFoundSessions @ 0x823B2C90 | size: 0x88 */
void pongLiveManager::ClearFoundSessions() {
    m_foundCount = 0;
    for (int i = 0; i < kMaxFound; ++i) {
        m_pingQueries[i].Cancel();
        m_pingReports[i].m_hasSucceeded = false;
        m_pingReports[i].m_isDone = false;
    }
}

// ── opening and joining ─────────────────────────────────────────────────────

/** Expanded inline in the original. */
void pongLiveManager::ResetLobbyClock() {
    pongnet::NetTimedMessageSortedQueue* const clock = pongnet::PongNet::Get()->m_pClocks[pongnet::kSessionClock];
    clock->Reset();
    pongnet::PongNet::Get()->m_pClocks[pongnet::kSessionClock]->m_isLocked = true;
    m_hasSessionTime = false;
    m_roundTrips.Reset();
}

/** pongLiveManager::HostSession @ 0x823AD608 | size: 0x128 */
void pongLiveManager::HostSession(int controller, const pongMatchProperties& properties) {
    Gamer* const gamer = GetGamer(controller);
    pongnet::SetGamerRole(gamer, pongnet::kRolePlayer);
    const int32_t privateSlots = properties.m_privateSlots.m_value;
    const int32_t publicSlots = properties.m_maxPlayers.m_value - privateSlots;
    const SessionKind kind;
    GetNetSession(kMatchSession)
        ->HostCreate(gamer, kind.m_type, publicSlots, privateSlots,
                     reinterpret_cast<const rage::rlSchema&>(properties), kind.m_flags);
    GetNetSession(kMatchSession)->Join(gamer, rage::rlSession::kPublicSlot, false, nullptr);
    ResetLobbyClock();
}

/** pongLiveManager::JoinSession @ 0x823AD730 | size: 0x1DC */
void pongLiveManager::JoinSession(const rage::rlSessionInfo& info, int controller, bool isPrivate, bool isRanked) {
    nop_8240E6D0("Requesting to join game session...");
    Gamer* const gamer = GetGamer(controller);
    const SessionKind kind;
    GetNetSession(kMatchSession)->GuestCreate(gamer, kind.m_type, info, kind.m_flags, isRanked);
    const int32_t variation = pongnet::GetGamerValue(gamer, pongnet::kGamerVariation);
    const int32_t character = pongnet::GetGamerValue(gamer, pongnet::kGamerCharacter);
    nop_8240E6D0("Local gamer %s (index = %d) joining %s game session with characterId = %d,%d", gamer->GetName(),
                 controller, isRanked ? "RANKED" : "STANDARD", character, variation);
    const rage::netBitBuffer* const data = gamer->GetData();
    GetNetSession(kMatchSession)
        ->Join(gamer, isPrivate ? rage::rlSession::kPrivateSlot : rage::rlSession::kPublicSlot, isPrivate,
               data);
    ResetLobbyClock();
}

/** pongLiveManager::JoinSpectatorSession @ 0x823AD910 | size: 0x1AC */
void pongLiveManager::JoinSpectatorSession(const rage::rlSessionInfo& info, int controller, bool isPrivate) {
    constexpr int kJoiningSpectators = 0x3838;   // event
    constexpr uint32_t kFlags = rage::rlSession::kNoPresence | rage::rlSession::kNoJoinInProgress;

    // This one does not look at "-forcesyslink".
    nop_8240E6D0("Requesting to join spectator session...");
    pongnet::PostEvent(kJoiningSpectators, pongnet::EventTargetUnlessState8());
    Gamer* const gamer = GetGamer(controller);
    GetNetSession(kSpectatorSession)->GuestCreate(gamer, rage::rlSession::kOnline, info, kFlags, false);
    const int32_t variation = pongnet::GetGamerValue(gamer, pongnet::kGamerVariation);
    const int32_t character = pongnet::GetGamerValue(gamer, pongnet::kGamerCharacter);
    // The variation is passed, but has no place in the text.
    nop_8240E6D0("Local gamer %s (index = %d) joining spectator session with characterId = %d", gamer->GetName(),
                 controller, character, variation);
    const rage::netBitBuffer* const data = gamer->GetData();
    GetNetSession(kSpectatorSession)
        ->Join(gamer, isPrivate ? rage::rlSession::kPrivateSlot : rage::rlSession::kPublicSlot, isPrivate,
               data);
    m_pRequester->Cancel();
}

// ── leaving ─────────────────────────────────────────────────────────────────

/** pongLiveManager::LeaveSessions @ 0x823ADEE0 | size: 0x338 */
void pongLiveManager::LeaveSessions() {
    if (HasOldSession()) {
        return;
    }
    m_opponentPlayer = -1;
    g_pVoice->RemoveAllTalkers();

    // The user keeps his character, but not what he was in the match.
    Gamer* const gamer = GetGamer(g_pInputDataMgr->m_activeIndex);
    pongnet::SetGamerUnk41(gamer, 0);
    const int32_t variation = pongnet::GetGamerVariation(gamer);
    const int32_t character = pongnet::GetGamerCharacter(gamer);
    g_pGameData->SetCharacter(0, character, variation);
    pongnet::SetGamerRole(gamer, pongnet::kRolePlayer);
    for (Gamer::SessionFlags& flags : gamer->m_sessions) {
        flags = {};
    }

    if (gamer->IsOnline()) {
        if (IsMember(GetNetSession(kSpectatorSession), *gamer)) {
            GetNetSession(kSpectatorSession)->Leave(gamer);
        }
        if (IsMember(GetNetSession(kMatchSession), *gamer)) {
            GetNetSession(kMatchSession)->Leave(gamer);
        }
    }

    nop_8240E6D0("Terminating the old session...");
    m_finder.StopAnswering();
    for (int i = 0; i < kSessionCount; ++i) {
        m_sessions[i].m_ownPlayer = -1;
        pongnet::SetSessionNumber(gamer, i, -1);
        if (GetNetSession(i)->Exists() || GetNetSession(i)->IsBusy()) {
            nop_8240E6D0("Destroying %s session", kSessionNames[i]);
            m_sessions[i].m_isUsed = true;
            GetNetSession(i)->Destroy();
        }
    }
    ResetLobbyClock();
}

/**
 * pongLiveManager::EndSession @ 0x823ADD68 | size: 0x178
 *
 * Ends the match session. The session of the spectators is started, not ended, if
 * this console is its host.
 */
void pongLiveManager::EndSession() {
    nop_8240E6D0("pongLiveManager::EndSession() called..");

    // Without a user the original goes on with a null pointer.
    if (!GetGamer(g_pInputDataMgr->m_activeIndex)->IsOnline()) {
        nop_8240E6D0("pongLiveManager::EndSession() -- user is offline, can't end or write stats");
        return;
    }

    GetNetSession(0)->End();
    rage::snSession* const spectators = GetNetSession(1);
    if (spectators->IsHost() && (spectators->Exists() || spectators->IsBusy())) {
        spectators->Start();
    }
}

/** pongLiveManager::HasOldSession @ 0x823AE218 | size: 0x8C */
bool pongLiveManager::HasOldSession() const {
    for (int i = 0; i < kSessionCount; ++i) {
        if (m_sessions[i].m_isUsed && GetNetSession(i)->Exists()) {
            return true;
        }
    }
    return false;
}

// ── gamers ──────────────────────────────────────────────────────────────────

/** pongLiveManager::CacheGamers @ 0x823B2968 | size: 0x240 */
void pongLiveManager::CacheGamers() {
    m_gamerCache.m_playerCount = 0;
    const int session = g_pLiveManager->IsLocalGamerWatching() ? kSpectatorSession : kMatchSession;
    for (Gamer* const gamer : pongnet::SessionGamers(GetNetSession(session))) {
        const int32_t role = pongnet::GetGamerValue(gamer, pongnet::kGamerRole);
        if (role != pongnet::kRolePlayer && role != pongnet::kRoleSpectator) {
            continue;
        }
        const int32_t variation = pongnet::GetGamerValue(gamer, pongnet::kGamerVariation);
        const int32_t character = pongnet::GetGamerValue(gamer, pongnet::kGamerCharacter);
        const int32_t number = pongnet::GetSessionNumber(gamer, session);
        if (m_gamerCache.m_playerCount >= netPlayerCache::kMaxPlayers) {
            nop_8240E6D0("Gamer cache is full! Could not add '%s'.", gamer->GetName());
            continue;
        }
        netCachedPlayer& player = m_gamerCache.m_players[m_gamerCache.m_playerCount];
        ++m_gamerCache.m_playerCount;
        player.Set(gamer->GetId(), gamer->GetName(), number, character, variation);
    }
}

/** pongLiveManager::ShowSignIn @ 0x823AE468 | size: 0x60 */
void pongLiveManager::ShowSignIn() const {
    constexpr uint32_t kOnlineOnly = 2;   // XSSUI_FLAGS_SHOWONLYONLINEENABLED

    uint32_t userCount = 0;
    for (const bool isWanted : m_pOnlineCheck->m_users) {
        if (isWanted) {
            ++userCount;
        }
    }
    XamShowSigninUI(userCount, m_pOnlineCheck->m_needsLive ? kOnlineOnly : 0);
}

// ── how much is sent to the members ─────────────────────────────────────────

namespace {

void SetGamerPolicies(Gamer* gamer, bool isSpectator) {
    const int connection = pongnet::FindGamerConnection(gamer);
    if (connection != pongnet::kNoConnection) {
        pongnet::PongNet::Get()->SetConnectionPolicies(connection, isSpectator);
    }
}

} // namespace

/** pongLiveManager::SetSpectatedPolicies @ 0x823B3068 | size: 0x118 — for all other members of session 1 */
void pongLiveManager::SetSpectatedPolicies() {
    const Gamer* const localGamer = GetGamer(pongnet::GetLocalGamerIndex());
    for (Gamer* const gamer : pongnet::SessionGamers(GetNetSession(kSpectatorSession))) {
        if (gamer != localGamer) {
            SetGamerPolicies(gamer, true);
        }
    }
}

/** pongLiveManager::SetMatchPolicies @ 0x823B3180 | size: 0x1A0 — for all members of session 0 */
void pongLiveManager::SetMatchPolicies() {
    const Gamer* const localGamer = GetGamer(pongnet::GetLocalGamerIndex());
    for (Gamer* const gamer : pongnet::SessionGamers(GetNetSession(kMatchSession))) {
        const bool isPlayer = gamer != localGamer && pongnet::GetGamerValue(gamer, pongnet::kGamerRole) != pongnet::kRoleSpectator;
        SetGamerPolicies(gamer, !isPlayer);
    }
}

/** pongLiveManager::SetSpectatorPolicies @ 0x823B3320 | size: 0x158 — for members of session 1 that are not in session 0 */
void pongLiveManager::SetSpectatorPolicies() {
    const Gamer* const localGamer = GetGamer(pongnet::GetLocalGamerIndex());
    for (Gamer* const gamer : pongnet::SessionGamers(GetNetSession(kSpectatorSession))) {
        if (gamer != localGamer && !GetNetSession(kMatchSession)->HasMember(gamer->GetId())) {
            SetGamerPolicies(gamer, true);
        }
    }
}

/** pongLiveManager::SetMemberPolicies @ 0x823B2FD8 | size: 0x90 */
void pongLiveManager::SetMemberPolicies() {
    if (pongnet::GetGamerValue(GetGamer(pongnet::GetLocalGamerIndex()), pongnet::kGamerRole) != pongnet::kRolePlayer) {
        SetSpectatedPolicies();
    } else {
        SetMatchPolicies();
        SetSpectatorPolicies();
    }
}

// ── numbers ─────────────────────────────────────────────────────────────────

/**
 * pongLiveManager::GetAvailablePeerIndex @ 0x823AD240 | size: 0xBC
 * First free slot of a session, -1 if there is none.
 */
int pongLiveManager::GetAvailablePeerIndex(int session) const {
    for (int number = 0; number < kMaxNumbers; ++number) {
        if (IsNumberFree(session, number)) {
            return number;
        }
    }
    nop_8240E6D0("pongLiveManager::GetAvailablePeerIndex() Out of peer indexes!!!");
    return -1;
}

/**
 * pongLiveManager::GetAvailableSpectatorIndex @ 0x823AD300 | size: 0x130
 * A gamer who is in the match keeps the number that he has there. Others get a free
 * number of the second session behind those that are reserved there.
 */
int pongLiveManager::GetAvailableSpectatorIndex(Gamer* gamer) const {
    if (GetNetSession(0)->HasMember(gamer->GetId())) {
        return pongnet::GetSessionNumber(gamer, 0);
    }
    // The original does not check that there is a second session.
    const int reserved = GetNetSession(1)->GetOnlineSession().GetConfig().m_privateSlots;
    for (int number = reserved; number < kMaxNumbers; ++number) {
        if (static_cast<uint32_t>(number) >= static_cast<uint32_t>(kMaxNumbers) || IsNumberFree(1, number)) {
            return number;
        }
    }
    nop_8240E6D0("pongLiveManager::GetAvailableSpectatorIndex() Out of peer indexes!!!");
    return -1;
}
