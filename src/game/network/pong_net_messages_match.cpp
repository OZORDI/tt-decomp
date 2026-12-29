/**
 * pong_net_messages_match.cpp — match flow, score and data transfer messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_messages_match.hpp"

#include <cstring>

#include "game/data/gd_game_data.hpp"
#include "game/camera/replay_data.hpp"
#include "game/data/gd_stats.hpp"
#include "game/data/gd_stats_mgr.hpp"
#include "game/match/gm_logic.hpp"
#include "game/match/match_score.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/match/post_point_mgr.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "rage/debug_log.h"
#include "game/match/event_targets.hpp"
#include "game/pong_shell.hpp"


namespace {

bool ReadBool(PongNetMessage::Buffer& buffer) {
    uint32_t bit = 0;
    buffer.ReadU32(&bit, 1);
    return bit != 0;
}

constexpr int kStatisticCount = 30;   // of gdStatsMatch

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
    ApplyMatchSetup(m_setup);
}

/** LoadingStateResponseMessage::Read @ 0x823BDAD8 | size: 0x14 */
void LoadingStateResponseMessage::Read(Buffer& buffer) {
    buffer.ReadU16(&m_loadingState, 16);
}

/** LoadingStateResponseMessage::Write @ 0x823BDAF0 | size: 0x14 */
void LoadingStateResponseMessage::Write(Buffer& buffer) {
    buffer.AppendUnsigned(m_loadingState, 16);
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
    buffer.ReadS32(&m_matchDataKind, 32);
    buffer.ReadS32(&m_logicState, 32);
    m_matchState.Read(buffer);
    m_data.Read(buffer);
}

/** MatchDataSyncResponseMessage::Write @ 0x823BCC50 | size: 0x78 */
void MatchDataSyncResponseMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendSigned(m_matchDataKind, 32);
    buffer.AppendSigned(m_logicState, 32);
    m_matchState.Write(buffer);
    m_data.Write(buffer);
}

/** MatchDataSyncResponseMessage::Use @ 0x823BCCC8 | size: 0xB0 */
void MatchDataSyncResponseMessage::Use() {
    MatchData* match = GetMatch();
    MatchStateOf(match) = m_matchState;
    if (!match->m_bNoMessages) {
        match->SendMessages();
    }
    if (GetNetworkMode() == 2 && GetGameLogic() != nullptr) {
        PostEvent(msgGame::kUpdateScoreCard, SendNowUnlessLoading());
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
    buffer.ReadS16(&m_dataId);
}

/** DataRequestMessage::Write @ 0x823BAE28 | size: 0x54 */
void DataRequestMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendSigned(m_dataId, 16);
}

/** DataRequestFailedMessage::Read @ 0x823BABE0 | size: 0x5C */
void DataRequestFailedMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadS16(&m_dataId);
}

/** DataRequestFailedMessage::Write @ 0x823BAE28 | size: 0x54 */
void DataRequestFailedMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendSigned(m_dataId, 16);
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
    m_time = GetFrameTime();
    m_data.m_tag = kStatisticCount;
    m_data.m_byteCount = 0;
    m_data.m_readPosition = -1;
    for (int player = 0; player < 2; ++player) {
        const gdStatsGroup* statistics = g_pStatsMgr->m_players[player].m_pMatch;
        for (int index = 0; index < kStatisticCount; ++index) {
            const gdStatValue* stat = statistics->GetValue(index);
            if (stat->m_type == gdStatValue::TYPE_FLOAT) {
                m_data.Append(stat->m_float);
            } else if (stat->m_type == gdStatValue::TYPE_INT) {
                m_data.Append(static_cast<int16_t>(stat->m_int));
            }
        }
    }
}

