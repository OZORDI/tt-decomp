/**
 * pong_net_connections.cpp — connections to the other machines
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_connections.hpp"

#include <cstring>

#include "game/network/msg_xact.hpp"
#include "game/network/pong_net_game_access.hpp"

extern "C" void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

using rage::netBitBuffer;

void* snSession_RetrieveConfig(void* tree, void* key);   // @ 0x823DC2B0, finds a connection by address
bool SinglesNetworkClient_4128_g(void* connections, int connection, netBitBuffer* buffer, int flags,
                                 uint16_t* sequence);    // @ 0x82414128, queues a message

namespace pongnet {

namespace {

// In the session manager
constexpr int kConnections = 0x40;

// In the connection manager
constexpr int kInitialPolicies = 0x1B8;
constexpr int kEntries = 0x1EC;
constexpr int kEntryCount = 0x1F0;       // 16 bits
constexpr int kFirstUsedEntry = 0x214;
constexpr int kByAddress = 0x27C;

// In an entry
constexpr int kEntrySize = 0xF8;
constexpr int kNextUsedEntry = 0x04;
constexpr int kQueue = 0x28;             // the part that sends and receives
constexpr int kNumber = 0x54;
constexpr int kStatistics = 0x60;
constexpr int kState = 0xE8;             // 0 while the entry is not used

/** Entry of an open connection, null if there is no such connection. */
void* GetEntry(void* connections, int connection) {
    if (connection < 0 || connection >= Field<uint16_t>(connections, kEntryCount)) {
        return nullptr;
    }
    auto* entries = static_cast<uint8_t*>(Pointer(connections, kEntries));
    if (entries + connection * kEntrySize == nullptr) {
        return nullptr;
    }
    uint8_t* entry = entries + connection * kEntrySize;
    return Field<int32_t>(entry, kState) != 0 ? entry : nullptr;
}

/** SetQueuePolicies @ 0x824170A0 | size: 0xB4 — also restarts the timers and the statistics */
void SetQueuePolicies(void* queue, const snConnectionPolicies::Values& policies) {
    Field<snConnectionPolicies::Values>(queue, 0x38) = policies;

    const uint32_t now = xact::GetTickCountMs();
    Field<uint32_t>(queue, 0x5C) = now + static_cast<uint32_t>(policies.m_keepAliveInterval);
    Field<uint32_t>(queue, 0x60) = now + static_cast<uint32_t>(policies.m_qosInterval);
    std::memset(&Field<uint8_t>(queue, 0x68), 0, 0x4C);
    std::memset(&Field<uint8_t>(queue, 0xB8), 0, 8);
    Field<uint8_t>(queue, 0xCE) &= 0xBF;
}

} // namespace

void* GetConnections() {
    void* manager = GetSessionManager();
    return manager != nullptr ? &Field<uint8_t>(manager, kConnections) : nullptr;
}

/** FindGamerConnection @ 0x823B4928 | size: 0x74 */
int FindGamerConnection(void* gamer) {
    constexpr int kGamerAddress = 0x28;
    void* entry = snSession_RetrieveConfig(&Field<uint8_t>(GetConnections(), kByAddress),
                                           &Field<uint8_t>(gamer, kGamerAddress));
    return entry != nullptr ? Field<int32_t>(entry, kNumber) : kNoConnection;
}

/** GetConnectionStatistics @ 0x824137D0 | size: 0x70 */
void* GetConnectionStatistics(void* connections, int connection) {
    void* entry = GetEntry(connections, connection);
    return entry != nullptr ? &Field<uint8_t>(entry, kStatistics) : nullptr;
}

/** IsConnectionOpen @ 0x82413D88 | size: 0x74 */
bool IsConnectionOpen(void* connections, int connection) {
    constexpr int32_t kOpen = 2;
    void* entry = GetEntry(connections, connection);
    return entry != nullptr && Field<int32_t>(entry, kState) == kOpen;
}

/** SetConnectionPolicies @ 0x82413758 | size: 0x78 */
void SetConnectionPolicies(void* connections, int connection,
                           const snConnectionPolicies::Values& policies) {
    if (void* entry = GetEntry(connections, connection)) {
        SetQueuePolicies(&Field<uint8_t>(entry, kQueue), policies);
    }
}

/**
 * SetInitialPolicies @ 0x82391C30 | size: 0xEC
 *
 * A method of PongNet in the original, which takes the settings from there. The
 * original also registers its iterator with the list so that connections can be
 * removed meanwhile; nothing removes one here.
 */
void SetInitialPolicies(const snConnectionPolicies::Values& policies) {
    void* connections = GetConnections();
    Field<snConnectionPolicies::Values>(connections, kInitialPolicies) = policies;
    for (void* entry = Pointer(connections, kFirstUsedEntry); entry != nullptr;
         entry = Pointer(entry, kNextUsedEntry)) {
        SetQueuePolicies(&Field<uint8_t>(entry, kQueue), policies);
    }
}

