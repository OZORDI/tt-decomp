/**
 * pong_net_session_gamers.cpp — the members of the sessions, and messages to all of them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_session_gamers.hpp"

#include "game/network/pong_live_manager.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"

namespace pongnet {

Gamer* ToGamer(rage::snGamer* member) {
    return dynamic_cast<Gamer*>(member);
}

Gamer* SessionGamers::Iterator::operator*() const {
    return ToGamer(m_pMember->m_pGamer);
}

} // namespace pongnet
