/**
 * pong_net_messages_match.hpp — match flow, score and data transfer messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original (32-bit vtable pointer).
 */
#pragma once

#include "game/network/pong_net_message.hpp"
#include "game/network/pong_net_round_robin_data.hpp"

// ── loading and state synchronisation ───────────────────────────────────────

/**
 * LoadDataQuery — vtable @ 0x8206FE9C
 * Has no content; the time is not sent.
 */
class LoadDataQuery final : public PooledNetMessage<LoadDataQuery, PongNetMessage, 2> {
public:
    static constexpr const char* kTypeName = "LoadDataQuery";

    void Read(Buffer&) override {}
    void Write(Buffer&) override {}
    void Use() override {}
};

/**
 * LoadDataQueryResponse — vtable @ 0x8206FEC4
 * The time is not sent.
 */
class LoadDataQueryResponse final
    : public PooledNetMessage<LoadDataQueryResponse, PongNetMessage, 2> {
public:
    static constexpr const char* kTypeName = "LoadDataQueryResponse";

    void Read(Buffer& buffer) override;     // @ 0x823BE498
    void Write(Buffer& buffer) override;    // @ 0x823BE4A0
    void Use() override;                    // @ 0x823BE4A8

    netMatchSetup m_setup;                  // +0x08
};

/**
 * LoadingStateRequestMessage — vtable @ 0x8206FA10
 * Has no content; the time is not sent.
 */
class LoadingStateRequestMessage final
    : public PooledNetMessage<LoadingStateRequestMessage, PongNetMessage, 4> {
public:
    static constexpr const char* kTypeName = "LoadingStateRequestMessage";

    void Read(Buffer&) override {}
    void Write(Buffer&) override {}
    void Use() override {}
};

/**
 * LoadingStateResponseMessage — vtable @ 0x8206FA38
 * The time is not sent.
 */
class LoadingStateResponseMessage final
    : public PooledNetMessage<LoadingStateResponseMessage, PongNetMessage, 4> {
public:
    static constexpr const char* kTypeName = "LoadingStateResponseMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BDAD8
    void Write(Buffer& buffer) override;    // @ 0x823BDAF0
    void Use() override {}

    uint16_t m_loadingState;                // +0x08  not initialised
};

/** StateSyncRequestMessage — vtable @ 0x8206F790 */
class StateSyncRequestMessage final
    : public PooledNetMessage<StateSyncRequestMessage, PongNetMessage, 2> {
public:
    static constexpr const char* kTypeName = "StateSyncRequestMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BA800
    void Write(Buffer& buffer) override;    // @ 0x823BA888
    void Use() override {}

    float    m_waitTime = 0.0f;             // +0x08
    int16_t  m_syncState = -1;              // +0x0C
    uint16_t m_pingMs = 0;                  // +0x0E  as in MatchTimeSyncRequestMessageEx
};

/** StateSyncMessage — vtable @ 0x8206F7B8 */
class StateSyncMessage final : public PooledNetMessage<StateSyncMessage, PongNetMessage, 2> {
public:
    static constexpr const char* kTypeName = "StateSyncMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BAA20
    void Write(Buffer& buffer) override;    // @ 0x823BAA98
    void Use() override {}

    float   m_waitTime;                     // +0x08  not initialised
    int16_t m_syncState = -1;               // +0x0C
};

/** MatchDataSyncMessage — vtable @ 0x8206F998 */
class MatchDataSyncMessage final : public TimeOnlyNetMessage<MatchDataSyncMessage, 2> {
public:
    static constexpr const char* kTypeName = "MatchDataSyncMessage";

    void Use() override {}
};

/** MatchDataSyncResponseMessage — vtable @ 0x8206F9C0 */
class MatchDataSyncResponseMessage final
    : public PooledNetMessage<MatchDataSyncResponseMessage, PongNetMessage, 2> {
public:
    static constexpr const char* kTypeName = "MatchDataSyncResponseMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BCBB0
    void Write(Buffer& buffer) override;    // @ 0x823BCC50
    void Use() override;                    // @ 0x823BCCC8

    int32_t       m_matchDataKind = 1;      // +0x08
    int32_t       m_logicState = -1;        // +0x0C
    netMatchState m_matchState;             // +0x10
    netDataBlock  m_data;                   // +0x7C
};