/**
 * WriteMessage @ 0x823A9720 | size: 0xA8 — for LeaveSpectatorSessionMessage
 *
 * The other copies:
 *   0x823A8E48  JoinSpectatorSessionMessage     0x823A9870  LevelConfigMessage
 *   0x823A8EF0  SpectatorQuitMessage            0x823A9918  GamerReadyMessage
 *   0x823A9678  ForfeitMatchMessage             0x823A99C0  RemoveSpectatorMessage
 *   0x823A97C8  GamerUpdateMessage              0x823A9A68  MatchScoreMessage
 */
void WriteMessage(netBitBuffer& buffer, PongNetMessage& message) {
    buffer.InitForMessage();
    buffer.SetHeaderValue14(static_cast<uint16_t>(message.GetTypeId()));
    message.Write(buffer);
}

bool QueueMessage(int connection, netBitBuffer& buffer, int flags, uint16_t* sequence) {
    void* connections = GetConnections();
    return connections != nullptr &&
           SinglesNetworkClient_4128_g(connections, connection, &buffer, flags, sequence);
}

/*
 * The copies in the original:
 *   0x8239B6F0  0x8239B800  0x8239B910  0x8239BA20  0x8239BB30  0x8239BC40   LogicNetworkClient
 * SinglesNetworkClient:
 *   0x82397130  HitDataMessage
 *   0x82397248  ServeReadyMessage
 *   0x82397410  ServeAbortMessage
 *   0x823975E0  PlayerUpdateMessage
 *   0x823977B8  PlayerMovementMessage
 *   0x82397988  PlayerStopMessage
 *   0x82397B58  ServeStartedMessage
 *   0x82397D28  SwingStartedMessage
 *   0x82397EF0  JunkSwingStartedMessage
 *   0x823980B8  SignalReadyToServeMessage
 *   0x82398280  DataRequestMessage
 *   0x82398390  RemoteServeReadyMessage
 *   0x823984A0  SkipReplayMessage
 *   0x823986D0  PointDeclaredMessage
 *   0x823987E0  InternalMessageRelay
 *   0x823989B8  UserRequestReplayMessage
 *   0x82398B88  BallHitMessage
 *   0x82398C98  ReplayEmoteMessage
 *   0x82398E68  DataSendMessage
 *   0x82398F78  DisconnectingSinglesClientMessage
 *   0x82399088  ServeUnlockMessage
 *   0x82399250  DataRequestFailedMessage
 *   0x82399360  LoadingStateResponseMessage
 *   0x82399558  AcceptSpectatorMessage
 *   0x82399668  DenySpectatorMessage
 *   0x82399778  MatchDataSyncResponseMessage
 *   0x82399888  LoadingStateRequestMessage
 *   0x82399A88  SpectatorBallHitMessage
 *   0x82399B98  ScoreMessage
 *   0x82399CA8  LoadDataQueryResponse
 *   0x82399DB8  DropSpectatorConnection
 *   0x82399EC8  ServeFaultMessage
 *   0x82399FD8  ServeLetMessage
 *   0x8239A0E8  ExitPostGameMessage
 *   0x8239A1F8  PostPointExitMessage
 *   0x8239A310  TwoMinuteWarningMessage
 *   0x8239A428  EnteringReplayMessage
 *   0x8239A540  MatchStatsMessage
 * SpectatorNetworkClient:
 *   0x823CE680  MatchDataSyncMessage
 * PongNetGameModeCoordinator, never reliable:
 *   0x823A7590  SessionTimeSyncMessage
 *   0x823A7788  ForceSessionTimeSyncMessage
 *   0x823A7898  SessionTimeSyncRequestMessage
 */
bool SendMessage(int connection, PongNetMessage& message, int flags, uint16_t* sequence) {
    (void)message.GetTypeName();   // for a debug print that is not in the retail game

    netBitBuffer buffer;
    WriteMessage(buffer, message);
    const bool isQueued = QueueMessage(connection, buffer, flags, sequence);
    buffer.Clear();
    return isQueued;
}

/**
 * SendReliableMessage @ 0x823A76A0 | size: 0xE8 — for PlayerCacheMessage
 *
 * The other copies:
 *   0x823A81A8  RoundRobinDataMessage           0x823A9590  SpectatorConnectRequest
 *   0x823A8300  MatchDataMessage                0x823CA1B8  RequestDataMessage
 *   0x823A94A8  NextMatchMessage
 */
bool SendReliableMessage(int connection, PongNetMessage& message) {
    if (connection == kNoConnection) {
        return false;
    }
    SendMessage(connection, message, kSendReliable);
    return true;
}

} // namespace pongnet
