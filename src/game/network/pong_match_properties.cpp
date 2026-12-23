/**
 * pong_match_properties.cpp — what Xbox Live knows about a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_match_properties.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "rage/network/rl_schema.hpp"

#include <cstring>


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
    m_count = FIELD_COUNT;
    m_gameType.Init(CONTEXT_GAME_TYPE, TYPE_CONTEXT);
    m_gameMode.Init(CONTEXT_GAME_MODE, TYPE_CONTEXT);
    m_pointsPerGame.Init(PROPERTY_POINTS_PER_GAME, TYPE_INT32);
    m_gamesPerMatch.Init(CONTEXT_GAMES_PER_MATCH, TYPE_CONTEXT);
    m_version.Init(PROPERTY_VERSION, TYPE_INT32);
    m_maxPlayers.Init(PROPERTY_MAX_PLAYERS, TYPE_INT32);
    m_privateSlots.Init(PROPERTY_PRIVATE_SLOTS, TYPE_INT32);
    m_pointsPerServe.Init(PROPERTY_POINTS_PER_SERVE, TYPE_INT32);
    m_isSpectator.Init(PROPERTY_IS_SPECTATOR, TYPE_INT32);
    m_hostId.Init(PROPERTY_HOST_ID, TYPE_INT64);
    m_spectators.Init(PROPERTY_SPECTATORS, TYPE_INT32);
    m_roundTime.Init(PROPERTY_ROUND_TIME, TYPE_INT32);
}

/** pongMatchQuery::pongMatchQuery @ 0x82304828 | size: 0x188 */
pongMatchQuery::pongMatchQuery() {
    m_count = FIELD_COUNT;
    m_gameType.Init(CONTEXT_GAME_TYPE, TYPE_CONTEXT);
    m_gameMode.Init(CONTEXT_GAME_MODE, TYPE_CONTEXT);
    m_pointsPerGame.Init(PROPERTY_POINTS_PER_GAME, TYPE_INT32);
    m_gamesPerMatch.Init(CONTEXT_GAMES_PER_MATCH, TYPE_CONTEXT);
    m_version.Init(PROPERTY_VERSION, TYPE_INT32);
    m_maxPlayers.Init(PROPERTY_MAX_PLAYERS, TYPE_INT32);
    m_privateSlots.Init(PROPERTY_PRIVATE_SLOTS, TYPE_INT32);
    m_pointsPerServe.Init(PROPERTY_POINTS_PER_SERVE, TYPE_INT32);
    m_isSpectator.Init(PROPERTY_IS_SPECTATOR, TYPE_INT32);
    m_spectators.Init(PROPERTY_SPECTATORS, TYPE_INT32);
    m_roundTime.Init(PROPERTY_ROUND_TIME, TYPE_INT32);
}

/** pongMatchQueryResult::pongMatchQueryResult @ 0x82304B58 | size: 0x1A8 */
pongMatchQueryResult::pongMatchQueryResult() {
    m_count = FIELD_COUNT;
    m_gameType.Init(CONTEXT_GAME_TYPE, TYPE_CONTEXT);
    m_gameMode.Init(CONTEXT_GAME_MODE, TYPE_CONTEXT);
    m_gamesPerMatch.Init(CONTEXT_GAMES_PER_MATCH, TYPE_CONTEXT);
    m_pointsPerGame.Init(PROPERTY_POINTS_PER_GAME, TYPE_INT32);
    m_version.Init(PROPERTY_VERSION, TYPE_INT32);
    m_privateSlots.Init(PROPERTY_PRIVATE_SLOTS, TYPE_INT32);
    m_maxPlayers.Init(PROPERTY_MAX_PLAYERS, TYPE_INT32);
    m_pointsPerServe.Init(PROPERTY_POINTS_PER_SERVE, TYPE_INT32);
    m_isSpectator.Init(PROPERTY_IS_SPECTATOR, TYPE_INT32);
    m_hostId.Init(PROPERTY_HOST_ID, TYPE_INT64);
    m_spectators.Init(PROPERTY_SPECTATORS, TYPE_INT32);
    m_roundTime.Init(PROPERTY_ROUND_TIME, TYPE_INT32);
}

/** CopyMatchValues @ 0x82304D00 | size: 0x148 */
int CopyMatchValues(pongMatchValues* target, const rage::rlSchema* source) {
    rage::rlSchema* const schema = reinterpret_cast<rage::rlSchema*>(target);
    const int count = source != nullptr ? source->GetFieldCount() : 0;
    int copied = 0;
    for (int i = 0; i < count; ++i) {
        const rage::rlSchema::Field* const from = source->GetField(i);
        const int index = schema->FindField(from != nullptr ? from->m_id : UINT32_MAX);
        if (index < 0) {
            continue;
        }
        const rage::rlSchema::Field* const to = schema->GetField(index);
        const int size = rage::rlSchema::GetTypeSize(to != nullptr ? to->m_type : UINT8_MAX);
        const rage::rlSchema::Field* const value = source->IsNil(i) ? nullptr : source->GetField(i);
        schema->SetValue(index, value != nullptr ? value->m_value : nullptr, size);
        ++copied;
    }
    return copied;
}

/** pongLiveManager_GetMatchProperties @ 0x823ACD80 | size: 0x110 */
bool pongLiveManager_GetMatchProperties(void* manager, pongMatchProperties* properties) {
    const LiveManagerSessions* const sessions = static_cast<const LiveManagerSessions*>(manager);
    const LiveSession* const session = sessions->GetSession(pongnet::IsLocalGamerWatching() ? 1 : 0);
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
