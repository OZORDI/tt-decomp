/**
 * pong_net_messages_match.cpp — match flow, score and data transfer messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_messages_match.hpp"

#include <cstring>

#include "game/network/pong_net_game_access.hpp"

extern "C" {
extern "C" void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

extern uint32_t g_pReplayMgr;                 // @ 0x8271A2EC — guest address of the game data block
extern void* g_pShell;                        // @ 0x825EAB30 — game loop
extern void* g_pPostPointMgr;                 // @ 0x8271A2FC
extern void* g_pStatsMgr;                     // @ 0x8271A324
}

void pg_0DD0(void* match);                                 // @ 0x82100DD0
void game_CD78(void* gameData, int unk);                   // @ 0x821CCD78
void util_CE00(void* gameData);                            // @ 0x821CCE00
void util_3078(void* unk, float value, int operation);     // @ 0x821F3078
void util_2FC0(void* unk, int value, int operation);       // @ 0x821F2FC0

using pongnet::Field;
using pongnet::PostEvent;
using pongnet::kEvent40;
using pongnet::kEvent80;

namespace {

bool ReadBool(PongNetMessage::Buffer& buffer) {
    uint32_t bit = 0;
    buffer.ReadU32(&bit, 1);
    return bit != 0;
}

void* GameData() {
    return pongnet::FromGuest(g_pReplayMgr);
}

// Statistics of one player, in two versions with the same entries.
struct MatchStat {
    enum Kind : int32_t { kInteger = 1, kFloat = 2 };

    union {
        int32_t m_integer;
        float   m_float;
    };                                        // +0x00
    int32_t m_kind;                           // +0x04
};

struct MatchStatTable {
    static constexpr int kEntryCount = 30;

    virtual void Unknown0() = 0;
    virtual void Unknown1() = 0;
    virtual MatchStat* GetLocalStat(int index) = 0;     // [2] used when the stats are sent
    virtual MatchStat* GetReceivedStat(int index) = 0;  // [3] used when they arrive
};

MatchStatTable* GetMatchStatTable(int player) {
    return static_cast<MatchStatTable*>(pongnet::Pointer(g_pStatsMgr, 0xFC + player * 8));
}

} // namespace

// ── loading and state synchronisation ────────────────────────────────────────

/** LoadDataQueryResponse::Read @ 0x823BE498 | size: 0x8 */
void LoadDataQueryResponse::Read(Buffer& buffer) {
    m_setup.Read(buffer);
}

/** LoadDataQueryResponse::Write @ 0x823BE4A0 | size: 0x8 */
void LoadDataQueryResponse::Write(Buffer& buffer) {
    m_setup.Write(buffer);
}

/** LoadDataQueryResponse::Use @ 0x823BE4A8 | size: 0x60 */
void LoadDataQueryResponse::Use() {
    pongnet::ApplyMatchSetup(m_setup);
}

/** LoadingStateResponseMessage::Read @ 0x823BDAD8 | size: 0x14 */
void LoadingStateResponseMessage::Read(Buffer& buffer) {
    buffer.ReadU16(&m_unk08, 16);
}

/** LoadingStateResponseMessage::Write @ 0x823BDAF0 | size: 0x14 */
void LoadingStateResponseMessage::Write(Buffer& buffer) {
    buffer.AppendUnsigned(m_unk08, 16);
}

/** StateSyncRequestMessage::Read @ 0x823BA800 | size: 0x84 */
void StateSyncRequestMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadFloat(&m_waitTime);
    buffer.ReadS16(&m_syncState);
    buffer.ReadU16(&m_pingMs, 16);
}

/** StateSyncRequestMessage::Write @ 0x823BA888 | size: 0x70 */
void StateSyncRequestMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendFloat(m_waitTime);
    buffer.AppendSigned(m_syncState, 16);
    buffer.AppendUnsigned(m_pingMs, 16);
}

/** StateSyncMessage::Read @ 0x823BAA20 | size: 0x74 */
void StateSyncMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadS16(&m_syncState);
    buffer.ReadFloat(&m_waitTime);
}

