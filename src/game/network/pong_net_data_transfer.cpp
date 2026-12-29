/**
 * pong_net_data_transfer.cpp — requests for data and the answers
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_data_transfer.hpp"

#include "game/network/pong_net_client.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_messages_match.hpp"
#include "platform/platform.h"

void RefuseDataRequest(NetworkClient& client, int connection) {
    const PooledMessage<DataRequestFailedMessage> message;
    message->m_dataId = 1;
    message->m_time = GetFrameTime();
    if (connection != kNoConnection) {
        client.SendMessage(connection, *message, kSendReliable | kSendImmediately);
    }
}

void SendRequestedData(NetworkClient& client, NetDataRequestQueue& requests) {
    netDataRequest* request = requests.m_pCurrent;
    if (request == nullptr) {
        return;
    }
    if (request->m_connection != kNoConnection) {
        const PooledMessage<DataSendMessage> message;
        message->m_data.m_byteCount = 0;
        message->m_data.AppendBytes(requests.m_block.m_data, requests.m_block.m_byteCount);
        client.SendMessage(request->m_connection, *message, kSendReliable | kSendImmediately);
    }
    requests.Free(request);
    requests.m_pCurrent = nullptr;
    requests.m_block.Clear();
}

void ReceiveDataFailure(NetDataQuery& query, rage::datBitBuffer& buffer) {
    const PooledMessage<DataRequestFailedMessage> message;
    message->Read(buffer);
    if (query.m_requestState != 0) {
        query.m_result = NetDataQuery::kFailed;
    }
}

void ReceiveData(NetDataQuery& query, rage::datBitBuffer& buffer) {
    constexpr int kWaitingForData = 2;

    if (query.m_requestState != kWaitingForData) {
        return;
    }
    const PooledMessage<DataSendMessage> message;
    message->Read(buffer);
#if !TT_PLATFORM_XBOX360
    if (query.m_block.m_byteCount + message->m_data.m_byteCount > netDataBlock::kMaxBytes) {
        return;     // several answers to one question
    }
#endif
    query.m_block.AppendBytes(message->m_data.m_data, message->m_data.m_byteCount);
    query.m_result = NetDataQuery::kReceived;
}
