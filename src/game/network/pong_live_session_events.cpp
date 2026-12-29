/**
 * pong_live_session_events.cpp — what happens in the sessions of pongLiveManager
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_live_manager.hpp"

#include <cstring>
#include <new>

#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_match_properties.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_game_modes.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_message_queue.hpp"
#include "game/network/pong_net_message_requester.hpp"
#include "game/network/pong_net_messages_session.hpp"
#include "game/network/pong_net_messages_timing.hpp"
#include "game/network/pong_net_session_gamers.hpp"
#include "game/network/pong_net_singles_client.hpp"
#include "game/network/pong_net_spectator_client.hpp"
#include "game/network/pong_net_tuning.hpp"
#include "game/pong_controls.hpp"
#include "platform/platform.h"
#include "rage/debug_log.h"
#include "rage/network/rl_voice.hpp"
#include "rage/network/sn_notify.hpp"


namespace {

constexpr int kMatchSession = 0;
constexpr int kSpectatorSession = 1;
const char* const kSessionNames[] = {"GameSession", "SpectatorSession"};   // @ 0x825C2DB0

bool IsSystemLink(const rage::snSession& session) {
    return session.GetOnlineSession().GetConfig().m_type == rage::rlSession::kSystemLink;
}

bool IsGameRunning() {
    const PongNetGameModeManager* const modes = PongNet::Get()->m_pGameModes;
    return modes->m_mode != kNoMode && modes->m_pCoordinator != nullptr;
}

void CopyProperties(pongMatchProperties& properties, const rage::snSession& session) {
    const void* const attributes = &session.GetOnlineSession().GetConfig().m_attributes;
    if (&properties != attributes) {
        memcpy(&properties, attributes, sizeof(properties));
    }
}

/**
 * Whether two gamers are at the same place and hear each other. The values are those of kGamerStep,
 * what they stand for follows from the use here and in the coordinators.
 */
bool CanHear(Gamer& listener, Gamer& talker) {
    constexpr int kInLobby = 1, kLeavingLobby = 4, kInMatch = 5, kMatchEnds = 7, kMatchOver = 8;

    const int32_t own = GetGamerStep(&listener);
    const int32_t other = GetGamerStep(&talker);
    if (&talker == &listener) {
        return own > 0;
    }
    if (IsSpectator(&listener) != IsSpectator(&talker)) {
        return false;
    }
    if (own >= kInLobby && own <= kLeavingLobby) {
        if (other >= kInLobby && other <= kLeavingLobby) {
            return true;
        }
    } else if (own >= kInMatch && own <= kMatchEnds) {
        if (other >= kInMatch && other <= kMatchEnds && GetTournamentMatch(&talker) == GetTournamentMatch(&listener)) {
            return true;
        }
    } else if (own == kMatchOver && other == kMatchOver) {
        return true;
    }
    return (own == kInMatch && other == kLeavingLobby) || (own == kLeavingLobby && other == kInMatch);
}

}  // namespace

// ── remote gamers ───────────────────────────────────────────────────────────

/** SessionManager::SessionManager @ 0x823A9C60 | size: 0xE8 */
pongLiveManager::SessionManager::SessionManager() {
    sysMemSimpleAllocator_ConstructorInPlace(&m_allocator, m_memory, sizeof(m_memory), 0);
}

/** SessionManager::~SessionManager [vtable slot 0] @ 0x823AA048 | size: 0x50, body @ 0x823A9D48 */
pongLiveManager::SessionManager::~SessionManager() {
    sysMemSimpleAllocator_Destroy(&m_allocator);
}

/** SessionManager::NewGamer [vtable slot 1] @ 0x823A9E88 | size: 0xF8 */
rage::snGamer* pongLiveManager::SessionManager::NewGamer(const netGamerId& id, const char* name,
                                                         const rage::rlPeerDescriptor& address,
                                                         const rage::datBitBuffer* data) {
    if (m_pGamerPool->IsEmpty()) {
        return nullptr;
    }
    Gamer* const gamer = new (m_pGamerPool->Allocate()) Gamer();
    gamer->InitRemote(id, address, name);
    if (data != nullptr) {
        gamer->SetData(data);
    }
    ++m_gamerCount;
    m_onNewGamer(gamer);
    return gamer;
}

