/**
 * pong_network.hpp — the network code of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Includes every part of it. New code should include the part it needs.
 */
#pragma once

#include <cstdint>

#include "game/network/pong_net_ack.hpp"
#include "game/network/pong_net_averager.hpp"
#include "game/network/pong_net_client.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_messages_match.hpp"
#include "game/network/pong_net_messages_rally.hpp"
#include "game/network/pong_net_messages_session.hpp"
#include "game/network/pong_net_messages_timing.hpp"
#include "game/network/pong_net_state_machine.hpp"
