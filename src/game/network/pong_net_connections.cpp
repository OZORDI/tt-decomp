/**
 * pong_net_connections.cpp — connections to the other machines
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_connections.hpp"

#include "game/network/pong_live_manager.hpp"
#include "game/network/msg_xact.hpp"
#include "game/network/pong_net_game_access.hpp"

extern "C" void rage_DebugLog(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

using rage::netBitBuffer;

namespace pongnet {

rage::snConnectionManager* GetConnections() {
    return g_pLiveManager != nullptr ? &g_pLiveManager->m_sessionManager.GetConnections() : nullptr;
}

/** FindGamerConnection @ 0x823B4928 | size: 0x74 */
int FindGamerConnection(Gamer* gamer) {
    const rage::snConnection* connection =
        GetConnections()->Find(gamer->GetAddress());
    return connection != nullptr ? connection->GetId() : kNoConnection;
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
    rage::snConnectionManager* connections = GetConnections();
    return connections != nullptr &&
           connections->Send(connection, buffer, static_cast<uint32_t>(flags), sequence);
}

/*
 * The copies in the original:
 * LogicNetworkClient:
 *   0x8239B6F0  StateSyncRequestMessage
 *   0x8239B800  StateSyncMessage
 *   0x8239B910  ForceMatchTimeSyncMessage
 *   0x8239BA20  MatchTimeSyncRequestMessageEx
 *   0x8239BB30  MatchTimeSyncRequestMessage
 *   0x8239BC40  MatchTimeSyncMessage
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
