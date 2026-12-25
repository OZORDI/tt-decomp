/**
 * pong_net_data_transfer.hpp — requests for data and the answers
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * SinglesNetworkClient and SpectatorNetworkClient do the same here with their own
 * NetDataQuery and NetDataRequestQueue. Everything is inlined in the original.
 */
#pragma once

#include "game/network/pong_net_message_queue.hpp"
#include "game/network/pong_net_state_machine.hpp"

class NetworkClient;

namespace pongnet {

/** Tells the other machine that it does not get the data. */
void RefuseDataRequest(NetworkClient& client, int connection);
/** Sends the block of the request that is being served and ends the request. */
void SendRequestedData(NetworkClient& client, NetDataRequestQueue& requests);
/** DataRequestFailedMessage has arrived. */
void ReceiveDataFailure(NetDataQuery& query, rage::netBitBuffer& buffer);
/** DataSendMessage has arrived. It is ignored unless the query waits for data. */
void ReceiveData(NetDataQuery& query, rage::netBitBuffer& buffer);

} // namespace pongnet
