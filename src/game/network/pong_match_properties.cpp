/**
 * pong_match_properties.cpp — what Xbox Live knows about a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_match_properties.hpp"

#include <cstring>

bool pongLiveManager_2BA8(void* manager);           // @ 0x823B2BA8  the gamer only watches

namespace {

/** The parts of a session of pongLiveManager that are used here; see also NetSession in xam_utils.c. */
struct LiveSession {
    uint8_t m_unk0000[0x19C];
    pongMatchProperties m_properties;       // +0x019C
    uint8_t m_unk029C[0x7C8 - 0x29C];
    uint32_t m_unk7C8;                      // +0x07C8  not 0 while the session exists
    uint8_t m_unk7CC[0xEA0 - 0x7CC];
    uint8_t m_flags;                        // +0x0EA0
    uint8_t m_unkEA1[0x25D0 - 0xEA1];
};
static_assert(sizeof(LiveSession) == 0x25D0, "LiveSession size");

constexpr uint8_t kSessionRanked = 0x20;

/** The parts of pongLiveManager that are used here. */
struct LiveManagerSessions {
    uint8_t m_unk00[0x38];
    LiveSession* m_pSessions;               // +0x38  of the match, and of those who watch
    int32_t m_sessionCount;                 // +0x3C

    LiveSession* GetSession(int index) const {
        return index >= 0 && index < m_sessionCount ? &m_pSessions[index] : nullptr;
    }
};

}  // namespace

/** pongMatchProperties::pongMatchProperties @ 0x823049B0 | size: 0x1A8 */
pongMatchProperties::pongMatchProperties() {
    m_count = 12;
    m_gameType.m_id = CONTEXT_GAME_TYPE;
    m_gameType.m_type = TYPE_CONTEXT;
    m_gameMode.m_id = CONTEXT_GAME_MODE;
    m_gameMode.m_type = TYPE_CONTEXT;
    m_unk1E.m_id = 0x10000007;
    m_unk1E.m_type = TYPE_INT32;
    m_unk27.m_id = CONTEXT_UNKNOWN_4;
    m_unk27.m_type = TYPE_CONTEXT;
    m_unk30.m_id = 0x10000008;
    m_unk30.m_type = TYPE_INT32;
    m_unk39.m_id = 0x10000009;
    m_unk39.m_type = TYPE_INT32;
    m_unk42.m_id = 0x1000000A;
    m_unk42.m_type = TYPE_INT32;
    m_unk4B.m_id = 0x10000013;
    m_unk4B.m_type = TYPE_INT32;
    m_unk54.m_id = 0x10000014;
    m_unk54.m_type = TYPE_INT32;
    m_unk5D.m_id = 0x20000015;
    m_unk5D.m_type = TYPE_INT64;
    m_unk6A.m_id = 0x10000016;
    m_unk6A.m_type = TYPE_INT32;
    m_unk73.m_id = 0x1000001E;
    m_unk73.m_type = TYPE_INT32;
}

/** pongLiveManager_GetMatchProperties @ 0x823ACD80 | size: 0x110 */
bool pongLiveManager_GetMatchProperties(void* manager, pongMatchProperties* properties) {
    const LiveManagerSessions* const sessions = static_cast<const LiveManagerSessions*>(manager);
    const LiveSession* const session = sessions->GetSession(pongLiveManager_2BA8(manager) ? 1 : 0);
    // The original reads address 0x7C8 when there is no such session.
    if (session == nullptr || session->m_unk7C8 == 0) {
        return false;
    }
    if (properties != &session->m_properties) {
        memcpy(properties, &session->m_properties, sizeof(*properties));
    }
    return true;
}

/** pongLiveManager_GetGameType @ 0x823ACE90 | size: 0x80 */
bool pongLiveManager_GetGameType(void* manager, int32_t* gameType) {
    pongMatchProperties properties;
    if (!pongLiveManager_GetMatchProperties(manager, &properties)) {
        return false;
    }
    *gameType = properties.m_gameType.m_value;
    return true;
}

/** pongLiveManager_IsRanked @ 0x823ACF10 | size: 0x58 */
bool pongLiveManager_IsRanked(void* manager) {
    const LiveSession* const session = static_cast<const LiveManagerSessions*>(manager)->GetSession(0);
    return session != nullptr && (session->m_flags & kSessionRanked) != 0;
}
