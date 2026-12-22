/**
 * pong_net_message_holders.cpp — list of the network message pools
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_message_pool.hpp"
#include "game/network/pong_net_messages_match.hpp"
#include "game/network/pong_net_messages_rally.hpp"
#include "game/network/pong_net_messages_session.hpp"
#include "game/network/pong_net_messages_timing.hpp"

pongNetMessageHolderBase* pongNetMessageHolderBase::s_first = nullptr;

/**
 * Holders are static objects. Each static constructor (0x34 bytes, one per
 * message class) links its holder at the front of the list.
 */
pongNetMessageHolderBase::pongNetMessageHolderBase() : m_next(s_first) {
    s_first = this;
    ++g_netMessageHolderCount;
}

/**
 * pongNetMessageHolderBase::~pongNetMessageHolderBase @ 0x823B5890 | size: 0x58
 *
 * The holder is not removed from the list; the original relies on holders
 * being destroyed only when the program ends.
 */
pongNetMessageHolderBase::~pongNetMessageHolderBase() {
    --g_netMessageHolderCount;
}

/** Part of 0x82390C28 — not a separate function in the original. */
void pongNetMessageHolderBase::CreateAllPools() {
    for (pongNetMessageHolderBase* holder = s_first; holder != nullptr; holder = holder->m_next) {
        holder->CreatePool();
    }
}

/** Part of 0x82390EE0 — not a separate function in the original. */
void pongNetMessageHolderBase::DestroyAllPools() {
    for (pongNetMessageHolderBase* holder = s_first; holder != nullptr; holder = holder->m_next) {
        holder->DestroyPool();
    }
}

// ── message classes ─────────────────────────────────────────────────────────

/**
 * Instances of the holders, one per message class. The original addresses are
 * those of the holder, CreatePool, DestroyPool and Allocate; "inlined" means
 * that every caller has its own copy of Allocate. The type record of a class is
 * the 12 bytes in front of its holder.
 *
 * SwingStartedMessage (20 messages, holder @ 0x825D123C, CreatePool @ 0x823C1160,
 * DestroyPool @ 0x823C1230) is missing because the class is not decompiled yet.
 */