/** StateSyncMessage::Write @ 0x823BAA98 | size: 0x60 */
void StateSyncMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendSigned(m_syncState, 16);
    buffer.AppendFloat(m_waitTime);
}

/** MatchDataSyncResponseMessage::Read @ 0x823BCBB0 | size: 0x9C */
void MatchDataSyncResponseMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadS32(&m_unk08, 32);
    buffer.ReadS32(&m_unk0C, 32);
    m_matchState.Read(buffer);
    m_data.Read(buffer);
}

/** MatchDataSyncResponseMessage::Write @ 0x823BCC50 | size: 0x78 */
void MatchDataSyncResponseMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendSigned(m_unk08, 32);
    buffer.AppendSigned(m_unk0C, 32);
    m_matchState.Write(buffer);
    m_data.Write(buffer);
}

/** MatchDataSyncResponseMessage::Use @ 0x823BCCC8 | size: 0xB0 */
void MatchDataSyncResponseMessage::Use() {
    void* match = pongnet::GetMatch();
    Field<netMatchState>(match, 0x04) = m_matchState;
    if (!Field<bool>(match, 0x120)) {
        pg_0DD0(match);
    }
    if (pongnet::GetNetworkMode() == 2 && pongnet::GetNetworkCoordinator() != nullptr) {
        PostEvent(0x86A, pongnet::EventTargetUnlessState8());
    }
}

/** MatchDataMessage::Read @ 0x823BF248 | size: 0x80 */
void MatchDataMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    m_isHost = ReadBool(buffer);
    m_matchState.Read(buffer);
}

/** MatchDataMessage::Write @ 0x823BF2C8 | size: 0x58 */
void MatchDataMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendBool(m_isHost);
    m_matchState.Write(buffer);
}

// ── data transfer ────────────────────────────────────────────────────────────

/** RequestDataMessage::Read @ 0x823BC0F0 | size: 0x5C */
void RequestDataMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadBytes(&m_messageType, sizeof(m_messageType));
}

/** RequestDataMessage::Write @ 0x823BC150 | size: 0x50 */
void RequestDataMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendBytes(&m_messageType, sizeof(m_messageType));
}

/** DataRequestMessage::Read @ 0x823BABE0 | size: 0x5C */
void DataRequestMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadS16(&m_unk08);
}

/** DataRequestMessage::Write @ 0x823BAE28 | size: 0x54 */
void DataRequestMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendSigned(m_unk08, 16);
}

/** DataRequestFailedMessage::Read @ 0x823BABE0 | size: 0x5C */
void DataRequestFailedMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadS16(&m_unk08);
}

/** DataRequestFailedMessage::Write @ 0x823BAE28 | size: 0x54 */
void DataRequestFailedMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendSigned(m_unk08, 16);
}

/** DataSendMessage::Read @ 0x823BED20 | size: 0x70 */
void DataSendMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    m_data.Read(buffer);
}

/** DataSendMessage::Write @ 0x823BED90 | size: 0x4C */
void DataSendMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    m_data.Write(buffer);
}

/** MatchStatsMessage::Read @ 0x823BED20 | size: 0x70 */
void MatchStatsMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    m_data.Read(buffer);
}

/** MatchStatsMessage::Write @ 0x823BED90 | size: 0x4C */
void MatchStatsMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    m_data.Write(buffer);
}

/** MatchStatsMessage::SetFromLocalStats @ 0x823BEBE0 | size: 0x13C */
void MatchStatsMessage::SetFromLocalStats() {
    m_time = pongnet::GetFrameTime();
    m_data.m_tag = MatchStatTable::kEntryCount;
    m_data.m_byteCount = 0;
    m_data.m_readPosition = -1;
    for (int player = 0; player < 2; ++player) {
        MatchStatTable* table = GetMatchStatTable(player);
        for (int index = 0; index < MatchStatTable::kEntryCount; ++index) {
            const MatchStat* stat = table->GetLocalStat(index);
            if (stat->m_kind == MatchStat::kFloat) {
                m_data.Append(stat->m_float);
            } else if (stat->m_kind == MatchStat::kInteger) {
                m_data.Append(static_cast<int16_t>(stat->m_integer));
            }
        }
    }
}