/** MatchDataMessage — vtable @ 0x8206FFB4 */
class MatchDataMessage final : public PooledNetMessage<MatchDataMessage, PongNetMessage, 2> {
public:
    static constexpr const char* kTypeName = "MatchDataMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BF248
    void Write(Buffer& buffer) override;    // @ 0x823BF2C8
    void Use() override {}

    bool          m_isHost;                 // +0x08  the sender is the host, not initialised
    netMatchState m_matchState;             // +0x0C
};

// ── data transfer ───────────────────────────────────────────────────────────

/** RequestDataMessage — vtable @ 0x8206FF8C */
class RequestDataMessage final : public PooledNetMessage<RequestDataMessage, PongNetMessage, 2> {
public:
    static constexpr const char* kTypeName = "RequestDataMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BC0F0
    void Write(Buffer& buffer) override;    // @ 0x823BC150
    void Use() override {}

    int32_t m_messageType;                  // +0x08  class wanted; sent as raw bytes, not initialised
};

/** DataRequestMessage — vtable @ 0x8206F7E0 */
class DataRequestMessage final : public PooledNetMessage<DataRequestMessage, PongNetMessage, 2> {
public:
    static constexpr const char* kTypeName = "DataRequestMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BABE0
    void Write(Buffer& buffer) override;    // @ 0x823BAE28
    void Use() override {}

    int16_t m_dataId = 0;                   // +0x08
};

/** DataRequestFailedMessage — vtable @ 0x8206FC1C */
class DataRequestFailedMessage final
    : public PooledNetMessage<DataRequestFailedMessage, PongNetMessage, 2> {
public:
    static constexpr const char* kTypeName = "DataRequestFailedMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BABE0
    void Write(Buffer& buffer) override;    // @ 0x823BAE28
    void Use() override {}

    int16_t m_dataId = 0;                   // +0x08
};

/** DataSendMessage — vtable @ 0x8206F808 */
class DataSendMessage final : public PooledNetMessage<DataSendMessage, PongNetMessage, 2> {
public:
    static constexpr const char* kTypeName = "DataSendMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BED20
    void Write(Buffer& buffer) override;    // @ 0x823BED90
    void Use() override {}

    netDataBlock m_data;                    // +0x08
};

/** MatchStatsMessage — vtable @ 0x8206FF3C */
class MatchStatsMessage final : public PooledNetMessage<MatchStatsMessage, PongNetMessage, 2> {
public:
    static constexpr const char* kTypeName = "MatchStatsMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BED20
    void Write(Buffer& buffer) override;    // @ 0x823BED90
    void Use() override;                    // @ 0x823BEDE0

    void SetFromLocalStats();               // @ 0x823BEBE0

    netDataBlock m_data;                    // +0x08
};

/**
 * InternalMessageRelay — vtable @ 0x8206FE74
 * Posts a game event on the receiving side. The time is not sent.
 */
class InternalMessageRelay final
    : public PooledNetMessage<InternalMessageRelay, PongNetMessage, 10> {
public:
    static constexpr const char* kTypeName = "InternalMessageRelay";

    void Read(Buffer& buffer) override;     // @ 0x823BE080
    void Write(Buffer& buffer) override;    // @ 0x823BE0D8
    void Use() override;                    // @ 0x823BE0E0

    netDataBlock m_event;                   // +0x08  the tag is the event id

    // Stores an event whose arguments are described by `format`.  @ 0x823BDF50
    void Set(int eventId, const char* format, int argumentCount, const void* arguments);
};

// ── score ───────────────────────────────────────────────────────────────────

/** PointDeclaredMessage — vtable @ 0x8206F9E8 */
class PointDeclaredMessage final
    : public PooledNetMessage<PointDeclaredMessage, PongNetMessage, 5> {
public:
    static constexpr const char* kTypeName = "PointDeclaredMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BD210
    void Write(Buffer& buffer) override;    // @ 0x823BD270
    void Use() override;                    // @ 0x823BD2C0

    uint16_t m_pointMessage = 0xFFFF;       // +0x08  argument of event 0x381F
};

