/**
 * pong_live_gamers.cpp — the gamers in the sessions of pongLiveManager
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/network/pong_live_manager.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_session_gamers.hpp"

using namespace pongnet;

namespace {

/** Whether a list of players has one with this number. */
bool IsListed(const netCachedPlayer* players, int playerCount, int index) {
    for (int i = 0; i < playerCount; ++i) {
        if (players[i].m_sessionPlayer == index) {
            return true;
        }
    }
    return false;
}

/** The player with a number in the list of PlayerCacheMessage. */
const netCachedPlayer* FindCachedPlayer(const netPlayerCache& cache, int index) {
    for (int i = 0; i < cache.m_playerCount; ++i) {
        if (cache.m_players[i].m_sessionPlayer == index) {
            return &cache.m_players[i];
        }
    }
    return nullptr;
}

}  // namespace

/** pongLiveManager::GetMemberCount @ 0x823ACBE0 | size: 0x38. The original reads address 0xEB0 without the session. */
int pongLiveManager::GetMemberCount(int session) const {
    return GetNetSession(session)->GetMembers().GetCount();
}

/** pongLiveManager::GetMember @ 0x823ACC18 | size: 0xE0 */
Gamer* pongLiveManager::GetMember(int session, int index) const {
    int i = 0;
    for (Gamer* const gamer : SessionGamers(GetNetSession(session))) {
        if (i++ == index) {
            return gamer;
        }
    }
    return nullptr;
}

/** pongLiveManager::FindGamer @ 0x823ACCF8 | size: 0x84 */
Gamer* pongLiveManager::FindGamer(int session, const netGamerId& id) const {
    return ToGamer(GetNetSession(session)->FindMember(id));
}

/** pongLiveManager::GetHost @ 0x823AD020 | size: 0x21C */
Gamer* pongLiveManager::GetHost(int session) {
    const rage::snSession* const object = GetNetSession(session);
    if (!object->Exists()) {
        return nullptr;
    }
    if (object->IsHost()) {
        return GetLocalGamer();
    }
    // The original asks for the flag again here and would take another address.
    for (Gamer* const gamer : SessionGamers(object)) {
        if (gamer->GetAddress().IsSameConsole(object->GetHostAddress())) {
            return gamer;
        }
    }
    return nullptr;
}

/** pongLiveManager::IsLocalGamerWatching @ 0x823B2BA8 | size: 0x60 */
bool pongLiveManager::IsLocalGamerWatching() {
    Gamer* gamer = GetLocalGamer();
    return gamer != nullptr && IsWatching(gamer);
}

/** pongLiveManager::IsLocalGamerInSpectatorSession @ 0x823B2C08 | size: 0x88 */
bool pongLiveManager::IsLocalGamerInSpectatorSession() {
    return GetNetSession(1)->HasMember(GetLocalGamer()->GetId());
}

/** pongLiveManager::GetPlayerCharacter @ 0x823B26C0 | size: 0xA8. The original reads through a null pointer for an unknown number. */
int32_t pongLiveManager::GetPlayerCharacter(int index) const {
    if (Gamer* gamer = GetSessionGamer(0, index)) {
        return GetGamerCharacter(gamer);
    }
    const netCachedPlayer* const player = FindCachedPlayer(m_gamerCache, index);
    return player != nullptr ? player->m_character : -1;
}

/** pongLiveManager::GetPlayerVariation @ 0x823B2768 | size: 0xA8. As above. */
int32_t pongLiveManager::GetPlayerVariation(int index) const {
    if (Gamer* gamer = GetSessionGamer(0, index)) {
        return GetGamerVariation(gamer);
    }
    const netCachedPlayer* const player = FindCachedPlayer(m_gamerCache, index);
    return player != nullptr ? player->m_variation : -1;
}

/** pongLiveManager::IsKnownPlayer @ 0x823B2810 | size: 0x158 */
bool pongLiveManager::IsKnownPlayer(int session, int index) const {
    if (static_cast<uint32_t>(index) >= static_cast<uint32_t>(kMaxNumbers)) {
        return false;
    }
    const netPlayerCache& cache = m_gamerCache;
    return GetSessionGamer(session, index) != nullptr ||
           IsListed(cache.m_players, cache.m_playerCount, index) ||
           IsListed(m_spectatorCache.m_players, m_spectatorCache.m_count, index);
}

/** pongLiveManager::IsRankedMatch @ 0x823ACF10 | size: 0x54 */
bool pongLiveManager::IsRankedMatch() const {
    const rage::snSession* const session = GetNetSession(0);
    return session != nullptr && session->GetOnlineSession().IsRanked();
}

/** pongLiveManager::FindGamer @ 0x823AD498 | size: 0x8C */
Gamer* pongLiveManager::FindGamer(int session, int connection) const {
    for (int i = 0; i < kMaxNumbers; ++i) {
        Gamer* gamer = GetSessionGamer(session, i);
        if (gamer != nullptr && FindGamerConnection(gamer) == connection) {
            return gamer;
        }
    }
    return nullptr;
}

Gamer* pongLiveManager::FindGamerWithConnection(int connection) const {
    Gamer* gamer = FindGamer(1, connection);
    return gamer != nullptr ? gamer : FindGamer(0, connection);
}

Gamer* pongLiveManager::GetOpponentGamer() const {
    return GetSessionGamer(0, m_opponentPlayer);
}

/** pongLiveManager::GetOpponentId @ 0x823ACF68 | size: 0xB8 */
const netGamerId* pongLiveManager::GetOpponentId() const {
    const int index = m_opponentPlayer;
    if (Gamer* gamer = GetSessionGamer(0, index)) {
        return &gamer->GetId();
    }
    const netCachedPlayer* const player = FindCachedPlayer(m_gamerCache, index);
    return player != nullptr ? &player->m_gamer : nullptr;
}

/** pongLiveManager::AwardAchievement @ 0x823ACB68 | size: 0x78 */
void pongLiveManager::AwardAchievement(int controller, int achievementId) {
    if (m_gamers[controller].IsSignedIn()) {
        PendingAchievements& achievements = m_pendingAchievements[controller];
        achievements.m_ids[achievements.m_count++] = achievementId;
    }
}