/** SessionManager::DeleteGamer [vtable slot 2] @ 0x823A9F80 | size: 0xC8 */
void pongLiveManager::SessionManager::DeleteGamer(rage::snGamer* gamer) {
    Gamer* const ownGamer = ToGamer(gamer);
    m_onDeleteGamer(ownGamer);
    gamer->~snGamer();
    if (ownGamer != nullptr) {
        m_pGamerPool->Free(ownGamer);
    }
    --m_gamerCount;
}

/** pongLiveManager::OnNewGamer @ 0x823AFC68 | size: 0x10 */
void pongLiveManager::OnNewGamer(pongLiveManager* /*manager*/, Gamer* gamer) {
    rage_DebugLog("Alloc'ed a remote gamer: %s", gamer->GetName());
}

/** pongLiveManager::OnDeleteGamer @ 0x823AFC78 | size: 0x188 */
void pongLiveManager::OnDeleteGamer(pongLiveManager* manager, Gamer* gamer) {
    rage_DebugLog("Freed a remote gamer: (%d,%d) %s", GetSessionNumber(gamer, kMatchSession),
                  GetSessionNumber(gamer, kSpectatorSession), gamer->GetName());
    for (int i = 0; i < rage::snSessionManager::kSessionCount; ++i) {
        if (GetSessionNumber(gamer, i) == -1) {
            continue;
        }
        const int number = GetSessionNumber(gamer, i);
        if (manager->GetSessionGamer(i, number) != nullptr) {
            manager->m_sessions[i].m_pGamers[number] = nullptr;
        }
    }
}

/** pongLiveManager::SetGamerNumber @ 0x823ADAC0 | size: 0x88 */
void pongLiveManager::SetGamerNumber(int session, int number, Gamer* gamer) {
    if (static_cast<uint32_t>(number) < static_cast<uint32_t>(kMaxNumbers)) {
        m_sessions[session].m_pGamers[number] = gamer;
    }
    SetSessionNumber(gamer, session, number);
    rage_DebugLog("SetPeer: %d = %s", number, gamer->GetName());
}

// ── joining ─────────────────────────────────────────────────────────────────

/** pongLiveManager::HasPlayerSlot @ 0x823ADB48 | size: 0x108 */
bool pongLiveManager::HasPlayerSlot(bool includesPrivate) {
    constexpr int kWaitingInLobby = 1;   // of kGamerStep, see CanHear

    const rage::snSession* const match = GetNetSession(kMatchSession);
    Gamer* const user = GetLocalGamer();
    if (user == nullptr || GetGamerStep(user) != kWaitingInLobby || match == nullptr) {
        return false;
    }
    const rage::rlSession& session = match->GetOnlineSession();
    int freeSlots = session.GetFreePublicSlots();
    if (includesPrivate) {
        freeSlots += session.GetFreePrivateSlots();
    }
    return freeSlots > 0;
}

/** pongLiveManager::HasSpectatorSlot @ 0x823ADC50 | size: 0x118. The private slots are for the players. */
bool pongLiveManager::HasSpectatorSlot(const Gamer* gamer) const {
    const rage::snSession* const spectators = GetNetSession(kSpectatorSession);
    const rage::snSession* const match = GetNetSession(kMatchSession);
    if (spectators == nullptr || match == nullptr || !spectators->Exists()) {
        return false;
    }
    const rage::rlSession& session = spectators->GetOnlineSession();
    return (match->HasMember(gamer->GetId()) ? session.GetFreePrivateSlots() : session.GetFreePublicSlots()) > 0;
}