/** ScoreMessage — vtable @ 0x8206FE24 */
class ScoreMessage final : public PooledNetMessage<ScoreMessage, PongNetMessage, 5> {
public:
    static constexpr const char* kTypeName = "ScoreMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BD7C8
    void Write(Buffer& buffer) override;    // @ 0x823BD820
    void Use() override;                    // @ 0x823BD8F0

    netScoreEvent m_event;                  // +0x08
    netCallback   m_onUse;                  // +0x18  not sent, so empty in a received message
};

/** Result of a tournament match. Sent as raw bytes. */
struct netMatchScore {
    enum Result : int32_t { kRunning = 0, kHomeWon = 1, kAwayWon = 2, kTie = 3 };

    int32_t m_match;                        // +0x00  number in netRoundRobinData, not initialised
    int32_t m_gameCount = 0;                // +0x04
    int32_t m_homePoints[8] = {};           // +0x08  in each game
    int32_t m_awayPoints[8] = {};           // +0x28
    int32_t m_homeGames = 0;                // +0x48  won
    int32_t m_awayGames = 0;                // +0x4C
    int16_t m_homePlayer = -1;              // +0x50
    int16_t m_awayPlayer = -1;              // +0x52
    int32_t m_result = kRunning;            // +0x54
};
static_assert(sizeof(netMatchScore) == 0x58, "wrong netMatchScore layout");

/** MatchScoreMessage — vtable @ 0x8206F970, constructor @ 0x823C7F80 */
class MatchScoreMessage final : public PooledNetMessage<MatchScoreMessage, PongNetMessage, 5> {
public:
    static constexpr const char* kTypeName = "MatchScoreMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BCE78
    void Write(Buffer& buffer) override;    // @ 0x823BCED8
    void Use() override {}

    netMatchScore m_score;                  // +0x08
};

// ── match flow ──────────────────────────────────────────────────────────────

/** LevelConfigMessage — vtable @ 0x8206F8D0 */
class LevelConfigMessage final : public PooledNetMessage<LevelConfigMessage, PongNetMessage, 4> {
public:
    static constexpr const char* kTypeName = "LevelConfigMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BC0F0
    void Write(Buffer& buffer) override;    // @ 0x823BC150
    void Use() override {}

    int32_t m_level;                        // +0x08  sent as raw bytes, not initialised
};

/** NextMatchMessage — vtable @ 0x8206F948 */
class NextMatchMessage final : public PooledNetMessage<NextMatchMessage, PongNetMessage, 1> {
public:
    static constexpr const char* kTypeName = "NextMatchMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BC648
    void Write(Buffer& buffer) override;    // @ 0x823BC6C8
    void Use() override {}

    // None of these is initialised. All are sent as raw bytes.
    int32_t m_match;                        // +0x08  number of the match in a tournament
    int32_t m_opponentIndex;                // +0x0C  in the first session
    bool    m_isSenderHost;                 // +0x10
};

/**
 * NextMatchSpectatorMessage — vtable @ 0x8206FD5C
 * The time is not sent.
 */
class NextMatchSpectatorMessage final
    : public PooledNetMessage<NextMatchSpectatorMessage, PongNetMessage, 1> {
public:
    static constexpr const char* kTypeName = "NextMatchSpectatorMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BC898
    void Write(Buffer& buffer) override;    // @ 0x823BC8B0
    void Use() override {}

    int8_t m_spectatorIndex = -1;           // +0x08
};

/**
 * TournamentCompleteMessage — vtable @ 0x8206FD84
 * The time is not sent.
 */
class TournamentCompleteMessage final
    : public PooledNetMessage<TournamentCompleteMessage, PongNetMessage, 2> {
public:
    static constexpr const char* kTypeName = "TournamentCompleteMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BC898
    void Write(Buffer& buffer) override;    // @ 0x823BC8B0
    void Use() override;                    // @ 0x823BC8C8

    int8_t m_winner = -1;                   // +0x08  argument of event 0x3832
};