/** MatchStatsMessage::Use @ 0x823BEDE0 | size: 0xD4 */
void MatchStatsMessage::Use() {
    m_data.m_readPosition = 0;
    for (int player = 0; player < 2; ++player) {
        MatchStatTable* table = GetMatchStatTable(player);
        for (int index = 0; index < MatchStatTable::kEntryCount; ++index) {
            MatchStat* stat = table->GetReceivedStat(index);
            if (stat->m_kind == MatchStat::kFloat) {
                util_3078(stat, m_data.Take<float>(), 3);
            } else if (stat->m_kind == MatchStat::kInteger) {
                util_2FC0(stat, m_data.Take<int16_t>(), 4);
            }
        }
    }
    m_data.m_readPosition = -1;
}

/** InternalMessageRelay::Read @ 0x823BE080 | size: 0x54 */
void InternalMessageRelay::Read(Buffer& buffer) {
    m_event.Read(buffer);
}

/** InternalMessageRelay::Write @ 0x823BE0D8 | size: 0x8 */
void InternalMessageRelay::Write(Buffer& buffer) {
    m_event.Write(buffer);
}

/**
 * InternalMessageRelay::Set @ 0x823BDF50 | size: 0x12C
 *
 * Stores the length of the format, the format without its terminator and the
 * arguments, one word each. The original always copies two words and does not
 * look at the argument count.
 */
void InternalMessageRelay::Set(int eventId, const char* format, int /*argumentCount*/,
                               const void* arguments) {
    m_event.m_tag = static_cast<int16_t>(eventId);
    m_event.m_byteCount = 0;
    const auto length = static_cast<uint16_t>(format != nullptr ? std::strlen(format) : 0);
    m_event.Append(length);
    m_event.AppendBytes(format, static_cast<int16_t>(length));
    m_event.AppendBytes(arguments, 8);
}

/**
 * InternalMessageRelay::Use @ 0x823BE0E0 | size: 0x1F4
 *
 * An event with more than four arguments is dropped. The original posts events
 * with arguments through 0x8225E480, which counts only the characters 'i' and
 * 'f' of the format as arguments and copies them as words. It would also accept
 * 's', a pointer to a string, but that cannot work between two machines.
 */
void InternalMessageRelay::Use() {
    constexpr int kMaxArguments = 4;

    m_event.m_readPosition = 0;
    const int length = m_event.Take<uint16_t>();
    m_event.m_readPosition = static_cast<int16_t>(m_event.m_readPosition + length);   // format

    const int targets = pongnet::EventTargetUnlessState8();
    if (length <= kMaxArguments) {
        int32_t arguments[kMaxArguments] = {};
        for (int index = 0; index < length; ++index) {
            arguments[index] = m_event.Take<int32_t>();
        }
        PostEvent(static_cast<uint16_t>(m_event.m_tag), targets, length, arguments);
    }
    m_event.m_readPosition = -1;
}

// ── score ────────────────────────────────────────────────────────────────────

/** PointDeclaredMessage::Read @ 0x823BD210 | size: 0x5C */
void PointDeclaredMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadU16(&m_unk08, 16);
}

/** PointDeclaredMessage::Write @ 0x823BD270 | size: 0x50 */
void PointDeclaredMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendUnsigned(m_unk08, 16);
}

/** PointDeclaredMessage::Use @ 0x823BD2C0 | size: 0x34 */
void PointDeclaredMessage::Use() {
    PostEvent(0x381F, kEvent40, static_cast<int32_t>(m_unk08));
}

/** ScoreMessage::Read @ 0x823BD7C8 | size: 0x58 */
void ScoreMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    m_event.Read(buffer);
}

/** ScoreMessage::Write @ 0x823BD820 | size: 0xD0 */
void ScoreMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    m_event.Write(buffer);
}