/** pongLiveManager::OnJoinRequest @ 0x823AF228 | size: 0x358 */
void pongLiveManager::OnJoinRequest(rage::snSession* session, rage::snNotifyJoinRequest* request) {
    Gamer* const gamer = ToGamer(request->m_pGamer);
    const int index = session == GetNetSession(kMatchSession) ? kMatchSession : kSpectatorSession;
    gamer->SetData(&request->m_requestData);

    if (IsSystemLink(*session)) {
        SinglesNetworkClient* const client = dynamic_cast<SinglesNetworkClient*>(PongNet::Get()->GetClient());
#if !TT_PLATFORM_XBOX360
        if (client == nullptr) {
            request->m_isAccepted = false;
            return;
        }
#endif
        if (GetJoinRole(gamer) == kJoinAsPlayer) {
            rage_DebugLog("Got singles join request");
            const int connection = FindGamerConnection(gamer);
            const bool isAccepted = client->m_connection == kNoConnection;
            if (isAccepted) {
                rage_DebugLog("Accepting peer singles connection");
                client->Connect(connection, true);
            }
            request->m_isAccepted = isAccepted;
        } else if (GetJoinRole(gamer) == kJoinAsSpectator) {
            rage_DebugLog("Got spectator join request");
            Gamer* const spectator = g_pLiveManager->FindGamer(kSpectatorSession, FindGamerConnection(gamer));
            const bool isAccepted =
                spectator != nullptr && client->m_spectators.m_count != client->m_spectators.kMaxSpectators;
            if (isAccepted) {
                client->AddSpectatorConnection(spectator);
            }
            request->m_isAccepted = isAccepted;
        } else {
            request->m_isAccepted = false;
        }
    } else if (index == kMatchSession) {
        request->m_isAccepted = HasPlayerSlot(request->m_includesPrivate);
    } else {
        request->m_isAccepted = HasSpectatorSlot(gamer);
    }

    if (!request->m_isAccepted) {
        rage_DebugLog("NOTIFY_JOIN_REQUEST: REJECTED! %s connection = %d charId = %d", gamer->GetName(),
                      FindGamerConnection(gamer), GetGamerCharacter(gamer));
        return;
    }
    const int number =
        index == kMatchSession ? GetAvailablePeerIndex(kMatchSession) : GetAvailableSpectatorIndex(gamer);
    SetGamerNumber(index, number, gamer);
    if (IsGameRunning()) {
        PongNet::Get()->m_pGameModes->m_pCoordinator->SendLevelConfig(index, number);
    }
    // He is told what we know of him, his number above all.
    if (const rage::datBitBuffer* const data = gamer->GetData()) {
        request->m_replyData = static_cast<const rage::snGamerData&>(*data);
    }
    rage_DebugLog("NOTIFY_JOIN_REQUEST: %s peerIndex = %d connection = %d charId = %d,%d", gamer->GetName(),
                  GetSessionNumber(gamer, index), FindGamerConnection(gamer), GetGamerCharacter(gamer),
                  GetGamerVariation(gamer));
}

/** pongLiveManager::OnJoined @ 0x823AF580 | size: 0x198 */
void pongLiveManager::OnJoined(rage::snSession* session, const rage::snNotifyJoin* notification) {
    if (session->IsHost()) {
        return;
    }
    Gamer* const gamer = ToGamer(notification->m_pGamer);
    gamer->SetData(&notification->m_data);

    if (!IsSystemLink(*session)) {
        if (IsLocalGamerWatching()) {
            m_pRequester->StartRequest(PlayerCacheMessage::s_type.m_id, kSpectatorSession, {this, &OnPlayerCache});
        }
        return;
    }
#if !TT_PLATFORM_XBOX360
    // Without a client there is nothing to connect yet. StartNextMatch does it, as in a match over the server.
    if (PongNet::Get()->GetClient() == nullptr) {
        return;
    }
#endif
    const rage::snConnection* const host = m_sessionManager.GetConnections().Find(session->GetHostAddress());
    const int connection = host != nullptr ? host->GetId() : kNoConnection;
    if (GetJoinRole(gamer) == kJoinAsPlayer) {
        rage_DebugLog("NOTIFY_JOIN_SUCCESS: Successfully joined system link as singles player");
        dynamic_cast<SinglesNetworkClient*>(PongNet::Get()->GetClient())->Connect(connection, false);
    } else if (GetJoinRole(gamer) == kJoinAsSpectator) {
        rage_DebugLog("NOTIFY_JOIN_SUCCESS: Successfully joined system link as singles spectator");
        dynamic_cast<SpectatorNetworkClient*>(PongNet::Get()->GetClient())->Connect(connection);
    }
}

