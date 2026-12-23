/**
 * pong_net_coordinator.cpp — PongNetGameModeCoordinator
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/net_io_bit_buffer.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_clock.hpp"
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
#include "rage/network/rl_gamer.hpp"

extern "C" {
void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

// Type descriptors for rlEvent_Init
extern const uint8_t lbl_825DEE1C[];          // @ 0x825DEE1C — LogicNetworkClient
extern const uint8_t lbl_825E0A04[];          // @ 0x825E0A04 — SinglesNetworkClient
}

// @ 0x82430978 — __RTDynamicCast, see net_io_dynamic_cast.cpp
void* rlEvent_Init(void* object, int sourceOffset, void* sourceType, void* targetType,
                   int isReference);
void pongLiveManager_StartSession(void* coordinator);   // @ 0x8239FEB0

using rage::netBitBuffer;

namespace pongnet {

namespace {

// ── In the session manager ──────────────────────────────────────────────────
constexpr int kOwnIndex = 0x1DBBC;            // of this machine in the first session
constexpr int kOwnSpectatorIndex = 0x1DC50;   // and in the second one
constexpr int kPlayerCache = 0x1DCE0;
constexpr int kOpponentIndex = 0x1F4B4;       // in the first session, -1 without one
constexpr int kSessionRoundTrips = 0x1F520;   // TimeDifferenceHistory
constexpr int kHasSessionTime = 0x1F5E5;

// ── In a gamer ──────────────────────────────────────────────────────────────
constexpr int kIsMember = 0x1C1;              // 3 bytes for each session, the second one is the next value
constexpr int kHasQuit = 0x1C2;
constexpr int kSessionFlagStride = 3;
constexpr int kPendingInvitation = 0x1CC;     // a JoinSpectatorSessionMessage

constexpr int kMatchSession = 0;
constexpr int kSpectatorSession = 1;
constexpr float kHalfMillisecond = 0.0005f;   // @ 0x8202D064

// ── Events ──────────────────────────────────────────────────────────────────
constexpr int kForfeitMatch = 0x860;
constexpr int kStopWatching = 0x861;
constexpr int kLeaveSpectatorSession = 0x3833;
constexpr int kUnk3838 = 0x3838;
constexpr int kGameModeStarted = 0x813;
constexpr int kLeaveSpectatorMode = 0x382F;   // a conclusion from the use

bool& HasQuit(void* gamer, int session) {
    return Field<bool>(gamer, kHasQuit + session * kSessionFlagStride);
}

/** Receives a message whose Use does all the work. */
template <class Message>
void UseMessage(netBitBuffer& buffer) {
    const PooledMessage<Message> message;
    message->Read(buffer);
    message->Use();
}

/** Half of the time to the other machine and back, as both have measured it. In seconds. */
float OneWaySeconds(uint16_t ping, uint16_t otherPing) {
    return static_cast<float>(static_cast<uint32_t>(ping) + otherPing) * kHalfMillisecond;
}

/** Player of the first session whose connection is open. The own machine needs none. */
bool IsPresent(void* gamer, int index) {
    return gamer != nullptr && Field<bool>(gamer, kIsMember) &&
           (IsGamerConnected(gamer) || Field<int32_t>(GetSessionManager(), kOwnIndex) == index);
}

} // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Life
// ─────────────────────────────────────────────────────────────────────────────

/** PongNetGameModeCoordinator::PongNetGameModeCoordinator @ 0x8239E328 | size: 0x100 */
PongNetGameModeCoordinator::PongNetGameModeCoordinator() : m_pRequester(new SessionMessageRequester) {
    m_pRequester->Start(nullptr);
}

/**
 * PongNetGameModeCoordinator::~PongNetGameModeCoordinator @ 0x8239E478 | size: 0x78
 * As in the original, the requester is not deleted.
 */
PongNetGameModeCoordinator::~PongNetGameModeCoordinator() {
    if (m_isActive) {
        m_state = NetworkClient::kNone;
        m_isActive = false;
    }
    for (SessionEntry& session : m_sessions) {
        session.m_state = SessionEntry::kNone;
    }
    m_hasWrittenStats = false;
}

