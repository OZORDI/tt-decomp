/**
 * net_message_type.hpp — numbers of the message and event types
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

class netMessageTypeRegistry;

/**
 * Registration record of a message class, or of another kind of message of the
 * online services. A record without a number gets one from the registry.
 */
struct netMessageType {
    static constexpr int32_t kNoId = -1;

    /** Links the record into the registry of the messages. 0x8257F628 and others, inlined. */
    explicit netMessageType(const char* name);
    netMessageType(const char* name, netMessageTypeRegistry& registry);

    int32_t         m_id = kNoId;   // +0x00  also the header value of the message
    const char*     m_name;         // +0x04
    netMessageType* m_next;         // +0x08
};

/** For qsort: types without a number come first, by name. The messages and the events use it. @ 0x82238F28 */
int CompareMessageTypes(const void* a, const void* b);

// Messages of the connection manager.
extern netMessageType g_netKeepAliveMessageType;    // @ 0x825D1C80
extern netMessageType g_netPingMessageType;         // @ 0x825D1C8C
extern netMessageType g_netPongMessageType;         // @ 0x825D1C98
extern netMessageType g_netNotifyDropMessageType;   // @ 0x825D1CA4
extern netMessageType g_netNotifyConnectFailedMessageType;   // @ 0x825D1CB0
extern netMessageType g_netNotifyOpenMessageType;   // @ 0x825D1CBC
extern netMessageType g_netNotifyCloseMessageType;  // @ 0x825D1CC8
extern netMessageType g_netNotifyKillMessageType;   // @ 0x825D1CD4
extern netMessageType g_netNotifyAckMessageType;    // @ 0x825D1CE0

/**
 * All message types of the game, @ 0x8271A860. The events of the sessions have a registry of their
 * own, see sn_events.cpp.
 */
class netMessageTypeRegistry {
public:
    static constexpr int kNotFound = -1;

    netMessageTypeRegistry() = default;
    ~netMessageTypeRegistry() {             // @ 0x82583E68, at the end of the program
        if (m_capacity != 0) {
            delete[] m_ppSorted;
        }
    }

    static netMessageTypeRegistry& Get();   // @ 0x82238D60

    void Register(netMessageType* type);    // inlined in the original
    static void AssignIds();                // @ 0x82238B80
    /** Forgets all types. Inlined in pongLiveManager::Shutdown. */
    void Clear() {
        delete[] m_ppSorted;
        *this = netMessageTypeRegistry();
    }
    /** Position of a type in m_ppSorted, kNotFound if there is no such id. @ 0x82238CC0 */
    static int FindIndex(uint32_t id);

    netMessageType** m_ppSorted = nullptr;  // +0x00  records without a fixed id come first
    uint16_t         m_count = 0;           // +0x04  size of m_ppSorted
    uint16_t         m_capacity = 0;        // +0x06
    netMessageType*  m_pFirst = nullptr;    // +0x08
    int32_t          m_numberedCount = 0;   // +0x0C  records that get their id from AssignIds
    uint32_t         m_firstId = 0;         // +0x10
    uint32_t         m_lastId = 0;          // +0x14
};

/** Name of the class of a message, never null. @ 0x82238600 */
const char* GetNetMessageName(uint32_t id);
