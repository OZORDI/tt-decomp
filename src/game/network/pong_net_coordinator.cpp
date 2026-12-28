/**
 * pong_net_coordinator.cpp — PongNetGameModeCoordinator
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/match/pong_message_ids.hpp"
#include "game/network/net_io_bit_buffer.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_level_data.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_clock.hpp"
#include "game/network/pong_live_manager.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_game_modes.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_message_queue.hpp"
#include "game/network/pong_net_message_requester.hpp"
#include "game/network/pong_net_messages_match.hpp"
#include "game/network/pong_net_messages_session.hpp"
#include "game/network/pong_net_messages_timing.hpp"
#include "game/network/pong_net_session_gamers.hpp"
#include "game/network/pong_net_singles_client.hpp"
#include "rage/debug_log.h"
#include "rage/network/rl_gamer.hpp"


using rage::datBitBuffer;

namespace {

// ── In the session manager ──────────────────────────────────────────────────

// ── In a gamer ──────────────────────────────────────────────────────────────

constexpr int kMatchSession = 0;
constexpr int kSpectatorSession = 1;
constexpr float kHalfMillisecond = 0.0005f;   // @ 0x8202D064

// ── Events ──────────────────────────────────────────────────────────────────

bool& HasQuit(Gamer* gamer, int session) {
    return gamer->m_sessions[session].m_hasQuit;
}

/** Receives a message whose Use does all the work. */
template <class Message>
void UseMessage(datBitBuffer& buffer) {
    const PooledMessage<Message> message;
    message->Read(buffer);
    message->Use();
}

/** Half of the time to the other machine and back, as both have measured it. In seconds. */
float OneWaySeconds(uint16_t ping, uint16_t otherPing) {
    return static_cast<float>(static_cast<uint32_t>(ping) + otherPing) * kHalfMillisecond;
}

/** Player of the first session whose connection is open. The own machine needs none. */
bool IsPresent(Gamer* gamer, int index) {
    return gamer != nullptr && gamer->m_sessions[0].m_isMember &&
           (IsGamerConnected(gamer) || g_pLiveManager->m_sessions[0].m_ownPlayer == index);
}

} // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Life
// ─────────────────────────────────────────────────────────────────────────────

/** PongNetGameModeCoordinator::PongNetGameModeCoordinator @ 0x8239E328 | size: 0x100 */
PongNetGameModeCoordinator::PongNetGameModeCoordinator() {
    Clear();
    m_pRequester = new SessionMessageRequester;
    m_pRequester->Start(nullptr);
    m_messageHandler.Bind(this, &DispatchMessage);
}

/**
 * PongNetGameModeCoordinator::~PongNetGameModeCoordinator @ 0x8239E478 | size: 0x78
 * As in the original, the requester is not deleted.
 */
PongNetGameModeCoordinator::~PongNetGameModeCoordinator() {
    Clear();
}

void PongNetGameModeCoordinator::Clear() {
    NetworkClient::Reset();
    for (SessionEntry& session : m_sessions) {
        session.m_state = SessionEntry::kNone;
    }
    m_hasWrittenStats = false;
}

/** PongNetGameModeCoordinator::SetState @ 0x8239E4F0 | size: 0xA0. Listens to the session of this state. */
bool PongNetGameModeCoordinator::SetState(int state) {
    m_sessionEvents.Bind<PongNetGameModeCoordinator, &PongNetGameModeCoordinator::OnSessionEvent>(this);

    const int index = state == kSpectator ? kSpectatorSession : kMatchSession;
    m_sessions[index].m_state = SessionEntry::kStateSet;
    m_sessions[index].m_isListening = true;
    GetSession(index)->AddHandler(&m_sessionEvents);

    return NetworkClient::SetState(state);
}

/** PongNetGameModeCoordinator::TakeOver @ 0x8239E590 | size: 0x114 */
bool PongNetGameModeCoordinator::TakeOver(PongNetGameModeCoordinator& other) {
    const bool isActive = SetState(other.m_state);
    for (int i = 0; i < kSessionCount; ++i) {
        m_sessions[i] = other.m_sessions[i];
    }
    if (g_pLiveManager->IsLocalGamerWatching()) {
        rage_DebugLog("Requesting current copy of GameModeData");
        RequestGameModeData();
    }
    return isActive;
}