/** PongNetGameModeCoordinator::SetState @ 0x8239E4F0 | size: 0xA0. Listens to the session of this state. */
bool PongNetGameModeCoordinator::SetState(int state) {
    m_sessionEvents.Bind<PongNetGameModeCoordinator, &PongNetGameModeCoordinator::OnSessionEvent>(this);

    const int index = state == kState3 ? kSpectatorSession : kMatchSession;
    m_sessions[index].m_state = SessionEntry::kStateSet;
    m_sessions[index].m_isListening = true;
    GetSession(index)->GetNotifier().Add(&m_sessionEvents);

    if (!m_isActive) {
        m_isActive = true;
        m_state = state;
    }
    return m_isActive;
}

/** PongNetGameModeCoordinator::TakeOver @ 0x8239E590 | size: 0x114 */
bool PongNetGameModeCoordinator::TakeOver(PongNetGameModeCoordinator& other) {
    const bool isActive = SetState(other.m_state);
    for (int i = 0; i < kSessionCount; ++i) {
        m_sessions[i] = other.m_sessions[i];
    }
    if (IsLocalGamerWatching()) {
        nop_8240E6D0("Requesting current copy of GameModeData");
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
    nop_8240E6D0("PongNetGameModeCoordinator::Reset()");
    if (m_isActive) {
        m_state = NetworkClient::kNone;
        m_isActive = false;
    }
    for (int i = 0; i < kSessionCount; ++i) {
        if (m_sessions[i].m_isListening) {
            GetSession(i)->GetNotifier().Remove(&m_sessionEvents);
            m_sessionEvents.m_pNotifier = nullptr;
        }
        m_sessions[i] = {};
    }
    m_pRequester->Reset();
    m_hasWrittenStats = false;
}

/** PongNetGameModeCoordinator::StartSession @ 0x8239FEB0, see pongLiveManager.cpp */
void PongNetGameModeCoordinator::StartSession() {
    pongLiveManager_StartSession(this);
}

// ─────────────────────────────────────────────────────────────────────────────
// Players
// ─────────────────────────────────────────────────────────────────────────────

/** PongNetGameModeCoordinator::AreAllPlayersReady @ 0x8239E6B0 | size: 0x11C */
bool PongNetGameModeCoordinator::AreAllPlayersReady() const {
    constexpr int kFirst = 1, kLast = 5;   // of kGamerUnk41
    const int count = GetPlayerCount();
    for (int i = 0; i < count; ++i) {
        void* gamer = GetSessionGamer(kMatchSession, i);
        if (!IsPresent(gamer, i) || GetGamerUnk41(gamer) < kFirst || GetGamerUnk41(gamer) > kLast) {
            return false;
        }
    }
    return true;
}

/** PongNetGameModeCoordinator::AreAllPlayersAt @ 0x8239E7D0 | size: 0x110 */
bool PongNetGameModeCoordinator::AreAllPlayersAt(int unk41) const {
    const int count = GetPlayerCount();
    for (int i = 0; i < count; ++i) {
        void* gamer = GetSessionGamer(kMatchSession, i);
        if (!IsPresent(gamer, i) || GetGamerUnk41(gamer) < unk41) {
            return false;
        }
    }
    return true;
}

/** PongNetGameModeCoordinator::HasPlayerLeft @ 0x8239FD78 | size: 0x84 */
bool PongNetGameModeCoordinator::HasPlayerLeft(int index) const {
    void* gamer = GetSessionGamer(kMatchSession, index);
    return !IsPresent(gamer, index) || HasQuit(gamer, kMatchSession);
}

/** PongNetGameModeCoordinator::SendGamerUpdate @ 0x8239F718 | size: 0x104 */
bool PongNetGameModeCoordinator::SendGamerUpdate(const netGamerId& gamer) {
    const auto find = [](const netGamerId& id) {
        void* found = FindSessionGamer(kMatchSession, id);
        return found != nullptr ? found : FindSessionGamer(kSpectatorSession, id);
    };
    if (find(gamer) == nullptr) {
        return false;
    }
    const PooledMessage<GamerUpdateMessage> message;
    message->m_gamer = gamer;
    message->m_data = {};
    if (void* sender = find(message->m_gamer)) {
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
    void* gamer = GetSessionGamer(kMatchSession, message.m_matchIndex);
    if (gamer == nullptr || HasQuit(gamer, kMatchSession)) {
        return;
    }
    SetPlaying(gamer, false);
    HasQuit(gamer, kMatchSession) = true;
    if (IsGamerInSession(GetSession(kSpectatorSession), GamerId(gamer))) {
        HasQuit(gamer, kSpectatorSession) = true;
    }
    const int32_t spectatorIndex = GetGamerValue(gamer, kSpectatorIndex);
    nop_8240E6D0("Got forfeit: Tagging player %s (%d,%d) as a quitter", GamerName(gamer),
                 GetGamerValue(gamer, kMatchIndex), spectatorIndex);
}

/** PongNetGameModeCoordinator::OnSpectatorForfeit @ 0x8239FC30 | size: 0x6C */
void PongNetGameModeCoordinator::OnSpectatorForfeit(void* gamer) {
    if (gamer == nullptr || HasQuit(gamer, kSpectatorSession)) {
        return;
    }
    HasQuit(gamer, kSpectatorSession) = true;
    nop_8240E6D0("Got forfeit: Tagging player %s %d as a quitter for spectator session",
                 GamerName(gamer), GetGamerValue(gamer, kSpectatorIndex));
}

/** PongNetGameModeCoordinator::QuitSpectating @ 0x8239FCA0 | size: 0xD4 */
void PongNetGameModeCoordinator::QuitSpectating() {
    void* gamer = GetLocalGamer();
    nop_8240E6D0("Spectator Quitting: Tagging player %s %d as a quitter", GamerName(gamer),
                 GetGamerValue(gamer, kSpectatorIndex));
    HasQuit(gamer, kSpectatorSession) = true;

    const PooledMessage<SpectatorQuitMessage> message;
    message->m_unk08 = GetGamerValue(gamer, kSpectatorIndex);
    SendToSpectatorMembers(*message);
}

/** PongNetGameModeCoordinator::OnGamerLeft @ 0x8239FFC0 | size: 0x15C */
void PongNetGameModeCoordinator::OnGamerLeft(void* session, void* gamer) {
    constexpr int kInMatch = 5, kMatchOver = 8;   // of kGamerUnk41; the names follow from the use
    if (session == nullptr || gamer == nullptr) {
        return;
    }
    const int index = GetSession(kMatchSession) == session ? kMatchSession : kSpectatorSession;
    if (!IsSessionGamer(gamer) || GetGamerUnk41(gamer) < kInMatch || GetGamerUnk41(gamer) >= kMatchOver ||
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
void PongNetGameModeCoordinator::OnSessionEvent(rage::snSession* session, rage::snNotifyCode code,
                                                rage::snNotifyBase* /*notification*/) {
    const int index = GetSession(kMatchSession) == session ? kMatchSession : kSpectatorSession;
    int32_t& state = m_sessions[index].m_state;
    switch (code) {
    case rage::kSnJoined:
        state = SessionEntry::kNotified6;
        break;
    case rage::kSnLeft:
        state = SessionEntry::kNone;
        break;
    case rage::kSnCreateFailed:
    case rage::kSnJoinFailed:
        state = SessionEntry::kNotified1Or7;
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
    constexpr int kLevel = 0x28;   // in the match settings
    const int32_t level = Field<int32_t>(GetMatchSettings(), kLevel);
    const PooledMessage<LevelConfigMessage> message;
    message->m_level = level;
    if (gamerIndex == kAllGamers) {
        SendToAllMembers(*message);
    } else if (void* gamer = GetSessionGamer(session, gamerIndex)) {
        SendReliableMessage(FindGamerConnection(gamer), *message);
    }
}

/** PongNetGameModeCoordinator::StartNextMatch @ 0x8239F8F0 | size: 0x1B4 */
void PongNetGameModeCoordinator::StartNextMatch(bool isHost) {
    void* opponent = GetSessionGamer(kMatchSession, Field<int32_t>(GetSessionManager(), kOpponentIndex));
    PongNet* net = PongNet::Get();
    LogicNetworkClient* client;
    if (GetGamerRole(GetLocalGamer()) == kRoleSpectator) {
        void* gamer = GetLocalGamer();
        const int32_t variation = GetGamerVariation(gamer);
        const int32_t character = GetGamerCharacter(gamer);
        void* settings = GetMatchSettings();
        Field<int32_t>(settings, 0x4C) = character;
        Field<int32_t>(settings, 0x64) = character;
        Field<int32_t>(settings, 0x50) = variation;
        Field<int32_t>(settings, 0x68) = variation;
        SetGamerRole(gamer, kRolePlayer);
        PostEvent(kLeaveSpectatorMode, kEvent40 | kEventPlayer0);
        PostEvent(kGameModeStarted, kEvent40, 0);
        client = net->SetClient(PongNet::kSingles);
    } else if (net->m_clientIndex == PongNet::kNoClient) {
        client = net->SetClient(PongNet::kSingles);
    } else {
        client = net->GetClient();
    }

    auto* singles = static_cast<SinglesNetworkClient*>(rlEvent_Init(
        client, 0, const_cast<uint8_t*>(lbl_825DEE1C), const_cast<uint8_t*>(lbl_825E0A04), 0));
    if (!singles->HasGameLogic()) {
        net->AttachGameLogic();
    }
    singles->Connect(FindGamerConnection(opponent), isHost);
}

/** PongNetGameModeCoordinator::OnNextMatch @ 0x8239FAA8 | size: 0x94 */
void PongNetGameModeCoordinator::OnNextMatch(NextMatchMessage& message) {
    Field<int32_t>(GetSessionManager(), kOpponentIndex) = message.m_opponentIndex;
    SetTournamentMatch(GetLocalGamer(), message.m_match);
    StartNextMatch(!message.m_isSenderHost);
}

// ─────────────────────────────────────────────────────────────────────────────
// Events and messages
// ─────────────────────────────────────────────────────────────────────────────

/** PongNetGameModeCoordinator::OnEvent @ 0x8239E9E8 | size: 0x2BC */
bool PongNetGameModeCoordinator::OnEvent(const pongGameEvent& event) {
    switch (event.m_id) {
    case kForfeitMatch: {
        if (!static_cast<const rage::rlGamer*>(GetLocalGamer())->IsOnline() || IsLocalGamerWatching()) {
            break;
        }
        void* manager = GetSessionManager();
        const PooledMessage<ForfeitMatchMessage> message;
        message->m_matchIndex = Field<int32_t>(manager, kOwnIndex);
        message->m_spectatorIndex =
            IsLocalGamerInSpectatorSession() ? Field<int32_t>(manager, kOwnSpectatorIndex) : -1;
        message->m_time = GetFrameTime();
        SendToAllMembers(*message);
        OnForfeit(*message, true);
        break;
    }
    case kStopWatching:
        if (static_cast<const rage::rlGamer*>(GetLocalGamer())->IsOnline() && IsLocalGamerWatching()) {
            QuitSpectating();
        }
        break;
    case kLeaveSpectatorSession: {
        const PooledMessage<LeaveSpectatorSessionMessage> message;
        message->m_time = GetFrameTime();
        SendToAllMembers(*message);
        break;
    }
    case kUnk3838:
        m_sessions[kSpectatorSession].m_state = SessionEntry::kStateSet;
        break;
    default:
        return false;
    }
    return true;
}

/** The host passes the level on to everybody. */
void PongNetGameModeCoordinator::OnLevelConfig(netBitBuffer& buffer) {
    constexpr int kLevel = 0x28;   // in the match settings
    const PooledMessage<LevelConfigMessage> message;
    message->Read(buffer);
    message->Print();
    const int32_t level = message->m_level;
    Field<int32_t>(GetMatchSettings(), kLevel) = level;
    if (IsHost()) {
        const PooledMessage<LevelConfigMessage> copy;
        copy->m_level = level;
        SendToAllMembers(*copy);
    }
}

/** An invitation waits for three seconds while the local gamer has no number in the first session. */
void PongNetGameModeCoordinator::OnJoinSpectatorSession(netBitBuffer& buffer) {
    constexpr float kDelay = 3.0f;   // @ 0x825C2EA0
    void* gamer = GetLocalGamer();
    JoinSpectatorSessionMessage* message = JoinSpectatorSessionMessage::Allocate();
    message->Read(buffer);
    if (GetGamerValue(gamer, kMatchIndex) == -1) {
        auto& pending = Field<uint32_t>(gamer, kPendingInvitation);
        if (pending != 0) {
            static_cast<PongNetMessage*>(FromGuest(pending))->ReturnToPool();
            pending = 0;
        }
        pending = ToGuest(message);
        message->m_time = kDelay;
    } else {
        message->Use();
        message->ReturnToPool();
    }
}

/** Messages about gamers and matches. True if it is one of them. */
bool PongNetGameModeCoordinator::OnLobbyMessage(int32_t type, netBitBuffer& buffer) {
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
int PongNetGameModeCoordinator::OnRequestData(int connection, netBitBuffer& buffer) {
    const PooledMessage<RequestDataMessage> request;
    request->Read(buffer);
    if (request->m_messageType != PlayerCacheMessage::s_type.m_id || IsLocalGamerWatching()) {
        return kNotHandled;
    }
    const PooledMessage<PlayerCacheMessage> message;
    message->m_cache.CopyFrom(Field<netPlayerCache>(GetSessionManager(), kPlayerCache));
    SendReliableMessage(connection, *message);
    return kHandled;
}

/** PongNetGameModeCoordinator::OnMessage @ 0x8239ECA8 | size: 0x964 */
int PongNetGameModeCoordinator::OnMessage(const rage::rlPeerAddress* /*from*/, int connection, netBitBuffer& buffer) {
    const int32_t type = buffer.GetHeaderValue14();
    if (OnLobbyMessage(type, buffer) || OnTimeMessage(type, connection, buffer)) {
        return kHandled;
    }
    return type == RequestDataMessage::s_type.m_id ? OnRequestData(connection, buffer) : kNotHandled;
}

// ─────────────────────────────────────────────────────────────────────────────
// Session clock
// ─────────────────────────────────────────────────────────────────────────────

/** Messages about the session clock. Without a connection they are ignored. */
bool PongNetGameModeCoordinator::OnTimeMessage(int32_t type, int connection, netBitBuffer& buffer) {
    void (PongNetGameModeCoordinator::*handler)(int, netBitBuffer&);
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

void PongNetGameModeCoordinator::OnForceSessionTimeSync(int connection, netBitBuffer& buffer) {
    const PooledMessage<ForceSessionTimeSyncMessage> message;
    message->Read(buffer);
    message->Print();
    netClockTime time = message->m_senderTime;
    time.Add(OneWaySeconds(LogicNetworkClient::GetPing(connection), message->m_pingMs));
    SyncMatchTimer(time, true, kSessionClock);
    Field<bool>(GetSessionManager(), kHasSessionTime) = true;
}

void PongNetGameModeCoordinator::OnSessionTimeSyncRequest(int connection, netBitBuffer& buffer) {
    const PooledMessage<SessionTimeSyncRequestMessage> request;
    request->Read(buffer);
    const PooledMessage<SessionTimeSyncMessage> message;
    const uint16_t ping = LogicNetworkClient::GetPing(connection);
    const netClockTime now = GetClock(kSessionClock)->GetClockTime();
    message->m_requestTime = request->m_requestTime;
    message->m_senderTime = now;
    message->m_pingMs = ping;
    SendMessage(connection, *message, kSendNow);
}

/** Like LogicNetworkClient::OnMatchTimeSync. An answer that took long is not used. */
void PongNetGameModeCoordinator::OnSessionTimeSync(int connection, netBitBuffer& buffer) {
    constexpr float kMillisecond = 0.001f;   // @ 0x8202D168
    constexpr float kHalf = 0.5f;            // @ 0x8202D10C

    const PooledMessage<SessionTimeSyncMessage> message;
    message->Read(buffer);
    message->Print();

    const netClockTime now = GetMainClock()->GetClockTime();
    netClockTime passed{now.m_seconds - message->m_requestTime.m_seconds, 0.0f};
    passed.Add(now.m_fraction - message->m_requestTime.m_fraction);
    const float roundTrip = passed.ToSeconds();

    void* manager = GetSessionManager();
    auto& roundTrips = Field<TimeDifferenceHistory>(manager, kSessionRoundTrips);
    const bool hasTime = Field<bool>(manager, kHasSessionTime);
    roundTrips.AddSample(roundTrip);

    const float pings = static_cast<float>(static_cast<uint32_t>(LogicNetworkClient::GetPing(connection)) +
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
    SyncMatchTimer(time, !hasTime, kSessionClock);
    Field<bool>(GetSessionManager(), kHasSessionTime) = true;
}

/** PongNetGameModeCoordinator::RequestSessionTimeSync @ 0x8239F610 | size: 0x104 */
void PongNetGameModeCoordinator::RequestSessionTimeSync() {
    void* host = GetSessionHost(IsLocalGamerWatching() ? kSpectatorSession : kMatchSession);
    if (host == nullptr || FindGamerConnection(host) == kNoConnection) {
        return;
    }
    const PooledMessage<SessionTimeSyncRequestMessage> message;
    const float now = GetMainClock()->GetTime();
    message->m_requestTime.m_seconds = static_cast<int32_t>(now);
    message->m_requestTime.m_fraction = now - static_cast<float>(message->m_requestTime.m_seconds);
    const int connection = FindGamerConnection(host);
    if (connection != kNoConnection) {
        SendMessage(connection, *message, kSendNow);
    }
    GetClock(kSessionClock)->m_unk50 = 0.0f;
}

} // namespace pongnet