/** ForfeitMatchMessage — vtable @ 0x8206FA60 */
class ForfeitMatchMessage final : public PooledNetMessage<ForfeitMatchMessage, PongNetMessage, 5> {
public:
    static constexpr const char* kTypeName = "ForfeitMatchMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BDC30
    void Write(Buffer& buffer) override;    // @ 0x823BDCA0
    void Use() override {}

    int32_t m_matchIndex = -1;              // +0x08  of the sender in the first session; sent as raw bytes
    int32_t m_spectatorIndex = -1;          // +0x0C  in the second session; sent as raw bytes
};

/** TerminateRallyMessage — vtable @ 0x8206FE4C */
class TerminateRallyMessage final : public TimeOnlyNetMessage<TerminateRallyMessage, 10> {
public:
    static constexpr const char* kTypeName = "TerminateRallyMessage";

    void Use() override;                    // @ 0x823BDDD8
};

/** PostPointExitMessage — vtable @ 0x8206FDAC */
class PostPointExitMessage final
    : public PooledNetMessage<PostPointExitMessage, PongNetMessage, 2> {
public:
    static constexpr const char* kTypeName = "PostPointExitMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BD010
    void Write(Buffer& buffer) override;    // @ 0x823BD088
    void Use() override;                    // @ 0x823BD0D8

    bool m_isSwipeWanted = false;           // +0x08  argument of event 0x3830
};

/** ExitPostGameMessage — vtable @ 0x8206FBF4 */
class ExitPostGameMessage final : public TimeOnlyNetMessage<ExitPostGameMessage, 2> {
public:
    static constexpr const char* kTypeName = "ExitPostGameMessage";

    void Use() override;                    // @ 0x823B98D0
};

/** TwoMinuteWarningMessage — vtable @ 0x8206FF64 */
class TwoMinuteWarningMessage final : public TimeOnlyNetMessage<TwoMinuteWarningMessage, 2> {
public:
    static constexpr const char* kTypeName = "TwoMinuteWarningMessage";

    void Use() override;                    // @ 0x823BEFE0
};

/** RoundRobinDataMessage — vtable @ 0x8206FFDC, destructor @ 0x823BF420 */
class RoundRobinDataMessage final
    : public PooledNetMessage<RoundRobinDataMessage, PongNetMessage, 1> {
public:
    static constexpr const char* kTypeName = "RoundRobinDataMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BF480
    void Write(Buffer& buffer) override;    // @ 0x823BF4E0
    void Use() override {}

    netRoundRobinData m_roundRobin;         // +0x08
};

// ── replay ──────────────────────────────────────────────────────────────────

/** EnteringReplayMessage — vtable @ 0x8206FDFC */
class EnteringReplayMessage final : public TimeOnlyNetMessage<EnteringReplayMessage, 2> {
public:
    static constexpr const char* kTypeName = "EnteringReplayMessage";

    void Use() override;                    // @ 0x823BD6B0
};

/** UserRequestReplayMessage — vtable @ 0x8206FD34 */
class UserRequestReplayMessage final : public TimeOnlyNetMessage<UserRequestReplayMessage, 2> {
public:
    static constexpr const char* kTypeName = "UserRequestReplayMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BC400
    void Use() override;                    // @ 0x823BC2C8
};

/** SkipReplayMessage — vtable @ 0x8206F8F8 */
class SkipReplayMessage final : public TimeOnlyNetMessage<SkipReplayMessage, 2> {
public:
    static constexpr const char* kTypeName = "SkipReplayMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BC400
    void Use() override;                    // @ 0x823BC470
};

/** ReplayEmoteMessage — vtable @ 0x8206FDD4 */
class ReplayEmoteMessage final : public PooledNetMessage<ReplayEmoteMessage, PongNetMessage, 5> {
public:
    static constexpr const char* kTypeName = "ReplayEmoteMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BD3E0
    void Write(Buffer& buffer) override;    // @ 0x823BD490
    void Use() override;                    // @ 0x823BD500

    int8_t m_player = -1;                   // +0x08  whose emotion is shown
    bool   m_isEmoteChosen = false;         // +0x09
    bool   m_isReplayChosen = false;        // +0x0A
};
