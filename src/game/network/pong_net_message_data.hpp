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
#include "rage/network/rl_gamer_id.hpp"

/**
 * State of the ball at the moment of a hit, 0xC0 bytes with padding.
 * The fields are declared in pong_network_io.hpp. Their names in the original
 * are known from the debug output, see Print().
 */
struct alignas(16) netBallHitData : netBallHitState {
    static constexpr uint16_t kUpdateCountMask = 0x07FF;
    static constexpr uint16_t kIsServe = kHasExtraVectors;   // 0x1000
    static constexpr uint16_t kIsFinalized = 0x8000;

    // Leaves m_worldTargetPos, m_kickPitchOffset, m_spinNetworkingValue and m_serveMeterValue uninitialised.
    netBallHitData();                                // @ 0x821D5128
    netBallHitData(const netBallHitData&) = default;
    /** Copies the fields without the padding, and three components of m_qualityAndForces. */
    netBallHitData& operator=(const netBallHitData& other);     // @ 0x821E6470

    uint16_t RallyCount() const { return m_rallyCount; }
    int16_t  ServesThisGame() const { return m_servesThisGame; }
    uint8_t  GameCount() const { return m_gameCount; }
    uint16_t UpdateCount() const { return m_flags & kUpdateCountMask; }
    bool     IsServe() const { return (m_flags & kIsServe) != 0; }
    bool     IsFinalized() const { return (m_flags & kIsFinalized) != 0; }

    void Print() const;                              // @ 0x821D5AD8
    void Read(rage::datBitBuffer& buffer) { ReadBallHitDataFromNetwork(this, &buffer); }
    void Write(rage::datBitBuffer& buffer) const {
        WriteBallHitDataToNetwork(const_cast<netBallHitData*>(this), &buffer);
    }
};
static_assert(sizeof(netBallHitData) == 0xC0, "wrong netBallHitData layout");

extern const char* const kHitZoneNames[19];      // @ 0x825C7620  by hit zone
extern const char* const kSwingTypeNames[12];    // @ 0x825C766C  by swing type

/**
 * Last hit of one player, 0x1A0 bytes. The two records are at 0x8261A3D0,
 * indexed by the player index. The parts without a name are not used by the
 * network messages.
 */
struct alignas(16) netPlayerHitRecord {
    uint8_t m_skippedBeforeHit[0x30 + 4 * sizeof(void*)];  // +0x000  with the links of the node of pongBallHitData
    netBallHitData m_hit;            // +0x040
    int32_t m_swingState;            // +0x100  set to 2 when a remote hit is final
    bool    m_isLocked;              // +0x104
    bool    m_isLockingEnabled;      // +0x105
    uint8_t m_skippedAfterLock[0x5E];  // +0x106
    float   m_hitElapsedTime;        // +0x164  as in pongBallHitData, which starts at +0x30
    uint8_t m_skippedAfterTime[0x1A];       // +0x168
    uint8_t m_isFocusShot;           // +0x182  as in pongBallHitData
    uint8_t m_skippedAfterFocusShot[0x1D];  // +0x183

    // Unlocks the record, replaces the hit and locks the record again.
    void SetHit(const netBallHitData& hit);          // @ 0x82287040
    /**
     * Takes a hit that the other machine has sent and moves the ball accordingly, within `mergeTime` seconds
     * if `isBlended` is set. False if the hit is known or if the ball could not be launched. The name is
     * ours. pong_ball_predict.cpp @ 0x82282A50
     */
    bool MergeHit(float mergeTime, const netBallHitData& hit, bool isBlended);
};
static_assert(sizeof(void*) != 4 || sizeof(netPlayerHitRecord) == 0x1A0, "wrong netPlayerHitRecord layout");

/** Clock value split into whole and fractional seconds. */
struct netClockTime {
    int32_t m_seconds = 0;       // +0x00
    float   m_fraction = 0.0f;   // +0x04

    netClockTime() = default;
    netClockTime(int32_t seconds, float fraction) : m_seconds(seconds), m_fraction(fraction) {}

    /** Adds seconds; the whole ones move from the fraction to m_seconds. */
    void  Add(float seconds);                       // @ 0x823CEA38
    float ToSeconds() const { return static_cast<float>(m_seconds) + m_fraction; }

    void Read(rage::datBitBuffer& buffer);          // @ 0x823CEA98
    void Write(rage::datBitBuffer& buffer) const;   // inlined in the original

private:
    /** Gives both parts the same sign. */
    void Normalize();                               // @ 0x823CEAF8
};

/** Tagged block of bytes with a read position. */
struct netDataBlock {
    static constexpr int kMaxBytes = 0x1F8;