/** MatchStatsMessage::Use @ 0x823BEDE0 | size: 0xD4 */
void MatchStatsMessage::Use() {
    m_data.m_readPosition = 0;
    for (int player = 0; player < 2; ++player) {
        gdStatsGroup* statistics = g_pStatsMgr->m_players[player].m_pMatch;
        for (int index = 0; index < kStatisticCount; ++index) {
            gdStatValue* stat = statistics->GetValue(index);
            if (stat->m_type == gdStatValue::TYPE_FLOAT) {
                stat->ApplyFloat(m_data.Take<float>(), gdStatValue::OP_SET);
            } else if (stat->m_type == gdStatValue::TYPE_INT) {
                stat->ApplyInt(m_data.Take<int16_t>(), gdStatValue::OP_SET);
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
 * An event with more than four arguments is dropped, as in the original. Every
 * argument is a word of the event as it stands, also that of the letter 'f', so
 * all go to PostGameMessagef as 'i'. The original hands on the letters of the
 * message; its PostGameMessagef takes a word for 'f' as well.
 */
void InternalMessageRelay::Use() {
    constexpr int kMaxArguments = 4;

#if !TT_PLATFORM_XBOX360
    // The game passes on only these two. Any other event would do here what it does in the own game.
    if (m_event.m_tag != msgAudio::kNetHeckleCallout && m_event.m_tag != msgAudio::kNetBoredomCallout) {
        return;
    }
#endif
    m_event.m_readPosition = 0;
    const int length = m_event.Take<uint16_t>();
    const auto* letters = reinterpret_cast<const char*>(m_event.m_data + m_event.m_readPosition);
    m_event.m_readPosition = static_cast<int16_t>(m_event.m_readPosition + length);

    const int targets = SendNowUnlessLoading();
    if (length <= kMaxArguments) {
        char format[kMaxArguments + 1] = {};
        int32_t words[kMaxArguments] = {};
        for (int i = 0; i < length; ++i) {
#if TT_PLATFORM_XBOX360
            format[i] = letters[i] == 'f' ? 'i' : letters[i];
#else
            format[i] = 'i';    // the words are no strings
#endif
            words[i] = m_event.Take<int32_t>();
        }
        const auto eventId = static_cast<uint16_t>(m_event.m_tag);
        switch (length) {
        case 0: PostGameMessage(eventId, targets, 0, nullptr); break;
        case 1: PostGameMessagef(eventId, targets, format, words[0]); break;
        case 2: PostGameMessagef(eventId, targets, format, words[0], words[1]); break;
        case 3: PostGameMessagef(eventId, targets, format, words[0], words[1], words[2]); break;
        default: PostGameMessagef(eventId, targets, format, words[0], words[1], words[2], words[3]); break;
        }
    }
    m_event.m_readPosition = -1;
}

// ── score ────────────────────────────────────────────────────────────────────

/** PointDeclaredMessage::Read @ 0x823BD210 | size: 0x5C */
void PointDeclaredMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadU16(&m_pointMessage, 16);
}

/** PointDeclaredMessage::Write @ 0x823BD270 | size: 0x50 */
void PointDeclaredMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendUnsigned(m_pointMessage, 16);
}

/** PointDeclaredMessage::Use @ 0x823BD2C0 | size: 0x34 */
void PointDeclaredMessage::Use() {
    PostGameMessagef(msgNet::kPointDeclaredReceived, kEventSendNow, "i", m_pointMessage);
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
    buffer.ReadS8(&m_spectatorIndex);
}

/** NextMatchSpectatorMessage::Write @ 0x823BC8B0 | size: 0x18 */
void NextMatchSpectatorMessage::Write(Buffer& buffer) {
    buffer.AppendSigned(m_spectatorIndex, 8);
}

/** TournamentCompleteMessage::Read @ 0x823BC898 | size: 0x14 */
void TournamentCompleteMessage::Read(Buffer& buffer) {
    buffer.ReadS8(&m_winner);
}

/** TournamentCompleteMessage::Write @ 0x823BC8B0 | size: 0x18 */
void TournamentCompleteMessage::Write(Buffer& buffer) {
    buffer.AppendSigned(m_winner, 8);
}

/** TournamentCompleteMessage::Use @ 0x823BC8C8 | size: 0x98 */
void TournamentCompleteMessage::Use() {
    rage_DebugLog("**** REACHED THE END OF THE ROUND ROBIN TOURNAMENT ****");
    if (g_pShell->m_bInMatch || IsGameLoading(false)) {
        GetMatchSettings()->m_quitReason = 4;
    }
    PostEvent(msgNet::kTourneyFinished, kEventToEveryone, static_cast<int32_t>(m_winner));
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
    const gmLogic* logic = GetGameLogic();
    if (GetNetworkMode() != 0 || logic == nullptr) {
        return;
    }
    if (logic->m_currentState < 0x11 && logic->m_requestedState < 0x11) {
        Print();
        PostEvent(msgNet::kTerminateRally, kEventSendNow);
    }
}

/** PostPointExitMessage::Read @ 0x823BD010 | size: 0x74 */
void PostPointExitMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    m_isSwipeWanted = ReadBool(buffer);
}

/** PostPointExitMessage::Write @ 0x823BD088 | size: 0x4C */
void PostPointExitMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendBool(m_isSwipeWanted);
}

