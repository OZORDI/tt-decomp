/**
 * pong_net_message_registry.cpp — numbers of the message types
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Both machines must use the same number for a message class. The numbers are
 * therefore given in the order of the class names, not in link order.
 */
#include "game/network/pong_net_message_pool.hpp"

#include <algorithm>
#include <cstring>

/** @ 0x82238D60 | size: 0x94 */
netMessageTypeRegistry& netMessageTypeRegistry::Get() {
    static netMessageTypeRegistry s_registry;
    return s_registry;
}

netMessageType::netMessageType(const char* name)
    : netMessageType(name, netMessageTypeRegistry::Get()) {}

netMessageType::netMessageType(const char* name, netMessageTypeRegistry& registry) : m_name(name) {
    registry.Register(this);
}

netMessageType g_netKeepAliveMessageType{"netKeepAliveMessage"};     // linked @ 0x82583288
netMessageType g_netPingMessageType{"netPingMessage"};               // linked @ 0x825832C8
netMessageType g_netPongMessageType{"netPongMessage"};               // linked @ 0x82583308
netMessageType g_netNotifyDropMessageType{"netNotifyDropMessage"};   // linked @ 0x82583348
netMessageType g_netNotifyConnectFailedMessageType{"netNotifyConnectFailedMessage"};   // linked @ 0x82583388
netMessageType g_netNotifyOpenMessageType{"netNotifyOpenMessage"};   // linked @ 0x825833C8
netMessageType g_netNotifyCloseMessageType{"netNotifyCloseMessage"};   // linked @ 0x82583408
netMessageType g_netNotifyKillMessageType{"netNotifyKillMessage"};   // linked @ 0x82583448
netMessageType g_netNotifyAckMessageType{"netNotifyAckMessage"};     // linked @ 0x82583488

void netMessageTypeRegistry::Register(netMessageType* type) {
    type->m_next = m_pFirst;
    m_pFirst = type;
    ++m_numberedCount;
}

/** Order of the sorted array @ 0x82238F28 | size: 0x80 */
static bool IsBefore(const netMessageType* a, const netMessageType* b) {
    const bool aHasId = a->m_id != netMessageType::kNoId;
    const bool bHasId = b->m_id != netMessageType::kNoId;
    if (aHasId != bHasId) {
        return bHasId;
    }
    if (!aHasId) {
        return std::strcmp(a->m_name, b->m_name) < 0;
    }
    return static_cast<uint32_t>(a->m_id) < static_cast<uint32_t>(b->m_id);
}

/** netMessageTypeRegistry::AssignIds @ 0x82238B80 | size: 0x140. Only the first call does something. */
void netMessageTypeRegistry::AssignIds() {
    if (m_count != 0) {
        return;
    }
    int count = 0;
    for (const netMessageType* type = m_pFirst; type != nullptr; type = type->m_next) {
        ++count;
    }
    if (m_capacity == 0) {
        m_capacity = static_cast<uint16_t>(count);
        m_ppSorted = count != 0 ? new netMessageType*[count] : nullptr;
    }
    m_count = static_cast<uint16_t>(count);
    if (count == 0) {
        return;
    }

    netMessageType** entry = m_ppSorted;
    for (netMessageType* type = m_pFirst; type != nullptr; type = type->m_next) {
        *entry++ = type;
    }
    std::sort(m_ppSorted, m_ppSorted + count, IsBefore);

    for (int i = 0; i < m_numberedCount; ++i) {
        m_ppSorted[i]->m_id = static_cast<int32_t>(m_firstId) + i;
    }
    m_lastId = m_firstId + static_cast<uint32_t>(m_numberedCount) - 1;
}

/** netMessageTypeRegistry::FindIndex @ 0x82238CC0 | size: 0xA0 */
int netMessageTypeRegistry::FindIndex(uint32_t id) const {
    if (id >= m_firstId) {
        return id <= m_lastId ? static_cast<int>(id - m_firstId) : kNotFound;
    }
    for (int i = m_numberedCount; i < m_count; ++i) {
        if (static_cast<uint32_t>(m_ppSorted[i]->m_id) == id) {
            return i;
        }
    }
    return kNotFound;
}

/** GetNetMessageName @ 0x82238600 | size: 0x78. For debug output. */
const char* GetNetMessageName(uint32_t id) {
    const netMessageTypeRegistry& registry = netMessageTypeRegistry::Get();
    const int index = registry.FindIndex(id);
    if (index < 0) {
        return "*** UNKNOWN ID ***";
    }
    const char* name = registry.m_ppSorted[index]->m_name;
    return name != nullptr ? name : "";
}