/** pongLiveManager::OnPlayerCache @ 0x823B0560 | size: 0x68, called by 0x823B3EF8 */
void pongLiveManager::OnPlayerCache(void* manager, bool isReceived, int /*connection*/, rage::datBitBuffer* buffer) {
    if (isReceived) {
        const PooledMessage<PlayerCacheMessage> message;
        message->Read(*buffer);
        static_cast<pongLiveManager*>(manager)->m_gamerCache.CopyFrom(message->m_cache);
    }
}

/** pongLiveManager::HostSpectatorSession @ 0x823AE2A8 | size: 0x1C0 */
void pongLiveManager::HostSpectatorSession() {
    constexpr int kPublicSlots = 4;
    constexpr uint32_t kFlags = rage::rlSession::kNoPresence | rage::rlSession::kNoJoinInProgress;

    Gamer* const user = GetGamer(g_pInputDataMgr->m_activeIndex);
    pongMatchProperties properties;
    CopyProperties(properties, *GetNetSession(kMatchSession));
    properties.Set(properties.m_isSpectator, pongMatchProperties::FIELD_IS_SPECTATOR, 1);
    properties.Set(properties.m_spectators, pongMatchProperties::FIELD_SPECTATORS, 0);
    properties.Set(properties.m_gameType, pongMatchProperties::FIELD_GAME_TYPE, pongMatchProperties::GAME_TYPE_STANDARD);

    PostEvent(msgNet::kLocalGamerJoingingSpectatorSession, SendNowUnlessLoading());
    GetNetSession(kSpectatorSession)
        ->HostCreate(user, rage::rlSession::kOnline, kPublicSlots, properties.m_maxPlayers.m_value,
                     reinterpret_cast<const rage::rlSchema&>(properties), kFlags);
    GetNetSession(kSpectatorSession)->Join(user, rage::rlSession::kPrivateSlot, false, nullptr);
}

// ── members ─────────────────────────────────────────────────────────────────