/** ScoreMessage::Use @ 0x823BD8F0 | size: 0x68 */
void ScoreMessage::Use() {
    if (m_onUse.m_kind != netCallback::kNone) {
        m_onUse.Invoke(&m_event);
        m_onUse = netCallback();
    }
}

/** MatchScoreMessage::Read @ 0x823BCE78 | size: 0x5C */
void MatchScoreMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadBytes(&m_score, sizeof(m_score));
}

/** MatchScoreMessage::Write @ 0x823BCED8 | size: 0x50 */
void MatchScoreMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendBytes(&m_score, sizeof(m_score));
}

// ── match flow ───────────────────────────────────────────────────────────────

/** LevelConfigMessage::Read @ 0x823BC0F0 | size: 0x5C */
void LevelConfigMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadBytes(&m_level, sizeof(m_level));
}

/** LevelConfigMessage::Write @ 0x823BC150 | size: 0x50 */
void LevelConfigMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendBytes(&m_level, sizeof(m_level));
}

/** NextMatchMessage::Read @ 0x823BC648 | size: 0x7C */
void NextMatchMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadBytes(&m_opponentIndex, sizeof(m_opponentIndex));
    buffer.ReadBytes(&m_isSenderHost, sizeof(m_isSenderHost));
    buffer.ReadBytes(&m_match, sizeof(m_match));
}

/** NextMatchMessage::Write @ 0x823BC6C8 | size: 0x70 */
void NextMatchMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendBytes(&m_opponentIndex, sizeof(m_opponentIndex));
    buffer.AppendBytes(&m_isSenderHost, sizeof(m_isSenderHost));
    buffer.AppendBytes(&m_match, sizeof(m_match));
}

/** NextMatchSpectatorMessage::Read @ 0x823BC898 | size: 0x14 */
void NextMatchSpectatorMessage::Read(Buffer& buffer) {
    buffer.ReadS8(&m_unk08);
}

/** NextMatchSpectatorMessage::Write @ 0x823BC8B0 | size: 0x18 */
void NextMatchSpectatorMessage::Write(Buffer& buffer) {
    buffer.AppendSigned(m_unk08, 8);
}

/** TournamentCompleteMessage::Read @ 0x823BC898 | size: 0x14 */
void TournamentCompleteMessage::Read(Buffer& buffer) {
    buffer.ReadS8(&m_unk08);
}

/** TournamentCompleteMessage::Write @ 0x823BC8B0 | size: 0x18 */
void TournamentCompleteMessage::Write(Buffer& buffer) {
    buffer.AppendSigned(m_unk08, 8);
}

/** TournamentCompleteMessage::Use @ 0x823BC8C8 | size: 0x98 */
void TournamentCompleteMessage::Use() {
    nop_8240E6D0("**** REACHED THE END OF THE ROUND ROBIN TOURNAMENT ****");
    if (Field<bool>(g_pShell, 0x242) || pongnet::IsLoopInState8(false)) {
        Field<int32_t>(pongnet::GetMatchSettings(), 0x30) = 4;
    }
    PostEvent(0x3832, kEvent80, static_cast<int32_t>(m_unk08));
}

/** ForfeitMatchMessage::Read @ 0x823BDC30 | size: 0x6C */
void ForfeitMatchMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadBytes(&m_matchIndex, sizeof(m_matchIndex));
    buffer.ReadBytes(&m_spectatorIndex, sizeof(m_spectatorIndex));
}

/** ForfeitMatchMessage::Write @ 0x823BDCA0 | size: 0x60 */
void ForfeitMatchMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendBytes(&m_matchIndex, sizeof(m_matchIndex));
    buffer.AppendBytes(&m_spectatorIndex, sizeof(m_spectatorIndex));
}

/** TerminateRallyMessage::Use @ 0x823BDDD8 | size: 0x78 */
void TerminateRallyMessage::Use() {
    void* coordinator = pongnet::GetNetworkCoordinator();
    if (pongnet::GetNetworkMode() != 0 || coordinator == nullptr) {
        return;
    }
    if (Field<int32_t>(coordinator, 0x0C) < 0x11 && Field<int32_t>(coordinator, 0x10) < 0x11) {
        Print();
        PostEvent(0x3849, kEvent40);
    }
}

