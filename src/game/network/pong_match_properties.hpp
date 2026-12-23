/**
 * pong_match_properties.hpp — what Xbox Live knows about a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>

#pragma pack(push, 1)

/**
 * What the lists below have in common. They have the form of rage::rlSchema and of xam_utils.c: a number of
 * entries, a bit for each entry that has a value, and the entries without gaps.
 */
struct pongMatchValues {
    enum Id : uint32_t {
        CONTEXT_GAMES_PER_MATCH = 0x00000004,
        CONTEXT_GAME_TYPE = 0x800A,     // X_CONTEXT_GAME_TYPE
        CONTEXT_GAME_MODE = 0x800B,     // X_CONTEXT_GAME_MODE
        PROPERTY_POINTS_PER_GAME = 0x10000007,
        PROPERTY_VERSION = 0x10000008,
        PROPERTY_MAX_PLAYERS = 0x10000009,
        PROPERTY_PRIVATE_SLOTS = 0x1000000A,
        PROPERTY_POINTS_PER_SERVE = 0x10000013,
        PROPERTY_IS_SPECTATOR = 0x10000014,
        PROPERTY_HOST_ID = 0x20000015,
        PROPERTY_SPECTATORS = 0x10000016,
        PROPERTY_ROUND_TIME = 0x1000001E,
    };
    enum Type : uint8_t { TYPE_CONTEXT = 0, TYPE_INT32 = 1, TYPE_INT64 = 2 };
    enum GameType : int32_t { GAME_TYPE_RANKED = 0, GAME_TYPE_STANDARD = 1 };
    enum GameMode : int32_t { GAME_MODE_TOURNAMENT = 0, GAME_MODE_EXHIBITION = 1 };
    enum GamesPerMatch : int32_t { GAMES_2_OF_3 = 0, GAMES_3_OF_5 = 1, GAMES_1_OF_1 = 2, GAMES_3 = 3 };

    template <class T> struct Entry {
        uint32_t m_id;
        uint8_t m_type;
        T m_value;

        void Init(uint32_t id, Type type) {
            m_id = id;
            m_type = type;
        }
    };

    int32_t m_count = 0;                    // +0x00
    uint64_t m_filledMask = 0;              // +0x04  a bit for each entry

    /** `field` is the position of the entry in the list. */
    template <class T, class U> void Set(Entry<T>& entry, int field, U value) {
        entry.m_value = static_cast<T>(value);
        m_filledMask |= uint64_t{1} << field;
    }
    /** The entry has no value any more. In a search it does not matter then. */
    void Clear(int field) { m_filledMask &= ~(uint64_t{1} << field); }
};

/** The contexts and properties of a match. 0x100 bytes. */
struct pongMatchProperties : pongMatchValues {
    enum Field {
        FIELD_GAME_TYPE,
        FIELD_GAME_MODE,
        FIELD_POINTS_PER_GAME,
        FIELD_GAMES_PER_MATCH,
        FIELD_VERSION,
        FIELD_MAX_PLAYERS,
        FIELD_PRIVATE_SLOTS,
        FIELD_POINTS_PER_SERVE,
        FIELD_IS_SPECTATOR,
        FIELD_HOST_ID,
        FIELD_SPECTATORS,
        FIELD_ROUND_TIME,
        FIELD_COUNT,
    };

    /** Sets the kind of every entry but no values; none counts as filled in. @ 0x823049B0 */
    pongMatchProperties();

    Entry<int32_t> m_gameType;              // +0x0C  a GameType
    Entry<int32_t> m_gameMode;              // +0x15  a GameMode
    Entry<int32_t> m_pointsPerGame;         // +0x1E
    Entry<int32_t> m_gamesPerMatch;         // +0x27  a GamesPerMatch
    Entry<int32_t> m_version;               // +0x30  see GetNetworkVersion
    Entry<int32_t> m_maxPlayers;            // +0x39
    Entry<int32_t> m_privateSlots;          // +0x42
    Entry<int32_t> m_pointsPerServe;        // +0x4B
    Entry<int32_t> m_isSpectator;           // +0x54  1 in the search of somebody who wants to watch
    Entry<int64_t> m_hostId;                // +0x5D
    Entry<int32_t> m_spectators;            // +0x6A  1: others may watch
    Entry<int32_t> m_roundTime;             // +0x73  seconds, 0 without a limit
    uint8_t m_unused[0x84];                 // +0x7C  a list may have this many bytes
};
static_assert(offsetof(pongMatchProperties, m_hostId) == 0x5D, "pongMatchProperties layout");
static_assert(sizeof(pongMatchProperties) == 0x100, "pongMatchProperties size");