/** pongLiveManager::OnGamerAdded @ 0x823AF718 | size: 0x550 */
void pongLiveManager::OnGamerAdded(rage::snSession* session, const rage::snNotifyGamerAdded* notification) {
    const int index = session == GetNetSession(kSpectatorSession) ? kSpectatorSession : kMatchSession;
    Gamer* const gamer = ToGamer(notification->m_pGamer);
    const bool wasShared = gamer->m_isShared;   // the others know what is set here
    gamer->m_isShared = false;
    const bool isUser = gamer->GetId() == GetGamer(g_pInputDataMgr->m_activeIndex)->GetId();

    int number;
    if (session->IsHost() && isUser) {
        number = GetAvailablePeerIndex(index);
        PongNet::Get()->m_pClocks[kSessionClock]->m_isLocked = false;
        m_hasSessionTime = true;
    } else if (index == kSpectatorSession && GetGamerRole(gamer) != kRolePlayer) {
        number = GetSessionNumber(gamer, kSpectatorSession);
    } else {
        number = GetSessionNumber(gamer, kMatchSession);
    }
    SetGamerNumber(index, number, gamer);

    Gamer::SessionFlags& flags = gamer->m_sessions[index];
    flags.m_isMember = true;
    flags.m_isPrivate = session->GetOnlineSession().IsPrivateMember(gamer->GetId());
    flags.m_hasQuit = false;
    gamer->m_isReady = false;

    if (isUser) {
        m_sessions[index].m_ownPlayer = GetSessionNumber(gamer, index);
        if (!session->IsHost()) {
            PongNet::Get()->m_pClocks[kSessionClock]->m_isLocked = false;
        }
    } else {
        PongNet* const net = PongNet::Get();
        if (session->IsHost()) {
            const int connection = FindGamerConnection(gamer);
            if (net->m_pGameModes->m_pCoordinator != nullptr && connection != kNoConnection) {
                const PooledMessage<ForceSessionTimeSyncMessage> message;
                const auto ping = static_cast<uint16_t>(GetConnections()->GetPing(connection));
                const NetTimerBase& clock = *net->m_pClocks[kSessionClock];
                message->m_senderTime = {clock.m_seconds, clock.m_fraction};
                message->m_pingMs = ping;
                net->m_pGameModes->m_pCoordinator->SendMessage(connection, *message, kSendImmediately);
            }
        }
        const bool isSpectator = GetGamerRole(gamer) != kRolePlayer;
        net->SetConnectionPolicies(FindGamerConnection(gamer), isSpectator);
    }

    if (index == kMatchSession) {
        SetPlaying(gamer, false);
    }
    if (IsWatching(gamer)) {
        AddSpectator(gamer);
    }
    gamer->m_isShared = wasShared;

    const int32_t state = GetGamerStep(gamer);
    const int32_t variation = GetGamerVariation(gamer);
    const int32_t character = GetGamerCharacter(gamer);
    rage_DebugLog("NOTIFY_GAMER_ADDED: %s peerIndex = %d connection = %d charId = %d,%d state = %d to %s session", gamer->GetName(),
                  GetSessionNumber(gamer, index), FindGamerConnection(gamer), character, variation, state,
                  kSessionNames[index]);
    PostGameMessagef(msgNet::kGamerAdded, kEventToEveryone, "ii", index, number);
}

/** Expanded inline in the original. */
void pongLiveManager::AddSpectator(Gamer* gamer) {
    for (int i = 0; i < m_spectatorCache.m_count; ++i) {
        if (gamer->GetId() == m_spectatorCache.m_players[i].m_gamer) {
            return;
        }
    }
    const int number = GetSessionNumber(gamer, kSpectatorSession);
    if (m_spectatorCache.m_count >= kMaxSpectators) {
        rage_DebugLog("Gamer cache is full! Could not add '%s'.", gamer->GetName());
        return;
    }
    m_spectatorCache.m_players[m_spectatorCache.m_count++].Set(gamer->GetId(), gamer->GetName(), number, -1, -1);
}

/** Expanded inline in the original. */
void pongLiveManager::OnGamerRemoved(rage::snSession* session, const rage::snNotifyGamerRemoved* notification) {
    const int index = session == GetNetSession(kSpectatorSession) ? kSpectatorSession : kMatchSession;
    Gamer* const gamer = ToGamer(notification->m_pGamer);
    if (gamer == nullptr) {
        return;
    }
    rage_DebugLog("NOTIFY_GAMER_REMOVED: %s peerIndex = %d %s session", gamer->GetName(),
                  GetSessionNumber(gamer, index), kSessionNames[index]);
    PongNetGameModeCoordinator* const coordinator = PongNet::Get()->m_pGameModes->m_pCoordinator;
    if (session != nullptr && coordinator != nullptr) {
        coordinator->OnGamerLeft(session, gamer);
    }

    for (Gamer*& entry : m_sessions[index].m_pGamers) {
        if (entry == gamer) {
            entry = nullptr;
            break;
        }
    }
    rage::rlVoice* const voice = g_pVoice;
    if (voice->IsTalker(gamer)) {
        voice->RemoveTalker(gamer->GetId());
    }
    if (gamer->GetId() == GetGamer(g_pInputDataMgr->m_activeIndex)->GetId()) {
        m_sessions[index].m_ownPlayer = -1;
    }
    gamer->m_sessions[index].m_isMember = false;
    SetSessionNumber(gamer, index, -1);

    const rage::rlPeerDescriptor& host = session->GetHostAddress();
    if (session->IsHost() || !gamer->GetAddress().IsSameConsole(host) || session->GetGamerCount(host) != 0) {
        return;
    }
    rage_DebugLog("Host quit -- starting a 'clean' host migration");
    ElectNewHost(session);
    if (IsGameRunning()) {
        PostEvent(msgNet::kHostQuit, kEventToEveryone);
    }
}