/** PongNetGameModeCoordinator::Update @ 0x8239E8E0 | size: 0x3C */
void PongNetGameModeCoordinator::Update() {
    if (m_pRequester->m_status == SessionMessageRequester::kWaiting) {
        m_pRequester->Update();
    }
}

/** PongNetGameModeCoordinator::Reset @ 0x8239E920 | size: 0xC8 */
void PongNetGameModeCoordinator::Reset() {
    rage_DebugLog("PongNetGameModeCoordinator::Reset()");
    NetworkClient::Reset();
    for (int i = 0; i < kSessionCount; ++i) {
        if (m_sessions[i].m_isListening) {
            GetSession(i)->GetNotifier().Remove(&m_sessionEvents);
        }
        m_sessions[i] = {};
    }
    m_pRequester->Reset();
    m_hasWrittenStats = false;
}

/** PongNetGameModeCoordinator::StartSession @ 0x8239FEB0 | size: 0x10C */
void PongNetGameModeCoordinator::StartSession() {
    if (g_pLiveManager->IsLocalGamerWatching()) {
        m_sessions[kSpectatorSession].m_state = SessionEntry::kStarted;
        return;
    }
    m_sessions[kMatchSession].m_state = SessionEntry::kStarted;
    rage::snSession* const match = g_pLiveManager->GetNetSession(kMatchSession);
    if (!match->IsHost()) {
        return;
    }
    rage_DebugLog("pongLiveManager::StartSession called..");

    // Nobody can join a match that has begun.
    match->ChangePresence(rage::rlSession::kNoMatchmaking | rage::rlSession::kNoInvites |
                          rage::rlSession::kNoJoinViaPresence | rage::rlSession::kNoJoinInProgress);
    match->Start();
    g_pLiveManager->m_sessions[kMatchSession].m_startState = 1;
    g_pLiveManager->m_sessions[kMatchSession].m_arbitrationState = 1;
}

// ─────────────────────────────────────────────────────────────────────────────
// Players
// ─────────────────────────────────────────────────────────────────────────────

/** PongNetGameModeCoordinator::AreAllPlayersReady @ 0x8239E6B0 | size: 0x11C */
bool PongNetGameModeCoordinator::AreAllPlayersReady() const {
    constexpr int kFirst = 1, kLast = 5;   // of kGamerStep
    const int count = GetPlayerCount();
    for (int i = 0; i < count; ++i) {
        Gamer* gamer = g_pLiveManager->GetSessionGamer(kMatchSession, i);
        if (!IsPresent(gamer, i) || GetGamerStep(gamer) < kFirst || GetGamerStep(gamer) > kLast) {
            return false;
        }
    }
    return true;
}

/** PongNetGameModeCoordinator::AreAllPlayersAt @ 0x8239E7D0 | size: 0x110 */
bool PongNetGameModeCoordinator::AreAllPlayersAt(int step) const {
    const int count = GetPlayerCount();
    for (int i = 0; i < count; ++i) {
        Gamer* gamer = g_pLiveManager->GetSessionGamer(kMatchSession, i);
        if (!IsPresent(gamer, i) || GetGamerStep(gamer) < step) {
            return false;
        }
    }
    return true;
}

/** PongNetGameModeCoordinator::HasPlayerLeft @ 0x8239FD78 | size: 0x84 */
bool PongNetGameModeCoordinator::HasPlayerLeft(int index) const {
    Gamer* gamer = g_pLiveManager->GetSessionGamer(kMatchSession, index);
    return !IsPresent(gamer, index) || HasQuit(gamer, kMatchSession);
}

/** PongNetGameModeCoordinator::SendGamerUpdateTo @ 0x8239F718 | size: 0x104 */
bool PongNetGameModeCoordinator::SendGamerUpdateTo(const netGamerId& gamer, int /*receiver*/) {
    const auto find = [](const netGamerId& id) {
        Gamer* found = g_pLiveManager->FindGamer(kMatchSession, id);
        return found != nullptr ? found : g_pLiveManager->FindGamer(kSpectatorSession, id);
    };
    if (find(gamer) == nullptr) {
        return false;
    }
    const PooledMessage<GamerUpdateMessage> message;
    message->m_gamer = gamer;
    message->m_data.Clear();
    if (Gamer* sender = find(message->m_gamer)) {
        WriteGamerChanges(sender, message->m_data);
    }
    SendToAllMembers(*message);
    return true;
}

