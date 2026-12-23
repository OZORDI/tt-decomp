/**
 * pong_match_properties.cpp — what Xbox Live knows about a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_match_properties.hpp"
#include "game/network/pong_live_manager.hpp"
#include "rage/network/rl_schema.hpp"

#include <cstring>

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

/** pongLiveManager::GetMatchProperties @ 0x823ACD80 | size: 0x110 */
bool pongLiveManager::GetMatchProperties(pongMatchProperties* properties) {
    // The original reads address 0x7C8 when there is no such session.
    const rage::snSession* const session = GetNetSession(IsLocalGamerWatching() ? 1 : 0);
    if (session == nullptr || !session->Exists()) {
        return false;
    }
    const void* const attributes = &session->GetOnlineSession().GetConfig().m_attributes;
    if (properties != attributes) {
        memcpy(properties, attributes, sizeof(*properties));
    }
    return true;
}

/** pongLiveManager::GetGameType @ 0x823ACE90 | size: 0x80 */
bool pongLiveManager::GetGameType(int32_t* gameType) {
    pongMatchProperties properties;
    if (!GetMatchProperties(&properties)) {
        return false;
    }
    *gameType = properties.m_gameType.m_value;
    return true;
}
