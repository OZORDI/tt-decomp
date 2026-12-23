/**
 * pong_net_message_data.hpp — structures carried by network messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original. None of these structures
 * contains a pointer, so they have the same layout on every platform.
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "game/network/net_io_bit_buffer.hpp"
#include "game/network/pong_network_io.hpp"
#include "rage/net_callback.hpp"

/**
 * State of the ball at the moment of a hit, 0xC0 bytes with padding.
 * The fields are declared in pong_network_io.hpp. Their names in the original
 * are known from the debug output, see Print().
 */
struct alignas(16) netBallHitData : netBallHitState {
    static constexpr uint16_t kUpdateCountMask = 0x07FF;
    static constexpr uint16_t kIsServe = kHasExtraVectors;   // 0x1000
    static constexpr uint16_t kIsFinalized = 0x8000;

    // Leaves m_vec10, m_unk20, m_vec40 and m_unk78 uninitialised.
    netBallHitData();                                // @ 0x821D5128

    uint16_t RallyCount() const { return m_unkB0; }
    int16_t  ServesThisGame() const { return m_unkB2; }
    uint8_t  GameCount() const { return m_unkB4; }
    uint16_t UpdateCount() const { return m_flags & kUpdateCountMask; }
    bool     IsServe() const { return (m_flags & kIsServe) != 0; }
    bool     IsFinalized() const { return (m_flags & kIsFinalized) != 0; }

    void Print() const;                              // @ 0x821D5AD8
    void Read(rage::netBitBuffer& buffer) { ReadBallHitDataFromNetwork(this, &buffer); }
    void Write(rage::netBitBuffer& buffer) const {
        WriteBallHitDataToNetwork(const_cast<netBallHitData*>(this), &buffer);
    }
};
static_assert(sizeof(netBallHitData) == 0xC0, "wrong netBallHitData layout");

/**
 * Last hit of one player, 0x1A0 bytes. The two records are at 0x8261A3D0,
 * indexed by the player index. The parts without a name are not used by the
 * network messages.
 */
struct alignas(16) netPlayerHitRecord {
    uint8_t m_unk000[0x40];          // +0x000
    netBallHitData m_hit;            // +0x040
    int32_t m_unk100;                // +0x100  set to 2 when a remote hit is final
    bool    m_isLocked;              // +0x104
    bool    m_isLockingEnabled;      // +0x105
    uint8_t m_unk106[0x9A];          // +0x106

    // Unlocks the record, replaces the hit and locks the record again.
    void SetHit(const netBallHitData& hit);          // @ 0x82287040
};
static_assert(sizeof(netPlayerHitRecord) == 0x1A0, "wrong netPlayerHitRecord layout");

/** Clock value split into whole and fractional seconds. */
struct netClockTime {
    int32_t m_seconds = 0;       // +0x00
    float   m_fraction = 0.0f;   // +0x04

    netClockTime() = default;
    netClockTime(int32_t seconds, float fraction) : m_seconds(seconds), m_fraction(fraction) {}

    void  Add(float seconds);                       // @ 0x823CEA38
    float ToSeconds() const { return static_cast<float>(m_seconds) + m_fraction; }

    void Read(rage::netBitBuffer& buffer);          // @ 0x823CEA98
    void Write(rage::netBitBuffer& buffer) const;   // inlined in the original
};

/** Tagged block of bytes with a read position. */
struct netDataBlock {
    static constexpr int kMaxBytes = 0x1F8;

    int16_t m_tag = 0;             // +0x000  event id in InternalMessageRelay
    int16_t m_byteCount = 0;       // +0x002
    uint8_t m_data[kMaxBytes];     // +0x004
    int16_t m_readPosition = -1;   // +0x1FC  -1 when nobody is reading

    void Read(rage::netBitBuffer& buffer);          // inlined in the original
    void Write(rage::netBitBuffer& buffer) const;   // @ 0x82390598

    void Clear() {
        m_tag = 0;
        m_byteCount = 0;
        m_readPosition = -1;
    }

