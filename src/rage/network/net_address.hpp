/**
 * net_address.hpp — address of a console
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

namespace rage {

/** Address in the network, as in a SOCKADDR_IN. */
struct netAddress {
    static constexpr uint32_t kLocalHost = 0x7F000001;
    static constexpr uint32_t kBroadcast = 0xFFFFFFFF;

    bool operator==(const netAddress& other) const { return m_port == other.m_port && m_ip == other.m_ip; }
    bool operator<(const netAddress& other) const {
        return m_ip < other.m_ip || (m_ip == other.m_ip && m_port < other.m_port);
    }
    bool IsLocalHost() const;   // @ 0x82416628

    uint32_t m_ip = 0;     // +0x00
    uint16_t m_port = 0;   // +0x04
};

} // namespace rage