/** PostPointExitMessage::Read @ 0x823BD010 | size: 0x74 */
void PostPointExitMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    m_unk08 = ReadBool(buffer);
}

/** PostPointExitMessage::Write @ 0x823BD088 | size: 0x4C */
void PostPointExitMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendBool(m_unk08);
}

/** PostPointExitMessage::Use @ 0x823BD0D8 | size: 0x50 */
void PostPointExitMessage::Use() {
    PostEvent(0x3830, kEvent40, static_cast<int32_t>(m_unk08));
}

/** ExitPostGameMessage::Use @ 0x823B98D0 | size: 0x14 */
void ExitPostGameMessage::Use() {
    PostEvent(0x382B, kEvent80);
}

/** TwoMinuteWarningMessage::Use @ 0x823BEFE0 | size: 0x74 */
void TwoMinuteWarningMessage::Use() {
    PostEvent(0x867, pongnet::EventTargetUnlessState8());
    if (!pongnet::IsLoopInState8(false)) {
        PostEvent(0x1807, kEvent40);
    }
}

/** RoundRobinDataMessage::Read @ 0x823BF480 | size: 0x5C */
void RoundRobinDataMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadBytes(&m_roundRobin, sizeof(m_roundRobin));
}

/** RoundRobinDataMessage::Write @ 0x823BF4E0 | size: 0x50 */
void RoundRobinDataMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendBytes(&m_roundRobin, sizeof(m_roundRobin));
}

// ── replay ───────────────────────────────────────────────────────────────────

/** EnteringReplayMessage::Use @ 0x823BD6B0 | size: 0x14 */
void EnteringReplayMessage::Use() {
    PostEvent(0x3848, kEvent40);
}

/** UserRequestReplayMessage::Read @ 0x823BC400 | size: 0x70 */
void UserRequestReplayMessage::Read(Buffer& buffer) {
    // The current time stays if the buffer is empty.
    m_time = pongnet::GetFrameTime();
    ReadTime(buffer);
}

/** SkipReplayMessage::Read @ 0x823BC400 | size: 0x70 */
void SkipReplayMessage::Read(Buffer& buffer) {
    // The current time stays if the buffer is empty.
    m_time = pongnet::GetFrameTime();
    ReadTime(buffer);
}

/** UserRequestReplayMessage::Use @ 0x823BC2C8 | size: 0x10 */
void UserRequestReplayMessage::Use() {
    game_CD78(GameData(), 1);
}

/** SkipReplayMessage::Use @ 0x823BC470 | size: 0x14 */
void SkipReplayMessage::Use() {
    PostEvent(0x381D, kEvent40);
}

/** ReplayEmoteMessage::Read @ 0x823BD3E0 | size: 0xAC */
void ReplayEmoteMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    m_unk09 = ReadBool(buffer);
    buffer.ReadS8(&m_unk08);
    m_unk0A = ReadBool(buffer);
}

/** ReplayEmoteMessage::Write @ 0x823BD490 | size: 0x6C */
void ReplayEmoteMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendBool(m_unk09);
    buffer.AppendSigned(m_unk08, 8);
    buffer.AppendBool(m_unk0A);
}

/** ReplayEmoteMessage::Use @ 0x823BD500 | size: 0x84 */
void ReplayEmoteMessage::Use() {
    void* emotes = g_pPostPointMgr;
    if (!Field<bool>(emotes, 0x18)) {
        Field<bool>(emotes, 0x10) = true;
        Field<bool>(emotes, 0x11) = m_unk09;
        Field<int32_t>(emotes, 0x14) = m_unk08;
        Field<bool>(emotes, 0x18) = false;
    }

    void* gameData = GameData();
    if (m_unk0A) {
        Field<bool>(gameData, 0x68CFC) = true;
    } else {
        Field<bool>(gameData, 0x68CFD) = false;
        Field<bool>(gameData, 0x68CFC) = false;
        Field<bool>(gameData, 0x68CFB) = false;
    }
    util_CE00(gameData);
}