// ── hosts ───────────────────────────────────────────────────────────────────

/** pongLiveManager::ElectNewHost @ 0x823AFE00 | size: 0x318 */
void pongLiveManager::ElectNewHost(rage::snSession* session) {
    if (session->IsHost()) {
        return;
    }
    const int index = session == GetNetSession(kSpectatorSession) ? kSpectatorSession : kMatchSession;
    const Gamer* const user = GetLocalGamer();
    rage::rlPeerDescriptor newHost;
    const int consoleCount = session->GetPeers().GetCount();
    if (consoleCount == 0) {
        newHost = session->GetFirstGamer()->GetAddress();
        rage_DebugLog("Migration -- Electing self %s (%d) as new host!", user->GetName(),
                      GetSessionNumber(GetLocalGamer(), index));
    } else if (consoleCount > 0) {
        // All consoles come to the same result: the member with the lowest number.
        for (int i = 0; i < kMaxNumbers; ++i) {
            if (IsNumberFree(index, i)) {
                continue;
            }
            Gamer* const gamer = GetSessionGamer(index, i);
            if (gamer == nullptr) {
                rage_DebugLog("Migration -- Not electing (%d) -- null gamer ptr!", i);
                continue;
            }
            if (gamer == user || m_sessionManager.GetConnections().IsConnected(gamer->GetAddress(), session)) {
                rage_DebugLog("Migration -- Electing %s (%d) as new host!", gamer->GetName(),
                              GetSessionNumber(gamer, index));
                newHost = gamer->GetAddress();
                break;
            }
            rage_DebugLog("Migration -- Not electing %s (%d) -- not associated!", gamer->GetName(),
                          GetSessionNumber(gamer, index));
        }
    }
    session->Migrate(newHost);
}

/** Expanded inline in the original. */
void pongLiveManager::OnPeerDropped(rage::snSession* session, const rage::snNotifyPeerDropped* notification) {
    if (!session->HasMember(GetGamer(g_pInputDataMgr->m_activeIndex)->GetId())) {
        rage_DebugLog("Host dropped out before we successfully joined! NOT migrating host.");
        return;
    }
    if (session->GetHostAddress().IsSameConsole(notification->m_address)) {
        rage_DebugLog("Lost host connection -- starting a 'dirty' host migration");
        ElectNewHost(session);
    }
}

/** This console may be the new host of the match. Expanded inline in the original. */
void pongLiveManager::OnHostMigrated() {
    pongLiveManager* const manager = g_pLiveManager;
    if (!IsGameRunning() || !manager->GetNetSession(kMatchSession)->IsHost()) {
        return;
    }
    rage_DebugLog("Host Migration Success: We are the new session host");
    PongNetGameModeManager* const modes = PongNet::Get()->m_pGameModes;
    modes->m_state = NetworkClient::kHost;
    modes->m_pCoordinator->m_state = NetworkClient::kHost;

    pongMatchProperties properties;
    if (manager->GetNetSession(kSpectatorSession)->Exists()) {
        rage_DebugLog("HM - got schema from spec session");
        CopyProperties(properties, *GetNetSession(kSpectatorSession));
    } else {
        rage_DebugLog("HM - got schema from game session");
        CopyProperties(properties, *GetNetSession(kMatchSession));
    }
    const int controller = g_pInputDataMgr->m_activeIndex;
    properties.Set(properties.m_hostId, pongMatchProperties::FIELD_HOST_ID, manager->GetGamer(controller)->GetId().m_id);
    reinterpret_cast<const rage::rlSchema&>(properties).Commit(controller);
}

