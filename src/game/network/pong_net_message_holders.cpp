/**
 * pong_net_message_holders.cpp — list of the network message pools
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_message_pool.hpp"
#include "game/network/pong_net_messages_match.hpp"
#include "game/network/pong_net_messages_rally.hpp"
#include "game/network/pong_net_messages_session.hpp"
#include "game/network/pong_net_messages_timing.hpp"

uint32_t g_netMessageHolderCount = 0;  // @ 0x826066A4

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
 * Instances of the holders, one per message class. The original addresses are, line by line,
 * those of ReturnToPool, GetTypeId and GetTypeName; of the holder's vtable, deleting destructor and
 * destructor and of the constructor of the pool; of the holder, CreatePool, DestroyPool and
 * Allocate. "inlined" means that every caller has its own copy. The type record of a class is the 12
 * bytes in front of its holder.
 */
// 0x823B5970, 0x823B59D8, 0x823B59E8
// 0x8207007C, 0x823C4680, inlined, 0x823C6778
// 0x825D0FFC, 0x823BFBA8, 0x823BFC00, inlined
template class PooledNetMessage<HitDataMessage, PongNetMessage, 50>;
// 0x823B6040, 0x823B6108, 0x823B6118
// 0x82070090, 0x823C46F8, inlined, 0x823C68D0
// 0x825D1014, 0x823BFC68, 0x823C0868, 0x823B6098
template class PooledNetMessage<HitMessage, PlayerTimedMessage, 10>;
// 0x823B63E0, 0x823B64E8, 0x823B64F8
// 0x820700A4, 0x823C4770, inlined, 0x823C69C8
// 0x825D102C, 0x823BFCC0, 0x823C07A8, 0x823B6458
template class PooledNetMessage<BallHitMessage, PlayerTimedMessage, 10>;
// 0x823B67E8, 0x823B68D0, 0x823B68E0
// 0x820700B8, 0x823C47E8, inlined, 0x823C6B48
// 0x825D1044, 0x823BFD18, 0x823BFD70, 0x823B6858
template class PooledNetMessage<SpectatorBallHitMessage, PlayerTimedMessage, 40>;
// 0x823B6BA8, 0x823B6C70, 0x823B6C80
// 0x820700CC, 0x823C4860, inlined, inlined
// 0x825D105C, 0x823BFDD8, 0x823C24B8, 0x823B6C00
template class PooledNetMessage<ServeUnlockMessage, PlayerTimedMessage, 4>;
// 0x823B6D28, 0x823B6E30, 0x823B6E40
// 0x820700E0, 0x823C48D8, inlined, 0x823C6C98
// 0x825D1074, 0x823BFEE0, 0x823BFF38, 0x823B6DA0
template class PooledNetMessage<RemoteServeReadyMessage, PlayerTimedMessage, 4>;
// 0x823B6F80, 0x823B7088, 0x823B7098
// 0x820700F4, 0x823C4950, inlined, 0x823C6D68
// 0x825D108C, 0x823BFFA0, 0x823BFFF8, 0x823B6FF8
template class PooledNetMessage<MatchTimeSyncMessage, PongNetMessage, 10>;
// 0x823B71B8, 0x823B72C0, 0x823B72D0
// 0x82070108, 0x823C49C8, inlined, inlined
// 0x825D10A4, 0x823C0060, 0x823C0638, 0x823B7230
template class PooledNetMessage<MatchTimeSyncRequestMessage, PongNetMessage, 10>;
// 0x823B72E8, 0x823B73D0, 0x823B73E0
// 0x8207011C, 0x823C4A40, inlined, inlined
// 0x825D10BC, 0x823C0160, 0x823C0260, 0x823B7358
template class PooledNetMessage<MatchTimeSyncRequestMessageEx, PongNetMessage, 10>;
// 0x823B74E0, 0x823B75E8, 0x823B75F8
// 0x82070130, 0x823C4AB8, inlined, inlined
// 0x825D10D4, 0x823C02C8, 0x823C07A8, 0x823B7558
template class PooledNetMessage<ForceMatchTimeSyncMessage, PongNetMessage, 10>;
// 0x823B7640, 0x823B7708, 0x823B7718
// 0x82070144, 0x823C4B30, inlined, inlined
// 0x825D10EC, 0x823C03D0, 0x823C04D0, 0x823B7698
template class PooledNetMessage<SessionTimeSyncMessage, PongNetMessage, 10>;
// 0x823B7800, 0x823B7908, 0x823B7918
// 0x82070158, 0x823C4BA8, inlined, inlined
// 0x825D1104, 0x823C0538, 0x823C0638, 0x823B7878
template class PooledNetMessage<SessionTimeSyncRequestMessage, PongNetMessage, 10>;
// 0x823B7978, 0x823B7A80, 0x823B7A90
// 0x8207016C, 0x823C4C20, inlined, inlined
// 0x825D111C, 0x823C06A0, 0x823C07A8, 0x823B79F0
template class PooledNetMessage<ForceSessionTimeSyncMessage, PongNetMessage, 10>;
// 0x823B7B88, 0x823B7BE0, 0x823B7BF0
// 0x82070180, 0x823C4C98, inlined, 0x823C6E30
// 0x825D1134, 0x823C0810, 0x823C0868, inlined
template class PooledNetMessage<TimedGameUpdateTimerMessage, PongNetMessage, 10>;
// 0x823B7CB8, 0x823B7DB8, 0x823B7DC8
// 0x82070194, 0x823C4D10, inlined, 0x823C6F30
// 0x825D114C, 0x823C08D0, 0x823C0928, 0x823B7D30
template class PooledNetMessage<PlayerUpdateMessage, PongNetMessage, 200>;
// 0x823B7EF8, 0x823B8000, 0x823B8010
// 0x820701A8, 0x823C4D88, inlined, 0x823C6FF8
// 0x825D1164, 0x823C0990, 0x823C09E8, 0x823B7F70
template class PooledNetMessage<PlayerMovementMessage, PongNetMessage, 200>;
// 0x823B83E8, 0x823B84B0, 0x823B84C0
// 0x820701BC, 0x823C4E00, inlined, inlined
// 0x825D117C, 0x823C0A50, 0x823C0B58, 0x823B8440
template class PooledNetMessage<PlayerStopMessage, PongNetMessage, 200>;
// 0x823B8720, 0x823B87E8, 0x823B87F8
// 0x820701D0, 0x823C4E78, inlined, 0x823C70C8
// 0x825D1194, 0x823C0BC0, 0x823C0868, 0x823B8778
template class PooledNetMessage<SignalReadyToServeMessage, PlayerActionMessage, 10>;
// 0x823B88D8, 0x823B89E0, 0x823B89F0
// 0x820701E4, 0x823C4EF0, inlined, 0x823C71C0
// 0x825D11AC, 0x823C0C18, 0x823C0C70, 0x823B8950
template class PooledNetMessage<ServeReadyMessage, PlayerActionMessage, 4>;
// 0x823B8BE0, 0x823B8CA8, 0x823B8CB8
// 0x820701F8, 0x823C4F68, inlined, inlined
// 0x825D11C4, 0x823C0CD8, 0x823C24B8, 0x823B8C38
template class PooledNetMessage<ServeAbortMessage, PlayerActionMessage, 4>;
// 0x823B8D28, 0x823B8DF0, 0x823B8E00
// 0x8207020C, 0x823C4FE0, inlined, 0x823C72A8
// 0x825D11DC, 0x823C0DE0, 0x823C0E38, 0x823B8D80
template class PooledNetMessage<ServeStartedMessage, PongNetMessage, 4>;
// 0x823B9290, 0x823B9358, 0x823B9368
// 0x82070220, 0x823C5058, inlined, inlined
// 0x825D11F4, 0x823C0EA0, 0x823C1770, 0x823B92E8
template class PooledNetMessage<ServeFaultMessage, PongNetMessage, 2>;
// 0x823B9528, 0x823B95F0, 0x823B9600
// 0x82070234, 0x823C50D0, inlined, inlined
// 0x825D120C, 0x823C0F90, 0x823C1770, 0x823B9580
template class PooledNetMessage<ServeLetMessage, PongNetMessage, 2>;
// 0x823B97A8, 0x823B98B0, 0x823B98C0
// 0x82070248, 0x823C5148, inlined, inlined
// 0x825D1224, 0x823C1080, 0x823C3878, 0x823B9820
template class PooledNetMessage<ExitPostGameMessage, PongNetMessage, 2>;
// 0x823B98E8, 0x823B99C8, 0x823B99D8
// 0x8207025C, 0x823C51C0, inlined, inlined
// 0x825D123C, 0x823C1160, 0x823C1230, 0x823B9950
template class PooledNetMessage<SwingStartedMessage, PongNetMessage, 20>;
// 0x823BA508, 0x823BA5D0, 0x823BA5E0
// 0x82070270, 0x823C5238, inlined, inlined
// 0x825D1254, 0x823C12E0, 0x823C13D0, 0x823BA560
template class PooledNetMessage<JunkSwingStartedMessage, PongNetMessage, 20>;
// 0x823BA6D8, 0x823BA7E0, 0x823BA7F0
// 0x82070284, 0x823C52B0, inlined, inlined
// 0x825D126C, 0x823C1438, 0x823C1628, 0x823BA750
template class PooledNetMessage<StateSyncRequestMessage, PongNetMessage, 2>;
// 0x823BA8F8, 0x823BAA00, 0x823BAA10
// 0x82070298, 0x823C5328, inlined, inlined
// 0x825D1284, 0x823C1538, 0x823C1628, 0x823BA970
template class PooledNetMessage<StateSyncMessage, PongNetMessage, 2>;
// 0x823BAAF8, 0x823BABC0, 0x823BABD0
// 0x820702AC, 0x823C53A0, inlined, inlined
// 0x825D129C, 0x823C1690, 0x823C1770, 0x823BAB50
template class PooledNetMessage<DataRequestMessage, PongNetMessage, 2>;
// 0x823BAC40, 0x823BAD20, 0x823BAD30
// 0x820702C0, 0x823C5418, inlined, inlined
// 0x825D12B4, 0x823C17D8, 0x823C18D0, 0x823BACA8
template class PooledNetMessage<DataSendMessage, PongNetMessage, 2>;
// 0x823BAD40, 0x823BAE08, 0x823BAE18
// 0x820702D4, 0x823C5490, inlined, inlined
// 0x825D12CC, 0x823C1938, 0x823C1770, 0x823BAD98
template class PooledNetMessage<DataRequestFailedMessage, PongNetMessage, 2>;
// 0x823BAE80, 0x823BAEF8, 0x823BAF08
// 0x820702E8, 0x823C5508, 0x823C1A18, inlined
// 0x825D12E4, 0x823C1A90, 0x823C4330, inlined
template class PooledNetMessage<SinglesConnectRequest, PongNetMessage, 1>;
// 0x823BAF18, 0x823BB020, 0x823BB030
// 0x820702FC, 0x823C5558, 0x823C1B68, inlined
// 0x825D12FC, 0x823C1BE0, 0x823C4330, 0x823BAF90
template class PooledNetMessage<SpectatorConnectRequest, PongNetMessage, 1>;
// 0x823BB040, 0x823BB108, 0x823BB118
// 0x82070310, 0x823C55A8, inlined, inlined
// 0x825D1314, 0x823C1CB8, 0x823C1770, 0x823BB098
template class PooledNetMessage<DropSpectatorConnection, PongNetMessage, 2>;
// 0x823BB128, 0x823BB1F0, 0x823BB200
// 0x82070324, 0x823C5620, inlined, inlined
// 0x825D132C, 0x823C1D90, 0x823C1E80, 0x823BB180
template class PooledNetMessage<SpectatorQuitMessage, PongNetMessage, 30>;
// 0x823BB2C0, 0x823BB330, 0x823BB340
// 0x82070338, 0x823C5698, inlined, 0x823C7410
// 0x825D1344, 0x823C1EE8, 0x823C1F40, inlined
template class PooledNetMessage<AcceptMessage, PongNetMessage, 2>;
// 0x823BB400, 0x823BB508, 0x823BB518
// 0x8207034C, 0x823C5710, inlined, 0x823C7530
// 0x825D135C, 0x823C1FA8, 0x823C2000, 0x823BB478
template class PooledNetMessage<AcceptSpectatorMessage, PongNetMessage, 2>;
// 0x823BBAA8, 0x823BBB20, 0x823BBB30
// 0x82070360, 0x823C5788, inlined, inlined
// 0x825D1374, 0x823C2068, 0x823C3878, inlined
template class PooledNetMessage<DenySpectatorMessage, PongNetMessage, 2>;
// 0x823BBB50, 0x823BBC58, 0x823BBC68
// 0x82070374, 0x823C5800, inlined, inlined
// 0x825D138C, 0x823C2148, 0x823C3878, 0x823BBBC8
template class PooledNetMessage<RemoveSpectatorMessage, PongNetMessage, 2>;
// 0x823BBC78, 0x823BBD60, 0x823BBD70
// 0x82070388, 0x823C5878, inlined, 0x823C7618
// 0x825D13A4, 0x823C2228, 0x823C2280, 0x823BBCE8
template class PooledNetMessage<JoinSpectatorSessionMessage, PongNetMessage, 2>;
// 0x823BBDD0, 0x823BBED8, 0x823BBEE8
// 0x8207039C, 0x823C58F0, inlined, inlined
// 0x825D13BC, 0x823C22E8, 0x823C3878, 0x823BBE48
template class PooledNetMessage<LeaveSpectatorSessionMessage, PongNetMessage, 2>;
// 0x823BBFC0, 0x823BC088, 0x823BC098
// 0x820703B0, 0x823C5968, inlined, inlined
// 0x825D13D4, 0x823C23C8, 0x823C24B8, 0x823BC018
template class PooledNetMessage<LevelConfigMessage, PongNetMessage, 4>;
// 0x823BC1A0, 0x823BC2A8, 0x823BC2B8
// 0x820703C4, 0x823C59E0, inlined, inlined
// 0x825D13EC, 0x823C2520, 0x823C3878, 0x823BC218
template class PooledNetMessage<UserRequestReplayMessage, PongNetMessage, 2>;
// 0x823BC2D8, 0x823BC3E0, 0x823BC3F0
// 0x820703D8, 0x823C5A58, inlined, inlined
// 0x825D1404, 0x823C2600, 0x823C3878, 0x823BC350
template class PooledNetMessage<SkipReplayMessage, PongNetMessage, 2>;
// 0x823BC488, 0x823BC500, 0x823BC510
// 0x820703EC, 0x823C5AD0, inlined, inlined
// 0x825D141C, 0x823C26E0, 0x823C3878, inlined
template class PooledNetMessage<DisconnectingSinglesClientMessage, PongNetMessage, 2>;
// 0x823BC520, 0x823BC628, 0x823BC638
// 0x82070400, 0x823C5B48, 0x823C27C0, inlined
// 0x825D1434, 0x823C2838, 0x823C2910, 0x823BC598
template class PooledNetMessage<NextMatchMessage, PongNetMessage, 1>;
// 0x823BC738, 0x823BC790, 0x823BC7A0
// 0x82070414, 0x823C5B98, 0x823C2960, inlined
// 0x825D144C, 0x823C29D8, 0x823C2AB0, inlined
template class PooledNetMessage<NextMatchSpectatorMessage, PongNetMessage, 1>;
// 0x823BC7B0, 0x823BC878, 0x823BC888
// 0x82070428, 0x823C5BE8, inlined, inlined
// 0x825D1464, 0x823C2B00, 0x823C1770, 0x823BC808
template class PooledNetMessage<TournamentCompleteMessage, PongNetMessage, 2>;
// 0x823BC960, 0x823BCA68, 0x823BCA78
// 0x8207043C, 0x823C5C60, inlined, inlined
// 0x825D147C, 0x823C2BE8, 0x823C3878, 0x823BC9D8
template class PooledNetMessage<MatchDataSyncMessage, PongNetMessage, 2>;
// 0x823BCA88, 0x823BCB90, 0x823BCBA0
// 0x82070450, 0x823C5CD8, inlined, 0x823C7700
// 0x825D1494, 0x823C2CC8, 0x823C2D20, 0x823BCB00
template class PooledNetMessage<MatchDataSyncResponseMessage, PongNetMessage, 2>;
// 0x823BCD78, 0x823BCE58, 0x823BCE68
// 0x82070464, 0x823C5D50, inlined, inlined
// 0x825D14AC, 0x823C2D88, 0x823C2E58, 0x823BCDE0
template class PooledNetMessage<MatchScoreMessage, PongNetMessage, 5>;
// 0x823BCF28, 0x823BCFF0, 0x823BD000
// 0x82070478, 0x823C5DC8, inlined, inlined
// 0x825D14C4, 0x823C2EC0, 0x823C1770, 0x823BCF80
template class PooledNetMessage<PostPointExitMessage, PongNetMessage, 2>;
// 0x823BD128, 0x823BD1F0, 0x823BD200
// 0x8207048C, 0x823C5E40, inlined, inlined
// 0x825D14DC, 0x823C2FA0, 0x823C30A8, 0x823BD180
template class PooledNetMessage<PointDeclaredMessage, PongNetMessage, 5>;
// 0x823BD2F8, 0x823BD3C0, 0x823BD3D0
// 0x820704A0, 0x823C5EB8, inlined, 0x823C7828
// 0x825D14F4, 0x823C3110, 0x823C30A8, 0x823BD350
template class PooledNetMessage<ReplayEmoteMessage, PongNetMessage, 5>;
// 0x823BD588, 0x823BD690, 0x823BD6A0
// 0x820704B4, 0x823C5F30, inlined, inlined
// 0x825D150C, 0x823C3168, 0x823C3878, 0x823BD600
template class PooledNetMessage<EnteringReplayMessage, PongNetMessage, 2>;
// 0x823BD6C8, 0x823BD7A8, 0x823BD7B8
// 0x820704C8, 0x823C5FA8, inlined, 0x823C7910
// 0x825D1524, 0x823C3248, 0x823C32A0, 0x823BD730
template class PooledNetMessage<ScoreMessage, PongNetMessage, 5>;
// 0x823BD958, 0x823BD9D0, 0x823BD9E0
// 0x820704DC, 0x823C6020, inlined, inlined
// 0x825D153C, 0x823C3308, 0x823C3400, inlined
template class PooledNetMessage<LoadingStateRequestMessage, PongNetMessage, 4>;
// 0x823BD9F0, 0x823BDAB8, 0x823BDAC8
// 0x820704F0, 0x823C6098, inlined, inlined
// 0x825D1554, 0x823C3468, 0x823C24B8, 0x823BDA48
template class PooledNetMessage<LoadingStateResponseMessage, PongNetMessage, 4>;
// 0x823BDB08, 0x823BDC10, 0x823BDC20
// 0x82070504, 0x823C6110, inlined, 0x823C7B68
// 0x825D156C, 0x823C3558, 0x823C35B0, 0x823BDB80
template class PooledNetMessage<ForfeitMatchMessage, PongNetMessage, 5>;
// 0x823BDD00, 0x823BDD78, 0x823BDD88
// 0x82070518, 0x823C6188, inlined, 0x823C7C48
// 0x825D1584, 0x823C3618, 0x823C3670, inlined
template class PooledNetMessage<TerminateRallyMessage, PongNetMessage, 10>;
// 0x823BDE50, 0x823BDF30, 0x823BDF40
// 0x8207052C, 0x823C6200, inlined, 0x823C7D28
// 0x825D159C, 0x823C36D8, 0x823C3730, 0x823BDEB8
template class PooledNetMessage<InternalMessageRelay, PongNetMessage, 10>;
// 0x823BE2D8, 0x823BE350, 0x823BE360
// 0x82070540, 0x823C6278, inlined, inlined
// 0x825D15B4, 0x823C3798, 0x823C3878, inlined
template class PooledNetMessage<LoadDataQuery, PongNetMessage, 2>;
// 0x823BE370, 0x823BE478, 0x823BE488
// 0x82070554, 0x823C62F0, inlined, inlined
// 0x825D15CC, 0x823C38E0, 0x823C1628, 0x823BE3E8
template class PooledNetMessage<LoadDataQueryResponse, PongNetMessage, 2>;
// 0x823BE508, 0x823BE610, 0x823BE620
// 0x82070568, 0x823C6368, inlined, inlined
// 0x825D15E4, 0x823C39E8, 0x823C3AE8, 0x823BE580
template class PooledNetMessage<GamerReadyMessage, PongNetMessage, 31>;
// 0x823BE828, 0x823BE908, 0x823BE918
// 0x8207057C, 0x823C63E0, inlined, inlined
// 0x825D15FC, 0x823C3B50, 0x823C3C60, 0x823BE890
template class PooledNetMessage<GamerUpdateMessage, PongNetMessage, 31>;
// 0x823BEAE0, 0x823BEBC0, 0x823BEBD0
// 0x82070590, 0x823C6458, inlined, inlined
// 0x825D1614, 0x823C3CC8, 0x823C18D0, 0x823BEB48
template class PooledNetMessage<MatchStatsMessage, PongNetMessage, 2>;
// 0x823BEEB8, 0x823BEFC0, 0x823BEFD0
// 0x820705A4, 0x823C64D0, inlined, inlined
// 0x825D162C, 0x823C3DC0, 0x823C3878, 0x823BEF30
template class PooledNetMessage<TwoMinuteWarningMessage, PongNetMessage, 2>;
// 0x823BF058, 0x823BF120, 0x823BF130
// 0x820705B8, 0x823C6548, inlined, inlined
// 0x825D1644, 0x823C3EA0, 0x823C1770, 0x823BF0B0
template class PooledNetMessage<RequestDataMessage, PongNetMessage, 2>;
// 0x823BF140, 0x823BF228, 0x823BF238
// 0x820705CC, 0x823C65C0, inlined, 0x823C7E78
// 0x825D165C, 0x823C3F78, 0x823C3FD0, 0x823BF1B0
template class PooledNetMessage<MatchDataMessage, PongNetMessage, 2>;
// 0x823BF320, 0x823BF400, 0x823BF410
// 0x820705E0, 0x823C6638, 0x823C4038, inlined
// 0x825D1674, 0x823C40B0, 0x823C4190, 0x823BF388
template class PooledNetMessage<RoundRobinDataMessage, PongNetMessage, 1>;
// 0x823BF530, 0x823BF638, 0x823BF648
// 0x820705F4, 0x823C6688, 0x823C41E0, inlined
// 0x825D168C, 0x823C4258, 0x823C4330, 0x823BF5A8
template class PooledNetMessage<StartLobbyCountdownMessage, PongNetMessage, 1>;
// 0x823BF698, 0x823BF7A0, 0x823BF7B0
// 0x82070608, 0x823C66D8, 0x823C4380, inlined
// 0x825D16A4, 0x823C43F8, 0x823C4330, 0x823BF710
template class PooledNetMessage<CancelLobbyCountdownMessage, PongNetMessage, 1>;
// 0x823BF7D8, 0x823BF8B8, 0x823BF8C8
// 0x8207061C, 0x823C6728, 0x823C44D0, inlined
// 0x825D16BC, 0x823C4548, 0x823C4630, 0x823BF840
template class PooledNetMessage<PlayerCacheMessage, PongNetMessage, 1>;