/** What a match must be like to be found. The name is not known. */
struct pongMatchQuery : pongMatchValues {
    enum Field {
        FIELD_GAME_TYPE,
        FIELD_GAME_MODE,
        FIELD_POINTS_PER_GAME,
        FIELD_GAMES_PER_MATCH,
        FIELD_VERSION,
        FIELD_MAX_PLAYERS,
        FIELD_PRIVATE_SLOTS,
        FIELD_POINTS_PER_SERVE,
        FIELD_IS_SPECTATOR,
        FIELD_SPECTATORS,
        FIELD_ROUND_TIME,
        FIELD_COUNT,
    };

    /** Like the constructor of pongMatchProperties. @ 0x82304828 */
    pongMatchQuery();

    Entry<int32_t> m_gameType;              // +0x0C
    Entry<int32_t> m_gameMode;              // +0x15
    Entry<int32_t> m_pointsPerGame;         // +0x1E
    Entry<int32_t> m_gamesPerMatch;         // +0x27
    Entry<int32_t> m_version;               // +0x30
    Entry<int32_t> m_maxPlayers;            // +0x39
    Entry<int32_t> m_privateSlots;          // +0x42
    Entry<int32_t> m_pointsPerServe;        // +0x4B
    Entry<int32_t> m_isSpectator;           // +0x54
    Entry<int32_t> m_spectators;            // +0x5D
    Entry<int32_t> m_roundTime;             // +0x66
};
static_assert(sizeof(pongMatchQuery) == 0x6F, "pongMatchQuery size");

/** What is known about a match that has been found, "MatchQueryResult_MAIN_QUERY" in a message of the game. */
struct pongMatchQueryResult : pongMatchValues {
    enum { FIELD_COUNT = 12 };

    /** Like the constructor of pongMatchProperties. @ 0x82304B58 */
    pongMatchQueryResult();

    Entry<int32_t> m_gameType;              // +0x0C
    Entry<int32_t> m_gameMode;              // +0x15
    Entry<int32_t> m_gamesPerMatch;         // +0x1E
    Entry<int32_t> m_pointsPerGame;         // +0x27
    Entry<int32_t> m_version;               // +0x30
    Entry<int32_t> m_privateSlots;          // +0x39
    Entry<int32_t> m_maxPlayers;            // +0x42
    Entry<int32_t> m_pointsPerServe;        // +0x4B
    Entry<int32_t> m_isSpectator;           // +0x54
    Entry<int64_t> m_hostId;                // +0x5D
    Entry<int32_t> m_spectators;            // +0x6A
    Entry<int32_t> m_roundTime;             // +0x73
};
static_assert(offsetof(pongMatchQueryResult, m_hostId) == 0x5D, "pongMatchQueryResult layout");
static_assert(sizeof(pongMatchQueryResult) == 0x7C, "pongMatchQueryResult size");

#pragma pack(pop)

namespace rage {
class rlSchema;
}
/** Gives a list the values that another one has for the same ids. Returns how many there were. @ 0x82304D00 */
int CopyMatchValues(pongMatchValues* target, const rage::rlSchema* source);

/** The properties of the session that the gamer is in. False if there is none. @ 0x823ACD80 */
bool pongLiveManager_GetMatchProperties(void* manager, pongMatchProperties* properties);
/** A pongMatchProperties::GameType. False if there is no session. @ 0x823ACE90 */
bool pongLiveManager_GetGameType(void* manager, int32_t* gameType);
/** The session of the match counts for the ranking. @ 0x823ACF10 */
bool pongLiveManager_IsRanked(void* manager);
