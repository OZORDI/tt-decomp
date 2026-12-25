/**
 * net_message.hpp — a buffer with the header of a message
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/network/net_io_bit_buffer.hpp"
#include "rage/network/net_message_type.hpp"

namespace rage {

/** Inlined in the original, except in netConnectionManager. The name is ours. */
class netMessage : public netBitBuffer {
public:
    explicit netMessage(const netMessageType& type) {
        InitForMessage();
        SetHeaderValue14(static_cast<uint16_t>(type.m_id));
    }
    netMessage(const netMessage& other) { InitCopy(&other); }   // @ 0x82260128
    netMessage& operator=(const netMessage&) = delete;
    ~netMessage() { Clear(); }
};

inline bool IsMessage(uint32_t id, const netMessageType& type) { return id == static_cast<uint32_t>(type.m_id); }
inline bool IsMessage(netBitBuffer& message, const netMessageType& type) {
    return IsMessage(message.GetHeaderValue14(), type);
}

} // namespace rage
