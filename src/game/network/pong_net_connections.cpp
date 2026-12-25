/**
 * pong_net_connections.cpp — connections to the other machines
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_connections.hpp"

#include "game/network/pong_live_manager.hpp"
#include "game/network/pong_net_game_access.hpp"

using rage::netBitBuffer;

namespace pongnet {

rage::snConnectionManager* GetConnections() {
    return g_pLiveManager != nullptr ? &g_pLiveManager->m_sessionManager.GetConnections() : nullptr;
}

/** FindGamerConnection @ 0x823B4928 | size: 0x74 */
int FindGamerConnection(Gamer* gamer) {
    const rage::snConnection* connection =
        GetConnections()->Find(gamer->GetAddress());
    return connection != nullptr ? connection->GetId() : kNoConnection;
}

bool QueueMessage(int connection, netBitBuffer& buffer, int flags, uint16_t* sequence) {
    rage::snConnectionManager* connections = GetConnections();
    return connections != nullptr &&
           connections->Send(connection, buffer, static_cast<uint32_t>(flags), sequence);
}

} // namespace pongnet