/** PostPointExitMessage::Use @ 0x823BD0D8 | size: 0x50 */
void PostPointExitMessage::Use() {
    PostEvent(msgNet::kExitingPostPoint, kEventSendNow, static_cast<int32_t>(m_isSwipeWanted));
}

/** ExitPostGameMessage::Use @ 0x823B98D0 | size: 0x14 */
void ExitPostGameMessage::Use() {
    PostEvent(msgNet::kSpectatorPostGameUIEnd, kEventToEveryone);
}

/** TwoMinuteWarningMessage::Use @ 0x823BEFE0 | size: 0x74 */
void TwoMinuteWarningMessage::Use() {
    PostEvent(msgGame::kTwoMinuteWarning, SendNowUnlessLoading());
    if (!IsGameLoading(false)) {
        PostEvent(msgAudio::kTimerWarning, kEventSendNow);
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
    PostEvent(msgNet::kSpecHostExitingPostPointCS, kEventSendNow);
}

/** UserRequestReplayMessage::Read @ 0x823BC400 | size: 0x70 */
void UserRequestReplayMessage::Read(Buffer& buffer) {
    // Stays if the buffer is empty; the original then takes what is left in a local.
    m_time = GetFrameTime();
    ReadTime(buffer);
}

/** SkipReplayMessage::Read @ 0x823BC400 | size: 0x70 */
void SkipReplayMessage::Read(Buffer& buffer) {
    // Stays if the buffer is empty; the original then takes what is left in a local.
    m_time = GetFrameTime();
    ReadTime(buffer);
}

/** UserRequestReplayMessage::Use @ 0x823BC2C8 | size: 0x10 */
void UserRequestReplayMessage::Use() {
    g_pReplayMgr->RequestReplay(1);
}

/** SkipReplayMessage::Use @ 0x823BC470 | size: 0x14 */
void SkipReplayMessage::Use() {
    PostEvent(msgNet::kSkipReplay, kEventSendNow);
}

/** ReplayEmoteMessage::Read @ 0x823BD3E0 | size: 0xAC */
void ReplayEmoteMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    m_isEmoteChosen = ReadBool(buffer);
    buffer.ReadS8(&m_player);
    m_isReplayChosen = ReadBool(buffer);
}

/** ReplayEmoteMessage::Write @ 0x823BD490 | size: 0x6C */
void ReplayEmoteMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendBool(m_isEmoteChosen);
    buffer.AppendSigned(m_player, 8);
    buffer.AppendBool(m_isReplayChosen);
}

/** ReplayEmoteMessage::Use @ 0x823BD500 | size: 0x84 */
void ReplayEmoteMessage::Use() {
    g_pPostPointMgr->m_emote.Set(m_isEmoteChosen, m_player);

    auto* replays = g_pReplayMgr;
    if (m_isReplayChosen) {
        replays->m_isReplayDue = true;
    } else {
        replays->m_isReplayRequested = false;
        replays->m_isReplayDue = false;
        replays->m_isWholeReplayRequested = false;
    }
    replays->UpdateReplayDecision();
}