    // Access to the bytes, also inlined in the original. The bytes keep the order
    // of the machine; the original has no other kind of machine to talk to.
    void AppendBytes(const void* bytes, int16_t count) {
        if (count > 0) {
            std::memcpy(m_data + m_byteCount, bytes, static_cast<size_t>(count));
        }
        m_byteCount = static_cast<int16_t>(m_byteCount + count);
    }
    template <class T>
    void Append(const T& value) {
        AppendBytes(&value, sizeof(value));
    }
    template <class T>
    T Take() {
        T value;
        std::memcpy(&value, m_data + m_readPosition, sizeof(value));
        m_readPosition = static_cast<int16_t>(m_readPosition + static_cast<int16_t>(sizeof(value)));
        return value;
    }
};
static_assert(sizeof(netDataBlock) == 0x1FE, "wrong netDataBlock layout");

/** Gamer identity: 16-byte handle or name, then a 64-bit id. */
struct netGamerId {
    char     m_name[16];     // +0x00  only the first byte is cleared
    uint64_t m_id = 0;       // +0x10

    netGamerId() { m_name[0] = '\0'; }
};
static_assert(sizeof(netGamerId) == 0x18, "wrong netGamerId layout");

/** Characters and level of a match, as sent to spectators. */
struct netMatchSetup {
    // The debug output prints both values of a player as "characters <%d,%d>".
    struct Player {
        int8_t m_character = -1;   // +0x00
        int8_t m_unk01;            // +0x01  not initialised
    };

    Player m_players[2];        // +0x00
    int8_t m_level = -1;        // +0x04
    int8_t m_unk05 = -1;        // +0x05
    bool   m_isHost = false;    // +0x06  "host" or "peer" in the debug output

    void Read(rage::netBitBuffer& buffer);          // @ 0x82390748
    void Write(rage::netBitBuffer& buffer) const;   // @ 0x82390808
};

/**
 * Match state copied into the match object (0x825EAB2C, at +4) when a client
 * joins late. All 32-bit values are sent as signed bytes unless noted.
 */
struct netMatchState {
    int32_t m_points[2] = {};    // +0x00  of each player in this game
    int32_t m_unk08 = 0;         // +0x08
    int32_t m_unk0C = 0;         // +0x0C
    int32_t m_servesThisGame = -1;   // +0x10  sent as 16 bits; see ServeFaultMessage
    int32_t m_unk14 = 0;         // +0x14
    int32_t m_games[2] = {};     // +0x18  won by each player
    int32_t m_unk20[8] = {};     // +0x20
    int32_t m_unk40[8] = {};     // +0x40
    bool    m_unk60 = false;     // +0x60
    bool    m_unk61 = false;     // +0x61
    bool    m_unk62 = false;     // +0x62
    int32_t m_unk64 = -1;        // +0x64
    bool    m_unk68 = false;     // +0x68

    void Read(rage::netBitBuffer& buffer);          // @ 0x82100640
    void Write(rage::netBitBuffer& buffer) const;   // @ 0x82100860
};
static_assert(sizeof(netMatchState) == 0x6C, "wrong netMatchState layout");

/** Body of ScoreMessage. */
struct netScoreEvent {
    int32_t m_unk00 = -1;       // +0x00
    uint8_t m_unk04 = 0xFF;     // +0x04
    uint8_t m_unk05 = 0;        // +0x05
    uint8_t m_unk06 = 0;        // +0x06
    bool    m_unk07 = false;    // +0x07
    bool    m_unk08 = false;    // +0x08
    bool    m_unk09 = false;    // +0x09
    bool    m_unk0A = false;    // +0x0A
    int8_t  m_unk0B = -1;       // +0x0B
    float   m_unk0C = 0.0f;     // +0x0C

    void Read(rage::netBitBuffer& buffer);          // @ 0x82390608
    void Write(rage::netBitBuffer& buffer) const;   // inlined in the original
};
static_assert(sizeof(netScoreEvent) == 0x10, "wrong netScoreEvent layout");

/** One entry of the gamer cache. */
struct netCachedPlayer {
    netGamerId m_gamer;          // +0x00
    char       m_name[16];       // +0x18  only the first byte is cleared
    int32_t    m_unk28 = -1;     // +0x28
    int32_t    m_unk2C = -1;     // +0x2C
    int32_t    m_unk30 = -1;     // +0x30