    int16_t m_tag = 0;             // +0x000  event id in InternalMessageRelay
    int16_t m_byteCount = 0;       // +0x002
    uint8_t m_data[kMaxBytes];     // +0x004
    int16_t m_readPosition = -1;   // +0x1FC  -1 when nobody is reading

    void Read(rage::datBitBuffer& buffer);          // inlined in the original
    void Write(rage::datBitBuffer& buffer) const;   // @ 0x82390598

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

/** Characters and level of a match, as sent to spectators. */
struct netMatchSetup {
    // The debug output prints both values of a player as "characters <%d,%d>".
    struct Player {
        int8_t m_character = -1;   // +0x00
        int8_t m_variation;        // +0x01  not initialised
    };

    Player m_players[2];        // +0x00
    int8_t m_level = -1;        // +0x04
    int8_t m_loadingState = -1;  // +0x05
    bool   m_isHost = false;    // +0x06  "host" or "peer" in the debug output

    void Read(rage::datBitBuffer& buffer);          // @ 0x82390748
    void Write(rage::datBitBuffer& buffer) const;   // @ 0x82390808
};

/**
 * Match state copied into the match object (0x825EAB2C, at +4) when a client
 * joins late. All 32-bit values are sent as signed bytes unless noted.
 */
struct netMatchState {
    int32_t m_points[2] = {};    // +0x00  of each player in this game
    int32_t m_totalPointsA = 0;  // +0x08
    int32_t m_totalPointsB = 0;  // +0x0C
    int32_t m_servesThisGame = -1;   // +0x10  sent as 16 bits; see ServeFaultMessage
    int32_t m_rallyCount = 0;    // +0x14
    int32_t m_games[2] = {};     // +0x18  won by each player
    int32_t m_gamePointsA[8] = {};  // +0x20
    int32_t m_gamePointsB[8] = {};  // +0x40
    bool    m_isForfeited = false;  // +0x60
    bool    m_isConnectionLost = false;  // +0x61
    bool    m_isTimeExpired = false;  // +0x62
    int32_t m_matchWinner = -1;  // +0x64
    bool    m_isPointOver = false;  // +0x68

    void Read(rage::datBitBuffer& buffer);          // @ 0x82100640
    void Write(rage::datBitBuffer& buffer) const;   // @ 0x82100860
};
static_assert(sizeof(netMatchState) == 0x6C, "wrong netMatchState layout");

/** Body of ScoreMessage: how a point has ended, for the spectators. */
struct netScoreEvent {
    int32_t m_reservedAtStart = -1;     // +0x00  sent, purpose unknown
    uint8_t m_pointWinner = 0xFF;       // +0x04  0xFF = nobody
    uint8_t m_points[2] = {};           // +0x05
    bool    m_isTimeExpired = false;    // +0x07
    bool    m_isLet = false;            // +0x08
    bool    m_isReplayChosen = false;   // +0x09
    bool    m_isEmoteChosen = false;    // +0x0A
    int8_t  m_emotePlayer = -1;         // +0x0B
    float   m_postPointDelay = 0.0f;    // +0x0C

    void Read(rage::datBitBuffer& buffer);          // @ 0x82390608
    void Write(rage::datBitBuffer& buffer) const;   // inlined in the original
};
static_assert(sizeof(netScoreEvent) == 0x10, "wrong netScoreEvent layout");

/** One entry of the gamer cache. */
struct netCachedPlayer {
    netGamerId m_gamer;          // +0x00
    char       m_name[16];       // +0x18  only the first byte is cleared
    int32_t    m_sessionPlayer = -1;  // +0x28  number in a session, compared in 0x823B2810
    int32_t    m_character = -1; // +0x2C
    int32_t    m_variation = -1; // +0x30  outfit of the character

    netCachedPlayer() { m_name[0] = '\0'; }

    // Copies at most 15 characters of the name.  @ 0x823B3F08
    void Set(const netGamerId& gamer, const char* name, int32_t sessionPlayer, int32_t character, int32_t variation);
};
static_assert(sizeof(netCachedPlayer) == 0x38, "wrong netCachedPlayer layout");

struct netPlayerCache {
    static constexpr int kMaxPlayers = 8;

    netCachedPlayer m_players[kMaxPlayers];   // +0x000
    int32_t         m_playerCount = 0;        // +0x1C0

    netPlayerCache() = default;                     // @ 0x823B35E0
    void Clear() { m_playerCount = 0; }             // inlined in the original
    void Read(rage::datBitBuffer& buffer);          // inlined in the original
    void Write(rage::datBitBuffer& buffer) const;   // inlined in the original
    void CopyFrom(const netPlayerCache& other);     // @ 0x823B3540
    /** The player with this id, null without one. @ 0x822F97B8 */
    const netCachedPlayer* Find(const char* gamerId) const;
};

bool netBallHitData_IsEqual(const netBallHitData* first, const netBallHitData* second);   // @ 0x821D5290
