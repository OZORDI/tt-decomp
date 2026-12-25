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
#include "rage/network/net_message.hpp"
#include "rage/network/sn_connection_manager.hpp"

class Gamer;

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
int FindGamerConnection(Gamer* gamer);

/** Puts a message into the queue of a connection. False without a session manager. Inlined in the original. */
bool QueueMessage(int connection, rage::netBitBuffer& buffer, int flags, uint16_t* sequence);

/**
 * WriteMessage<LeaveSpectatorSessionMessage> @ 0x823A9720 | size: 0xA8
 *
 * Makes a buffer with the number and the content of a message. The other copies that are not inlined:
 *   0x823A8E48  JoinSpectatorSessionMessage     0x823A9870  LevelConfigMessage
 *   0x823A8EF0  SpectatorQuitMessage            0x823A9918  GamerReadyMessage
 *   0x823A9678  ForfeitMatchMessage             0x823A99C0  RemoveSpectatorMessage
 *   0x823A97C8  GamerUpdateMessage              0x823A9A68  MatchScoreMessage
 */
template <class Message>
rage::netMessage WriteMessage(Message& message);
/**
 * SendReliableMessage<PlayerCacheMessage> @ 0x823A76A0 | size: 0xE8
 *
 * Sends a message reliably. False only if there is no connection. The other copies that are not inlined:
 *   0x823A81A8  RoundRobinDataMessage           0x823A9590  SpectatorConnectRequest
 *   0x823A8300  MatchDataMessage                0x823CA1B8  RequestDataMessage
 *   0x823A94A8  NextMatchMessage
 */
template <class Message>
bool SendReliableMessage(int connection, Message& message);

template <class Message>
rage::netMessage WriteMessage(Message& message) {
    rage::netMessage buffer(Message::s_type);
    message.Write(buffer);
    return buffer;
}

template <class Message>
bool SendReliableMessage(int connection, Message& message) {
    if (connection == kNoConnection) {
        return false;
    }
    rage::netMessage buffer = WriteMessage(message);
    QueueMessage(connection, buffer, kSendReliable, nullptr);
    return true;
}

} // namespace pongnet