/** PongNetGameModeCoordinator::SendGamerReady @ 0x8239FE00 | size: 0xAC */
void PongNetGameModeCoordinator::SendGamerReady(const netGamerId& gamer) {
    const PooledMessage<GamerReadyMessage> message;
    message->m_gamer = gamer;
    message->Print();
    message->Use();
    SendToAllMembers(*message);
}

/** PongNetGameModeCoordinator::OnForfeit @ 0x8239FB40 | size: 0xF0 */
void PongNetGameModeCoordinator::OnForfeit(ForfeitMatchMessage& message, bool /*isMessage*/) {
    Gamer* gamer = g_pLiveManager->GetSessionGamer(kMatchSession, message.m_matchIndex);
    if (gamer == nullptr || HasQuit(gamer, kMatchSession)) {
        return;
    }
    SetPlaying(gamer, false);
    HasQuit(gamer, kMatchSession) = true;
    if (GetSession(kSpectatorSession)->HasMember(gamer->GetId())) {
        HasQuit(gamer, kSpectatorSession) = true;
    }
    const int32_t spectatorIndex = GetGamerValue(gamer, kSpectatorIndex);
    rage_DebugLog("Got forfeit: Tagging player %s (%d,%d) as a quitter", gamer->GetName(),
                  GetGamerValue(gamer, kMatchIndex), spectatorIndex);
}

/** PongNetGameModeCoordinator::OnSpectatorForfeit @ 0x8239FC30 | size: 0x6C */
void PongNetGameModeCoordinator::OnSpectatorForfeit(Gamer* gamer) {
    if (gamer == nullptr || HasQuit(gamer, kSpectatorSession)) {
        return;
    }
    HasQuit(gamer, kSpectatorSession) = true;
    rage_DebugLog("Got forfeit: Tagging player %s %d as a quitter for spectator session",
                  gamer->GetName(), GetGamerValue(gamer, kSpectatorIndex));
}

/** PongNetGameModeCoordinator::QuitSpectating @ 0x8239FCA0 | size: 0xD4 */
void PongNetGameModeCoordinator::QuitSpectating() {
    Gamer* gamer = GetLocalGamer();
    rage_DebugLog("Spectator Quitting: Tagging player %s %d as a quitter", gamer->GetName(),
                  GetGamerValue(gamer, kSpectatorIndex));
    HasQuit(gamer, kSpectatorSession) = true;

    const PooledMessage<SpectatorQuitMessage> message;
    message->m_spectatorIndex = GetGamerValue(gamer, kSpectatorIndex);
    SendToSpectatorMembers(*message);
}

/** PongNetGameModeCoordinator::OnGamerLeft @ 0x8239FFC0 | size: 0x15C */
void PongNetGameModeCoordinator::OnGamerLeft(void* session, Gamer* gamer) {
    constexpr int kInMatch = 5, kMatchOver = 8;   // of kGamerStep; the names follow from the use
    if (session == nullptr || gamer == nullptr) {
        return;
    }
    const int index = GetSession(kMatchSession) == session ? kMatchSession : kSpectatorSession;
    if (!IsSessionGamer(gamer) || GetGamerStep(gamer) < kInMatch || GetGamerStep(gamer) >= kMatchOver ||
        IsFinished() || HasQuit(gamer, index)) {
        return;
    }
    const PooledMessage<ForfeitMatchMessage> message;
    message->m_matchIndex = GetGamerValue(gamer, kMatchIndex);
    message->m_spectatorIndex = GetGamerValue(gamer, kSpectatorIndex);
    message->m_time = GetFrameTime();
    OnForfeit(*message, false);
}

