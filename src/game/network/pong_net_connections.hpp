/**
 * pong_net_connections.hpp — connections to the other machines
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The connection manager is at +0x40 of the session manager. It is read by
 * offset, pointers in it are 32-bit guest addresses.
 */
#pragma once

#include <cstdint>

#include "game/network/pong_net_message.hpp"
#include "game/network/pong_net_tuning.hpp"
#include "rage/network/sn_connection_manager.hpp"

namespace pongnet {

constexpr int kNoConnection = -1;

/**
 * Bits of the flags of a message. With neither a full send queue is ignored, with
 * kSendReliable the connection is closed then.
 */
enum SendFlags : int {
    kSendReliable = 1,
    kSendNow = 2,       // the queue is sent at once
};

/** Connection manager, null without a session manager. Inlined in the original. */
rage::snConnectionManager* GetConnections();

/** Number of the connection to a gamer, kNoConnection without one. @ 0x823B4928 */
int FindGamerConnection(void* gamer);

/**
 * What is known about an open connection, null if it is not open. The first word is the
 * time after which a message is sent again, in milliseconds. @ 0x824137D0
 */
void* GetConnectionStatistics(void* connections, int connection);

/** Whether both machines have agreed on the connection. @ 0x82413D88 */
bool IsConnectionOpen(void* connections, int connection);

/** Nothing happens if the connection is not open. @ 0x82413758 */
void SetConnectionPolicies(void* connections, int connection,
                           const snConnectionPolicies::Values& policies);

/** Gives settings to all open connections and to those made later. @ 0x82391C30 */
void SetInitialPolicies(const snConnectionPolicies::Values& policies);

/** Fills a buffer with a message. Inlined in the original, except for 0x823A9720. */
void WriteMessage(rage::netBitBuffer& buffer, PongNetMessage& message);
bool QueueMessage(int connection, rage::netBitBuffer& buffer, int flags, uint16_t* sequence);

/**
 * Sends a message. False if that is not possible. `sequence` gets the
 * number that the acknowledgement will have. The original has a copy of this for
 * every message class.
 */
bool SendMessage(int connection, PongNetMessage& message, int flags, uint16_t* sequence = nullptr);
/** Sends a message reliably. False only if there is no connection (kNoConnection). @ 0x823A76A0 */
bool SendReliableMessage(int connection, PongNetMessage& message);

} // namespace pongnet