// ── all events ──────────────────────────────────────────────────────────────

/** pongLiveManager::OnSessionEvent @ 0x823AE760 | size: 0xAC8, called by 0x823B3EC0 */
void pongLiveManager::OnSessionEvent(rage::snSession* session, rage::snSession::NotifyCode code,
                                     rage::snNotifyBase* notification) {
    constexpr int kDone = 2, kFailed = 3;

    const int index = session == GetNetSession(kSpectatorSession) ? kSpectatorSession : kMatchSession;
    switch (code) {
    case rage::snSession::kCreated:
        if (GetNetSession(kMatchSession)->IsHost() && IsSystemLink(*GetNetSession(kMatchSession))) {
            m_finder.StartAnswering(GetNetSession(kMatchSession));
        }
        break;
    case rage::snSession::kJoinRequested:
        OnJoinRequest(session, dynamic_cast<rage::snNotifyJoinRequest*>(notification));
        break;
    case rage::snSession::kJoined:
        OnJoined(session, dynamic_cast<rage::snNotifyJoin*>(notification));
        // The players can be watched now.
        if (session->IsHost() && session == GetNetSession(kSpectatorSession) &&
            PongNet::Get()->m_pGameModes->m_pCoordinator != nullptr) {
            const PooledMessage<JoinSpectatorSessionMessage> message;
            message->m_sessionInfo = g_pLiveManager->GetNetSession(kSpectatorSession)->GetInfo();
            SendToMatchMembers(*message);
        }
        break;
    case rage::snSession::kJoinFailed:
        if (!g_pLiveManager->IsLocalGamerWatching() && index == kSpectatorSession) {
            rage_DebugLog("*** Player:\"%s\" failed to join the spectator session!! ***", GetLocalGamer()->GetName());
        }
        break;
    case rage::snSession::kGamerAdded:
        OnGamerAdded(session, dynamic_cast<rage::snNotifyGamerAdded*>(notification));
        break;
    case rage::snSession::kGamerRemoved:
        OnGamerRemoved(session, dynamic_cast<rage::snNotifyGamerRemoved*>(notification));
        break;
    case rage::snSession::kPeerDropped:
        OnPeerDropped(session, dynamic_cast<rage::snNotifyPeerDropped*>(notification));
        break;
    case rage::snSession::kMigrated:
        if (index == kMatchSession) {
            OnHostMigrated();
        }
        break;
    case rage::snSession::kMigrateFailed:
        rage_DebugLog("Host Migration Failed: Trying again...");
        ElectNewHost(session);
        break;
    case rage::snSession::kStarted:
        if (index == kMatchSession) {
            pongMatchProperties properties;
            const bool hasSpectators = !IsLocalGamerWatching() && GetMatchProperties(&properties) &&
                                       properties.m_spectators.m_value == 1;
            if (hasSpectators && GetNetSession(kMatchSession)->IsHost()) {
                HostSpectatorSession();
            }
        }
        m_sessions[index].m_startState = kDone;
        break;
    case rage::snSession::kStartFailed:
        m_sessions[index].m_startState = kFailed;
        break;
    case rage::snSession::kArbitrationRegistered:
        m_sessions[index].m_arbitrationState = kDone;
        break;
    case rage::snSession::kArbitrationFailed:
        m_sessions[index].m_arbitrationState = kFailed;
        break;
    case rage::snSession::kDestroyed:
        rage_DebugLog("NOTIFY_DESTROY_SUCCEEDED for %s", kSessionNames[index]);
        break;
    case rage::snSession::kDestroyFailed:
        rage_DebugLog("NOTIFY_DESTROY_FAILED for %s", kSessionNames[index]);
        break;
    default:
        break;
    }
}