/** PongNetGameModeCoordinator::OnSessionEvent @ 0x823A0120 | size: 0x8C */
void PongNetGameModeCoordinator::OnSessionEvent(rage::snSession* session, rage::snSession::NotifyCode code,
                                                rage::snNotifyBase* /*notification*/) {
    const int index = GetSession(kMatchSession) == session ? kMatchSession : kSpectatorSession;
    int32_t& state = m_sessions[index].m_state;
    switch (code) {
    case rage::snSession::kJoined:
        state = SessionEntry::kJoined;
        break;
    case rage::snSession::kLeft:
        state = SessionEntry::kNone;
        break;
    case rage::snSession::kCreateFailed:
    case rage::snSession::kJoinFailed:
        state = SessionEntry::kFailed;
        break;
    default:
        break;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Matches
// ─────────────────────────────────────────────────────────────────────────────

/** PongNetGameModeCoordinator::SendLevelConfig @ 0x8239F820 | size: 0xCC */
void PongNetGameModeCoordinator::SendLevelConfig(int session, int gamerIndex) {
    const int32_t level = GetMatchSettings()->m_level;
    const PooledMessage<LevelConfigMessage> message;
    message->m_level = level;
    if (gamerIndex == kAllGamers) {
        SendToAllMembers(*message);
    } else if (Gamer* gamer = g_pLiveManager->GetSessionGamer(session, gamerIndex)) {
        SendReliableMessage(FindGamerConnection(gamer), *message);
    }
}

/** PongNetGameModeCoordinator::StartNextMatch @ 0x8239F8F0 | size: 0x1B4 */
void PongNetGameModeCoordinator::StartNextMatch(bool isHost) {
    Gamer* opponent = g_pLiveManager->GetSessionGamer(kMatchSession, g_pLiveManager->m_opponentPlayer);
    PongNet* net = PongNet::Get();
    LogicNetworkClient* client;
    if (GetGamerRole(GetLocalGamer()) == kRoleSpectator) {
        Gamer* gamer = GetLocalGamer();
        const int32_t variation = GetGamerVariation(gamer);
        const int32_t character = GetGamerCharacter(gamer);
        gdGameData* const settings = GetMatchSettings();
        settings->SetCharacter(0, character, variation);
        SetGamerRole(gamer, kRolePlayer);
        PostEvent(msgNet::kExitingSpectatorMode, kEventSendNow | kEventPlayer0);
        PostEvent(msgGame::kSetGameLogicType, kEventSendNow, 0);
        client = net->SetClient(PongNet::kSingles);
    } else if (net->m_clientIndex == PongNet::kNoClient) {
        client = net->SetClient(PongNet::kSingles);
    } else {
        client = net->GetClient();
    }

    auto* singles = dynamic_cast<SinglesNetworkClient*>(client);
    if (!singles->HasGameLogic()) {
        net->AttachGameLogic();
    }
    singles->Connect(FindGamerConnection(opponent), isHost);
}

/** PongNetGameModeCoordinator::OnNextMatch @ 0x8239FAA8 | size: 0x94 */
void PongNetGameModeCoordinator::OnNextMatch(NextMatchMessage& message) {
    g_pLiveManager->m_opponentPlayer = message.m_opponentIndex;
    SetTournamentMatch(GetLocalGamer(), message.m_match);
    StartNextMatch(!message.m_isSenderHost);
}

// ─────────────────────────────────────────────────────────────────────────────
// Events and messages
// ─────────────────────────────────────────────────────────────────────────────

/** PongNetGameModeCoordinator::OnEvent @ 0x8239E9E8 | size: 0x2BC */
bool PongNetGameModeCoordinator::OnEvent(const pongMessage& event) {
    switch (event.m_id) {
    case msgGame::kQuitMatch: {
        if (!GetLocalGamer()->IsOnline() || g_pLiveManager->IsLocalGamerWatching()) {
            break;
        }
        const PooledMessage<ForfeitMatchMessage> message;
        message->m_matchIndex = g_pLiveManager->m_sessions[0].m_ownPlayer;
        message->m_spectatorIndex =
            g_pLiveManager->IsLocalGamerInSpectatorSession() ? g_pLiveManager->m_sessions[1].m_ownPlayer : -1;
        message->m_time = GetFrameTime();
        SendToAllMembers(*message);
        OnForfeit(*message, true);
        break;
    }
    case msgGame::kQuitSpectator:
        if (GetLocalGamer()->IsOnline() && g_pLiveManager->IsLocalGamerWatching()) {
            QuitSpectating();
        }
        break;
    case msgNet::kSignalSpectatorSessionLeave: {
        const PooledMessage<LeaveSpectatorSessionMessage> message;
        message->m_time = GetFrameTime();
        SendToAllMembers(*message);
        break;
    }
    case msgNet::kLocalGamerJoingingSpectatorSession:
        m_sessions[kSpectatorSession].m_state = SessionEntry::kStateSet;
        break;
    default:
        return false;
    }
    return true;
}

/** The host passes the level on to everybody. */
void PongNetGameModeCoordinator::OnLevelConfig(datBitBuffer& buffer) {
    const PooledMessage<LevelConfigMessage> message;
    message->Read(buffer);
    message->Print();
    const int32_t level = message->m_level;
#if !TT_PLATFORM_XBOX360
    if (g_pLevelDataManager->GetLevel(static_cast<uint32_t>(level)) == nullptr) {
        return;
    }
#endif
    GetMatchSettings()->m_level = level;
    if (IsHost()) {
        const PooledMessage<LevelConfigMessage> copy;
        copy->m_level = level;
        SendToAllMembers(*copy);
    }
}

/** An invitation waits for three seconds while the local gamer has no number in the first session. */
void PongNetGameModeCoordinator::OnJoinSpectatorSession(datBitBuffer& buffer) {
    constexpr float kDelay = 3.0f;   // @ 0x825C2EA0
    Gamer* gamer = GetLocalGamer();
    JoinSpectatorSessionMessage* message = JoinSpectatorSessionMessage::Allocate();
    message->Read(buffer);
    if (GetGamerValue(gamer, kMatchIndex) == -1) {
        if (gamer->m_pInvitation != nullptr) {
            gamer->m_pInvitation->ReturnToPool();
            gamer->m_pInvitation = nullptr;
        }
        gamer->m_pInvitation = message;
        message->m_time = kDelay;
    } else {
        message->Use();
        message->ReturnToPool();
    }
}

/** Messages about gamers and matches. True if it is one of them. */
bool PongNetGameModeCoordinator::OnLobbyMessage(int32_t type, datBitBuffer& buffer) {
    if (type == GamerUpdateMessage::s_type.m_id) {
        UseMessage<GamerUpdateMessage>(buffer);
    } else if (type == LevelConfigMessage::s_type.m_id) {
        OnLevelConfig(buffer);
    } else if (type == StartLobbyCountdownMessage::s_type.m_id) {
        UseMessage<StartLobbyCountdownMessage>(buffer);
    } else if (type == CancelLobbyCountdownMessage::s_type.m_id) {
        UseMessage<CancelLobbyCountdownMessage>(buffer);
    } else if (type == NextMatchMessage::s_type.m_id) {
        const PooledMessage<NextMatchMessage> message;
        message->Read(buffer);
        message->Print();
        OnNextMatch(*message);
    } else if (type == NextMatchSpectatorMessage::s_type.m_id) {
        // Nothing happens here.
    } else if (type == TournamentCompleteMessage::s_type.m_id) {
        UseMessage<TournamentCompleteMessage>(buffer);
    } else if (type == ForfeitMatchMessage::s_type.m_id) {
        const PooledMessage<ForfeitMatchMessage> message;
        message->Read(buffer);
        message->Print();
        OnForfeit(*message, true);
    } else if (type == GamerReadyMessage::s_type.m_id) {
        const PooledMessage<GamerReadyMessage> message;
        message->Read(buffer);
        message->Print();
        message->Use();
    } else if (type == JoinSpectatorSessionMessage::s_type.m_id) {
        OnJoinSpectatorSession(buffer);
    } else if (type == LeaveSpectatorSessionMessage::s_type.m_id) {
        UseMessage<LeaveSpectatorSessionMessage>(buffer);
    } else {
        return false;
    }
    return true;
}

/** The only message that can be asked for here is the player cache. */
int PongNetGameModeCoordinator::OnRequestData(int connection, datBitBuffer& buffer) {
    const PooledMessage<RequestDataMessage> request;
    request->Read(buffer);
    if (request->m_messageType != PlayerCacheMessage::s_type.m_id || g_pLiveManager->IsLocalGamerWatching()) {
        return kNotHandled;
    }
    const PooledMessage<PlayerCacheMessage> message;
    message->m_cache.CopyFrom(g_pLiveManager->m_gamerCache);
    SendReliableMessage(connection, *message);
    return kHandled;
}

/** PongNetGameModeCoordinator::OnMessage @ 0x8239ECA8 | size: 0x964 */
int PongNetGameModeCoordinator::OnMessage(const rage::rlPeerDescriptor* /*from*/, int connection,
                                          datBitBuffer& buffer) {
    const int32_t type = buffer.GetMessageType();
    if (OnLobbyMessage(type, buffer) || OnTimeMessage(type, connection, buffer)) {
        return kHandled;
    }
    return type == RequestDataMessage::s_type.m_id ? OnRequestData(connection, buffer) : kNotHandled;
}

// ─────────────────────────────────────────────────────────────────────────────
// Session clock
// ─────────────────────────────────────────────────────────────────────────────

/** Messages about the session clock. Without a connection they are ignored. */
bool PongNetGameModeCoordinator::OnTimeMessage(int32_t type, int connection, datBitBuffer& buffer) {
    void (PongNetGameModeCoordinator::*handler)(int, datBitBuffer&);
    if (type == ForceSessionTimeSyncMessage::s_type.m_id) {
        handler = &PongNetGameModeCoordinator::OnForceSessionTimeSync;
    } else if (type == SessionTimeSyncRequestMessage::s_type.m_id) {
        handler = &PongNetGameModeCoordinator::OnSessionTimeSyncRequest;
    } else if (type == SessionTimeSyncMessage::s_type.m_id) {
        handler = &PongNetGameModeCoordinator::OnSessionTimeSync;
    } else {
        return false;
    }
    if (connection != kNoConnection) {
        (this->*handler)(connection, buffer);
    }
    return true;
}

void PongNetGameModeCoordinator::OnForceSessionTimeSync(int connection, datBitBuffer& buffer) {
    const PooledMessage<ForceSessionTimeSyncMessage> message;
    message->Read(buffer);
    message->Print();
    netClockTime time = message->m_senderTime;
    time.Add(OneWaySeconds(GetPing(connection), message->m_pingMs));
    PongNet::Get()->SyncMatchTimer(kSessionClock, true, time);
    g_pLiveManager->m_hasSessionTime = true;
}

void PongNetGameModeCoordinator::OnSessionTimeSyncRequest(int connection, datBitBuffer& buffer) {
    const PooledMessage<SessionTimeSyncRequestMessage> request;
    request->Read(buffer);
    const PooledMessage<SessionTimeSyncMessage> message;
    const uint16_t ping = GetPing(connection);
    const netClockTime now = GetClock(kSessionClock)->GetClockTime();
    message->m_requestTime = request->m_requestTime;
    message->m_senderTime = now;
    message->m_pingMs = ping;
    SendMessage(connection, *message, kSendImmediately);
}

/** Like LogicNetworkClient::OnMatchTimeSync. An answer that took long is not used. */
void PongNetGameModeCoordinator::OnSessionTimeSync(int connection, datBitBuffer& buffer) {
    constexpr float kMillisecond = 0.001f;   // @ 0x8202D168
    constexpr float kHalf = 0.5f;            // @ 0x8202D10C

    const PooledMessage<SessionTimeSyncMessage> message;
    message->Read(buffer);
    message->Print();

    const netClockTime now = GetMainClock()->GetClockTime();
    netClockTime passed{now.m_seconds - message->m_requestTime.m_seconds, 0.0f};
    passed.Add(now.m_fraction - message->m_requestTime.m_fraction);
    const float roundTrip = passed.ToSeconds();

    TimeDifferenceHistory& roundTrips = g_pLiveManager->m_roundTrips;
    const bool hasTime = g_pLiveManager->m_hasSessionTime;
    roundTrips.AddSample(roundTrip);

    const float pings = static_cast<float>(static_cast<uint32_t>(GetPing(connection)) +
                                           message->m_pingMs) * kMillisecond;
    if (hasTime) {
        const float longest = (roundTrips.GetWeightedAverage() + pings) * kHalf +
                              GetMainClock()->m_pFrameTime->m_frameTime;
        if (roundTrip > longest) {
            return;
        }
    }
    netClockTime time = message->m_senderTime;
    time.Add(pings * kHalf);
    PongNet::Get()->SyncMatchTimer(kSessionClock, !hasTime, time);
    g_pLiveManager->m_hasSessionTime = true;
}

/** PongNetGameModeCoordinator::RequestSessionTimeSync @ 0x8239F610 | size: 0x104 */
void PongNetGameModeCoordinator::RequestSessionTimeSync() {
    Gamer* host = g_pLiveManager->GetHost(g_pLiveManager->IsLocalGamerWatching() ? kSpectatorSession : kMatchSession);
    if (host == nullptr || FindGamerConnection(host) == kNoConnection) {
        return;
    }
    const PooledMessage<SessionTimeSyncRequestMessage> message;
    const float now = GetMainClock()->GetTime();
    message->m_requestTime.m_seconds = static_cast<int32_t>(now);
    message->m_requestTime.m_fraction = now - static_cast<float>(message->m_requestTime.m_seconds);
    const int connection = FindGamerConnection(host);
    if (connection != kNoConnection) {
        SendMessage(connection, *message, kSendImmediately);
    }
    GetClock(kSessionClock)->m_timeSinceSync = 0.0f;
}