// 0x825D0FFC, 0x823BFBA8, 0x823BFC00, inlined
template class PooledNetMessage<HitDataMessage, PongNetMessage, 50>;
// 0x825D1014, 0x823BFC68, 0x823C0868, 0x823B6098
template class PooledNetMessage<HitMessage, PlayerTimedMessage, 10>;
// 0x825D102C, 0x823BFCC0, 0x823C07A8, 0x823B6458
template class PooledNetMessage<BallHitMessage, PlayerTimedMessage, 10>;
// 0x825D1044, 0x823BFD18, 0x823BFD70, 0x823B6858
template class PooledNetMessage<SpectatorBallHitMessage, PlayerTimedMessage, 40>;
// 0x825D105C, 0x823BFDD8, 0x823C24B8, 0x823B6C00
template class PooledNetMessage<ServeUnlockMessage, PlayerTimedMessage, 4>;
// 0x825D1074, 0x823BFEE0, 0x823BFF38, 0x823B6DA0
template class PooledNetMessage<RemoteServeReadyMessage, PlayerTimedMessage, 4>;
// 0x825D108C, 0x823BFFA0, 0x823BFFF8, 0x823B6FF8
template class PooledNetMessage<MatchTimeSyncMessage, PongNetMessage, 10>;
// 0x825D10A4, 0x823C0060, 0x823C0638, 0x823B7230
template class PooledNetMessage<MatchTimeSyncRequestMessage, PongNetMessage, 10>;
// 0x825D10BC, 0x823C0160, 0x823C0260, 0x823B7358
template class PooledNetMessage<MatchTimeSyncRequestMessageEx, PongNetMessage, 10>;
// 0x825D10D4, 0x823C02C8, 0x823C07A8, 0x823B7558
template class PooledNetMessage<ForceMatchTimeSyncMessage, PongNetMessage, 10>;
// 0x825D10EC, 0x823C03D0, 0x823C04D0, 0x823B7698
template class PooledNetMessage<SessionTimeSyncMessage, PongNetMessage, 10>;
// 0x825D1104, 0x823C0538, 0x823C0638, 0x823B7878
template class PooledNetMessage<SessionTimeSyncRequestMessage, PongNetMessage, 10>;
// 0x825D111C, 0x823C06A0, 0x823C07A8, 0x823B79F0
template class PooledNetMessage<ForceSessionTimeSyncMessage, PongNetMessage, 10>;
// 0x825D1134, 0x823C0810, 0x823C0868, inlined
template class PooledNetMessage<TimedGameUpdateTimerMessage, PongNetMessage, 10>;
// 0x825D114C, 0x823C08D0, 0x823C0928, 0x823B7D30
template class PooledNetMessage<PlayerUpdateMessage, PongNetMessage, 200>;
// 0x825D1164, 0x823C0990, 0x823C09E8, 0x823B7F70
template class PooledNetMessage<PlayerMovementMessage, PongNetMessage, 200>;
// 0x825D117C, 0x823C0A50, 0x823C0B58, 0x823B8440
template class PooledNetMessage<PlayerStopMessage, PongNetMessage, 200>;
// 0x825D1194, 0x823C0BC0, 0x823C0868, 0x823B8778
template class PooledNetMessage<SignalReadyToServeMessage, PlayerActionMessage, 10>;
// 0x825D11AC, 0x823C0C18, 0x823C0C70, 0x823B8950
template class PooledNetMessage<ServeReadyMessage, PlayerActionMessage, 4>;
// 0x825D11C4, 0x823C0CD8, 0x823C24B8, 0x823B8C38
template class PooledNetMessage<ServeAbortMessage, PlayerActionMessage, 4>;
// 0x825D11DC, 0x823C0DE0, 0x823C0E38, 0x823B8D80
template class PooledNetMessage<ServeStartedMessage, PongNetMessage, 4>;
// 0x825D11F4, 0x823C0EA0, 0x823C1770, 0x823B92E8
template class PooledNetMessage<ServeFaultMessage, PongNetMessage, 2>;
// 0x825D120C, 0x823C0F90, 0x823C1770, 0x823B9580
template class PooledNetMessage<ServeLetMessage, PongNetMessage, 2>;
// 0x825D1224, 0x823C1080, 0x823C3878, 0x823B9820
template class PooledNetMessage<ExitPostGameMessage, PongNetMessage, 2>;
// 0x825D1254, 0x823C12E0, 0x823C13D0, 0x823BA560
template class PooledNetMessage<JunkSwingStartedMessage, PongNetMessage, 20>;
// 0x825D126C, 0x823C1438, 0x823C1628, 0x823BA750
template class PooledNetMessage<StateSyncRequestMessage, PongNetMessage, 2>;
// 0x825D1284, 0x823C1538, 0x823C1628, 0x823BA970
template class PooledNetMessage<StateSyncMessage, PongNetMessage, 2>;
// 0x825D129C, 0x823C1690, 0x823C1770, 0x823BAB50
template class PooledNetMessage<DataRequestMessage, PongNetMessage, 2>;
// 0x825D12B4, 0x823C17D8, 0x823C18D0, 0x823BACA8
template class PooledNetMessage<DataSendMessage, PongNetMessage, 2>;
// 0x825D12CC, 0x823C1938, 0x823C1770, 0x823BAD98
template class PooledNetMessage<DataRequestFailedMessage, PongNetMessage, 2>;
// 0x825D12E4, 0x823C1A90, 0x823C4330, inlined
template class PooledNetMessage<SinglesConnectRequest, PongNetMessage, 1>;
// 0x825D12FC, 0x823C1BE0, 0x823C4330, 0x823BAF90
template class PooledNetMessage<SpectatorConnectRequest, PongNetMessage, 1>;
// 0x825D1314, 0x823C1CB8, 0x823C1770, 0x823BB098
template class PooledNetMessage<DropSpectatorConnection, PongNetMessage, 2>;
// 0x825D132C, 0x823C1D90, 0x823C1E80, 0x823BB180
template class PooledNetMessage<SpectatorQuitMessage, PongNetMessage, 30>;
// 0x825D1344, 0x823C1EE8, 0x823C1F40, inlined
template class PooledNetMessage<AcceptMessage, PongNetMessage, 2>;
// 0x825D135C, 0x823C1FA8, 0x823C2000, 0x823BB478
template class PooledNetMessage<AcceptSpectatorMessage, PongNetMessage, 2>;
// 0x825D1374, 0x823C2068, 0x823C3878, inlined
template class PooledNetMessage<DenySpectatorMessage, PongNetMessage, 2>;
// 0x825D138C, 0x823C2148, 0x823C3878, 0x823BBBC8
template class PooledNetMessage<RemoveSpectatorMessage, PongNetMessage, 2>;
// 0x825D13A4, 0x823C2228, 0x823C2280, 0x823BBCE8
template class PooledNetMessage<JoinSpectatorSessionMessage, PongNetMessage, 2>;
// 0x825D13BC, 0x823C22E8, 0x823C3878, 0x823BBE48
template class PooledNetMessage<LeaveSpectatorSessionMessage, PongNetMessage, 2>;
// 0x825D13D4, 0x823C23C8, 0x823C24B8, 0x823BC018
template class PooledNetMessage<LevelConfigMessage, PongNetMessage, 4>;
// 0x825D13EC, 0x823C2520, 0x823C3878, 0x823BC218
template class PooledNetMessage<UserRequestReplayMessage, PongNetMessage, 2>;
// 0x825D1404, 0x823C2600, 0x823C3878, 0x823BC350
template class PooledNetMessage<SkipReplayMessage, PongNetMessage, 2>;
// 0x825D141C, 0x823C26E0, 0x823C3878, inlined
template class PooledNetMessage<DisconnectingSinglesClientMessage, PongNetMessage, 2>;
// 0x825D1434, 0x823C2838, 0x823C2910, 0x823BC598
template class PooledNetMessage<NextMatchMessage, PongNetMessage, 1>;
// 0x825D144C, 0x823C29D8, 0x823C2AB0, inlined
template class PooledNetMessage<NextMatchSpectatorMessage, PongNetMessage, 1>;
// 0x825D1464, 0x823C2B00, 0x823C1770, 0x823BC808
template class PooledNetMessage<TournamentCompleteMessage, PongNetMessage, 2>;
// 0x825D147C, 0x823C2BE8, 0x823C3878, 0x823BC9D8
template class PooledNetMessage<MatchDataSyncMessage, PongNetMessage, 2>;
// 0x825D1494, 0x823C2CC8, 0x823C2D20, 0x823BCB00
template class PooledNetMessage<MatchDataSyncResponseMessage, PongNetMessage, 2>;
// 0x825D14AC, 0x823C2D88, 0x823C2E58, 0x823BCDE0
template class PooledNetMessage<MatchScoreMessage, PongNetMessage, 5>;
// 0x825D14C4, 0x823C2EC0, 0x823C1770, 0x823BCF80
template class PooledNetMessage<PostPointExitMessage, PongNetMessage, 2>;
// 0x825D14DC, 0x823C2FA0, 0x823C30A8, 0x823BD180
template class PooledNetMessage<PointDeclaredMessage, PongNetMessage, 5>;
// 0x825D14F4, 0x823C3110, 0x823C30A8, 0x823BD350
template class PooledNetMessage<ReplayEmoteMessage, PongNetMessage, 5>;
// 0x825D150C, 0x823C3168, 0x823C3878, 0x823BD600
template class PooledNetMessage<EnteringReplayMessage, PongNetMessage, 2>;
// 0x825D1524, 0x823C3248, 0x823C32A0, 0x823BD730
template class PooledNetMessage<ScoreMessage, PongNetMessage, 5>;
// 0x825D153C, 0x823C3308, 0x823C3400, inlined
template class PooledNetMessage<LoadingStateRequestMessage, PongNetMessage, 4>;
// 0x825D1554, 0x823C3468, 0x823C24B8, 0x823BDA48
template class PooledNetMessage<LoadingStateResponseMessage, PongNetMessage, 4>;
// 0x825D156C, 0x823C3558, 0x823C35B0, 0x823BDB80
template class PooledNetMessage<ForfeitMatchMessage, PongNetMessage, 5>;
// 0x825D1584, 0x823C3618, 0x823C3670, inlined
template class PooledNetMessage<TerminateRallyMessage, PongNetMessage, 10>;
// 0x825D159C, 0x823C36D8, 0x823C3730, 0x823BDEB8
template class PooledNetMessage<InternalMessageRelay, PongNetMessage, 10>;
// 0x825D15B4, 0x823C3798, 0x823C3878, inlined
template class PooledNetMessage<LoadDataQuery, PongNetMessage, 2>;
// 0x825D15CC, 0x823C38E0, 0x823C1628, 0x823BE3E8
template class PooledNetMessage<LoadDataQueryResponse, PongNetMessage, 2>;
// 0x825D15E4, 0x823C39E8, 0x823C3AE8, 0x823BE580
template class PooledNetMessage<GamerReadyMessage, PongNetMessage, 31>;
// 0x825D15FC, 0x823C3B50, 0x823C3C60, 0x823BE890
template class PooledNetMessage<GamerUpdateMessage, PongNetMessage, 31>;
// 0x825D1614, 0x823C3CC8, 0x823C18D0, 0x823BEB48
template class PooledNetMessage<MatchStatsMessage, PongNetMessage, 2>;
// 0x825D162C, 0x823C3DC0, 0x823C3878, 0x823BEF30
template class PooledNetMessage<TwoMinuteWarningMessage, PongNetMessage, 2>;
// 0x825D1644, 0x823C3EA0, 0x823C1770, 0x823BF0B0
template class PooledNetMessage<RequestDataMessage, PongNetMessage, 2>;
// 0x825D165C, 0x823C3F78, 0x823C3FD0, 0x823BF1B0
template class PooledNetMessage<MatchDataMessage, PongNetMessage, 2>;
// 0x825D1674, 0x823C40B0, 0x823C4190, 0x823BF388
template class PooledNetMessage<RoundRobinDataMessage, PongNetMessage, 1>;
// 0x825D168C, 0x823C4258, 0x823C4330, 0x823BF5A8
template class PooledNetMessage<StartLobbyCountdownMessage, PongNetMessage, 1>;
// 0x825D16A4, 0x823C43F8, 0x823C4330, 0x823BF710
template class PooledNetMessage<CancelLobbyCountdownMessage, PongNetMessage, 1>;
// 0x825D16BC, 0x823C4548, 0x823C4630, 0x823BF840
template class PooledNetMessage<PlayerCacheMessage, PongNetMessage, 1>;