    netCachedPlayer() { m_name[0] = '\0'; }

    // Copies at most 15 characters of the name.  @ 0x823B3F08
    void Set(const netGamerId& gamer, const char* name, int32_t unk28, int32_t unk2C, int32_t unk30);
};
static_assert(sizeof(netCachedPlayer) == 0x38, "wrong netCachedPlayer layout");

struct netPlayerCache {
    static constexpr int kMaxPlayers = 8;

    netCachedPlayer m_players[kMaxPlayers];   // +0x000
    int32_t         m_playerCount = 0;        // +0x1C0

    void Read(rage::netBitBuffer& buffer);          // inlined in the original
    void Write(rage::netBitBuffer& buffer) const;   // inlined in the original
};

/**
 * Schedule and results of a round robin tournament of up to eight players, 0x3B0 bytes.
 * The fields without a name are only known from the values they start with.
 */
struct netRoundRobinData {
    static constexpr int kPlayerCount = 8;
    static constexpr int kRoundCount = 7;
    static constexpr int kMatchesPerRound = kPlayerCount / 2;
    static constexpr int kMatchCount = kRoundCount * kMatchesPerRound;
    static constexpr int kGamesPerMatch = 8;

    struct Match {
        Match();                            // @ 0x822110F8

        /** The points of a player in all games. @ 0x82211200 */
        void GetScores(int player, int32_t (&scores)[kGamesPerMatch]) const;
        /** The games before the first one without points. @ 0x82211298 */
        int GetGameCount() const;
        /** Position of a player in the arrays, -1 if he is not in this match. */
        int FindSide(int player) const {
            for (int side = 0; side < 2; ++side) {
                if (m_players[side] == player) {
                    return side;
                }
            }
            return -1;
        }

        char    m_label[4];                 // +0x00  "round-match", for example "2-1"
        int8_t  m_index;                    // +0x04  0..27, -1 when unused
        int8_t  m_players[2];               // +0x05  -1 = nobody yet
        int8_t  m_scores[2][kGamesPerMatch];    // +0x07
        int8_t  m_gamesWon[2];              // +0x17
        uint8_t m_unk19[2];                 // +0x19
        uint8_t m_unk1B[2];                 // +0x1B
        uint8_t m_flags;                    // +0x1D  only bits 6 and 7 are cleared at first; bit 7: the result is final
    };
    struct Player {
        void Reset(int8_t index);

        int8_t  m_index;                    // +0x00  0..7, -1 when unused
        int8_t  m_unk01;                    // +0x01
        int8_t  m_rank;                     // +0x02  0 = first, -1 at the start
        uint8_t m_wins;                     // +0x03
        uint8_t m_losses;                   // +0x04
        uint8_t m_ties;                     // +0x05
        uint8_t m_unk06[3];                 // +0x06
        uint8_t m_flags;                    // +0x09  only bit 7 is cleared at first
    };

    netRoundRobinData();                    // @ 0x8220FC20
    ~netRoundRobinData();                   // @ 0x822100E0
    int32_t GetWinner() const;              // @ 0x82210E48  index of the winner, -1 for a tie or before the end

    /** Null if there is no such player. */
    const Player* FindPlayer(int index) const {
        for (int i = 0; i < m_playerCount; ++i) {
            if (m_players[i].m_index == index) {
                return &m_players[i];
            }
        }
        return nullptr;
    }

    Match   m_matches[kMatchCount];         // +0x000
    Player  m_players[kPlayerCount];        // +0x348
    int32_t m_playerCount = 4;              // +0x398
    int32_t m_roundCount = -1;              // +0x39C
    int32_t m_matchesPerRound = -1;         // +0x3A0  of this tournament
    int32_t m_currentRound = -1;            // +0x3A4
    bool    m_isOver;                       // +0x3A8  not initialised; set when the last round is over
    uint8_t m_unk3A9[3];                    // +0x3A9  not initialised
    int32_t m_unk3AC = 9;                   // +0x3AC
};
static_assert(sizeof(netRoundRobinData) == 0x3B0, "wrong netRoundRobinData layout");
