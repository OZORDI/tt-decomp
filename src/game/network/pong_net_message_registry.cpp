/**
 * pong_net_message_registry.cpp — numbers of the message types
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Both machines must use the same number for a message class. The numbers are
 * therefore given in the order of the class names, not in link order.
 */
#include "game/network/pong_net_message_pool.hpp"

#include <cstdlib>
#include <cstring>

/** @ 0x82238D60 | size: 0x94 */
netMessageTypeRegistry& netMessageTypeRegistry::Get() {
    static netMessageTypeRegistry s_registry;   // @ 0x8271A860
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

/** Order of the sorted array, for qsort: types without a number come first, by name. @ 0x82238F28 | size: 0x80 */
int CompareMessageTypes(const void* a, const void* b) {
    const auto* first = *static_cast<netMessageType* const*>(a);
    const auto* second = *static_cast<netMessageType* const*>(b);
    if (first->m_id == netMessageType::kNoId) {
        return second->m_id == netMessageType::kNoId ? std::strcmp(first->m_name, second->m_name) : -1;
    }
    if (second->m_id == netMessageType::kNoId) {
        return 1;
    }
    const auto firstId = static_cast<uint32_t>(first->m_id);
    const auto secondId = static_cast<uint32_t>(second->m_id);
    return firstId > secondId ? 1 : firstId < secondId ? -1 : 0;
}

/** netMessageTypeRegistry::AssignIds @ 0x82238B80 | size: 0x140. Only the first call does something. */
void netMessageTypeRegistry::AssignIds() {
    netMessageTypeRegistry& registry = Get();
    if (registry.m_count != 0) {
        return;
    }
    int count = 0;
    for (const netMessageType* type = registry.m_pFirst; type != nullptr; type = type->m_next) {
        ++count;
    }
    if (registry.m_capacity == 0) {
        registry.m_capacity = static_cast<uint16_t>(count);
        registry.m_ppSorted = count != 0 ? new netMessageType*[count] : nullptr;
    }
    registry.m_count = static_cast<uint16_t>(count);
    if (count == 0) {
        return;
    }

    netMessageType** entry = registry.m_ppSorted;
    for (netMessageType* type = registry.m_pFirst; type != nullptr; type = type->m_next) {
        *entry++ = type;
    }
    std::qsort(registry.m_ppSorted, registry.m_count, sizeof(netMessageType*), CompareMessageTypes);

    for (int i = 0; i < registry.m_numberedCount; ++i) {
        registry.m_ppSorted[i]->m_id = static_cast<int32_t>(registry.m_firstId) + i;
    }
    registry.m_lastId = registry.m_firstId + static_cast<uint32_t>(registry.m_numberedCount) - 1;
}

/** netMessageTypeRegistry::FindIndex @ 0x82238CC0 | size: 0xA0 */
int netMessageTypeRegistry::FindIndex(uint32_t id) {
    const netMessageTypeRegistry& registry = Get();
    if (id >= registry.m_firstId) {
        return id <= registry.m_lastId ? static_cast<int>(id - registry.m_firstId) : kNotFound;
    }
    for (int i = registry.m_numberedCount; i < registry.m_count; ++i) {
        if (static_cast<uint32_t>(registry.m_ppSorted[i]->m_id) == id) {
            return i;
        }
    }
    return kNotFound;
}

/** GetNetMessageName @ 0x82238600 | size: 0x78. For debug output. */
const char* GetNetMessageName(uint32_t id) {
    const int index = netMessageTypeRegistry::FindIndex(id);
    if (index < 0) {
        return "*** UNKNOWN ID ***";
    }
    const char* name = netMessageTypeRegistry::Get().m_ppSorted[index]->m_name;
    return name != nullptr ? name : "";
}
