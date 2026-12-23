/**
 * pong_match_properties.hpp — what Xbox Live knows about a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>

/**
 * The contexts and properties of a match, a list in the form of xam_utils.c. The entries follow each other
 * without gaps. 0x100 bytes.
 */
struct pongMatchProperties {
    enum Id : uint32_t {
        CONTEXT_UNKNOWN_4 = 0x00000004,
        CONTEXT_GAME_TYPE = 0x800A,     // X_CONTEXT_GAME_TYPE
        CONTEXT_GAME_MODE = 0x800B,     // X_CONTEXT_GAME_MODE
    };
    enum Type : uint8_t { TYPE_CONTEXT = 0, TYPE_INT32 = 1, TYPE_INT64 = 2 };
    enum GameType : int32_t { GAME_TYPE_RANKED = 0, GAME_TYPE_STANDARD = 1 };

    /** Sets the kind of every entry but no values; none counts as filled in. @ 0x823049B0 */
    pongMatchProperties();

#pragma pack(push, 1)
    template <class T> struct Entry {
        uint32_t m_id;
        uint8_t m_type;
        T m_value;
    };

    int32_t m_count = 0;                    // +0x00
    uint32_t m_filledMask[2] = {};          // +0x04  a bit for each entry
    Entry<int32_t> m_gameType;              // +0x0C  a GameType
    Entry<int32_t> m_gameMode;              // +0x15
    Entry<int32_t> m_unk1E;                 // +0x1E  property 0x10000007
    Entry<int32_t> m_unk27;                 // +0x27  context 4
    Entry<int32_t> m_unk30;                 // +0x30  property 0x10000008
    Entry<int32_t> m_unk39;                 // +0x39  property 0x10000009
    Entry<int32_t> m_unk42;                 // +0x42  property 0x1000000A
    Entry<int32_t> m_unk4B;                 // +0x4B  property 0x10000013
    Entry<int32_t> m_unk54;                 // +0x54  property 0x10000014
    Entry<int64_t> m_unk5D;                 // +0x5D  property 0x20000015
    Entry<int32_t> m_unk6A;                 // +0x6A  property 0x10000016
    Entry<int32_t> m_unk73;                 // +0x73  property 0x1000001E
#pragma pack(pop)
    uint8_t m_unused[0x84];                 // +0x7C  a list may have this many bytes
};
static_assert(offsetof(pongMatchProperties, m_unk5D) == 0x5D, "pongMatchProperties layout");
static_assert(sizeof(pongMatchProperties) == 0x100, "pongMatchProperties size");

/** The properties of the session that the gamer is in. False if there is none. @ 0x823ACD80 */
bool pongLiveManager_GetMatchProperties(void* manager, pongMatchProperties* properties);
/** A pongMatchProperties::GameType. False if there is no session. @ 0x823ACE90 */
bool pongLiveManager_GetGameType(void* manager, int32_t* gameType);
/** The session of the match counts for the ranking. @ 0x823ACF10 */
bool pongLiveManager_IsRanked(void* manager);