/** pongLiveManager::OnGamerEvent @ 0x823AE4C8 | size: 0x298, called by 0x823B3EF0 */
void pongLiveManager::OnGamerEvent(rage::rlGamer* gamer, rage::rlGamer::NotifyCode code, void* argument) {
    const int controller = gamer->GetLocalIndex();
    switch (code) {
    case rage::rlGamer::kFriendPresenceChanged:
    case rage::rlGamer::kSignedOnline:
        m_needsFriends[controller] = true;
        break;
    case rage::rlGamer::kProfileChanged:
        m_needsProfile[controller] = true;
        break;
    case rage::rlGamer::kSignedIn:
        m_needsProfile[controller] = true;
        m_needsAchievements[controller] = true;
        PostEvent(msgUI::kUserSignedIn, kEventToEveryone, controller);
        break;
    case rage::rlGamer::kSignedOut:
        PostEvent(msgUI::kUserSignedOut, kEventToEveryone, controller);
        break;
    case rage::rlGamer::kSignedOffline:
        PostEvent(msgUI::kUserSignedOffline, kEventToEveryone, controller);
        if (gamer == GetLocalGamer()) {
            g_pVoice->RemoveAllTalkers();
            SetGamerStep(GetLocalGamer(), 0);
            if (IsGameRunning()) {
                PongNet::Get()->m_pGameModes->Stop();
                LeaveSessions();
            }
        }
        break;
    case rage::rlGamer::kInvitedToGame:
    case rage::rlGamer::kJoinedFriend:
        rage_DebugLog("Join From Hud -- Got invite or join via presenece notification");
        m_hasJoinRequest = true;
        m_joinRequest.m_session = *static_cast<const rage::rlSessionInfo*>(argument);
        m_joinRequest.m_controller = controller;
        m_joinRequest.m_isInvite = code == rage::rlGamer::kInvitedToGame;
        PostEvent(msgUI::kJoinFromHudRequested, kEventToEveryone);
        break;
    default:
        break;
    }
}

// ── each frame ──────────────────────────────────────────────────────────────

/** pongLiveManager::UpdateTalkers @ 0x823B0118 | size: 0x300. The object is not used. */
void pongLiveManager::UpdateTalkers() {
    Gamer* const user = GetLocalGamer();
    if (user == nullptr) {
        return;
    }
    for (int i = 0; i < rage::snSessionManager::kSessionCount; ++i) {
        const rage::snSession* const session = g_pLiveManager->GetNetSession(i);
        if (session == nullptr || session->GetOnlineSession().GetPublicMemberCount() +
                                          session->GetOnlineSession().GetPrivateMemberCount() <= 0) {
            continue;
        }
        for (Gamer* const gamer : SessionGamers(session)) {
            if (gamer == nullptr) {
                continue;
            }
            if (!CanHear(*user, *gamer)) {
                rage::rlVoice* const voice = g_pVoice;
                if (voice->IsTalker(gamer)) {
                    voice->RemoveTalker(gamer->GetId());
                }
            } else if (!g_pVoice->IsTalker(gamer)) {
                rage::netAddress address;
                if (g_pLiveManager->m_sessionManager.GetConnections().Resolve(gamer->GetAddress(), *session, address)) {
                    g_pVoice->AddTalker(gamer, address.m_ip);
                }
            }
        }
    }
}

/** pongLiveManager::UpdateSessionClock @ 0x823B0418 | size: 0x148 */
void pongLiveManager::UpdateSessionClock() {
    const bool isInMatch = GetNetSession(kMatchSession)->HasMember(GetGamer(g_pInputDataMgr->m_activeIndex)->GetId());
    const bool isWatching = IsLocalGamerInSpectatorSession();
    if ((isInMatch && GetNetSession(kMatchSession)->IsHost()) ||
        (!isInMatch && isWatching && GetNetSession(kSpectatorSession)->IsHost())) {
        return;   // the others have the time from here
    }
    const PongNet* const net = PongNet::Get();
    if (net->m_pClocks[kSessionClock]->m_timeSinceSync > net->m_pTuning->m_timeSyncLimit &&
        net->m_pGameModes->m_pCoordinator != nullptr) {
        net->m_pGameModes->m_pCoordinator->RequestSessionTimeSync();
    }
}
