/**
 * rl_gamer_id.hpp — what identifies a gamer, a console and a session
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>
#include <cstring>

#include "xam/session.h"

/** Gamer identity: 16-byte handle or name, then a 64-bit id. */
struct netGamerId {
    char     m_name[16];     // +0x00  only the first byte is cleared
    uint64_t m_id = 0;       // +0x10

    netGamerId() { m_name[0] = '\0'; }

    /** A guest of a gamer who has signed in; the Xbox libraries mark such ids. Inlined in the original. */
    bool IsGuest() const {
        const uint32_t kind = static_cast<uint32_t>(m_id >> 48);
        return (kind & 0xF) == 9 && (kind & 0xC0) != 0;
    }

    /** Only the names count. Inlined in the original. */
    bool operator==(const netGamerId& other) const { return std::strcmp(m_name, other.m_name) == 0; }
    bool operator<(const netGamerId& other) const { return std::strcmp(m_name, other.m_name) < 0; }
};
static_assert(sizeof(netGamerId) == 0x18, "wrong netGamerId layout");

namespace rage {

/** Address of a console, 0x24 bytes. Name from the RTTI of snConnectionManager::MessageHandler. */
struct rlPeerDescriptor {
    XNADDR m_address = {};

    /** Compares the hardware addresses only. Inlined in the original. */
    int Compare(const rlPeerDescriptor& other) const {
        return std::memcmp(m_address.abEnet, other.m_address.abEnet, sizeof(m_address.abEnet));
    }
    bool IsSameConsole(const rlPeerDescriptor& other) const { return Compare(other) == 0; }
    /** Reads the address of this console. False if there is none. @ 0x82373650 */
    bool InitLocal();
};

/** Order of the maps with addresses as keys. */
struct rlPeerDescriptorLess {
    bool operator()(const rlPeerDescriptor& a, const rlPeerDescriptor& b) const { return a.Compare(b) < 0; }
};

/** What a console needs to join a session, 0x60 bytes. */
struct rlSessionInfo {
    XSESSION_INFO m_session = {};   // +0x00
    rlPeerDescriptor m_hostAddress;    // +0x3C
};
static_assert(sizeof(rlSessionInfo) == 0x60, "wrong rlSessionInfo layout");

} // namespace rage
