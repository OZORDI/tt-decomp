/**
 * sn_session_manager.cpp — the sessions of the game and the gamers of other consoles
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/sn_session_manager.hpp"

#include <new>

extern "C" void rage_DebugLog(const char* format, ...);   // debug output, empty in the shipped game

namespace rage {

/** snSessionManager::~snSessionManager [vtable slot 0] @ 0x823EC0D8 | size: 0x70 */
snSessionManager::~snSessionManager() { Shutdown(); }

/** snSessionManager::Init @ 0x823EC148 | size: 0x190 */
void snSessionManager::Init(rageAllocator* allocator, uint16_t port) {
    constexpr int kMaxRemoteGamers = 32;
    rage_DebugLog("Initializing session manager");
    if (m_isInitialized) {
        return;
    }
    m_pAllocator = allocator;
    m_connections.Init(this, port);
    m_pSessions = new snSession[kSessionCount];
    m_sessionCount = kSessionCount;
    for (int i = 0; i < m_sessionCount; ++i) {
        m_pSessions[i].Init(m_pAllocator, this);
    }
    m_pRecordPool = new atPoolBase(sizeof(snGamerRecord), kMaxRemoteGamers);
    m_isInitialized = 1;
}

/** snSessionManager::Shutdown @ 0x823EC378 | size: 0xC0 */
void snSessionManager::Shutdown() {
    if (!m_isInitialized) {
        return;
    }
    rage_DebugLog("Shutting down session manager");
    delete[] m_pSessions;   // the original keeps the pointer
    m_sessionCount = 0;
    m_connections.Shutdown();
    m_gamers.Clear();
    delete m_pRecordPool;
    m_pRecordPool = nullptr;
    m_pAllocator = nullptr;
    m_isInitialized = 0;
}

/** snSessionManager::FindGamer @ 0x823EC438 | size: 0x48 */
snGamer* snSessionManager::FindGamer(const netGamerId& id) const {
    const snGamerRecord* record = m_gamers.Find(id);
    return record != nullptr ? record->m_pGamer : nullptr;
}

/** snSessionManager::CreateRemoteGamer @ 0x823EC480 | size: 0x158 */
snGamer* snSessionManager::CreateRemoteGamer(const netGamerId& id, const char* name,
                                             const rlPeerAddress& address, const netBitBuffer* data) {
    rage_DebugLog("Creating remote gamer:%s...", name);
    if (FindGamer(id) != nullptr) {
        rage_DebugLog("Gamer:%s already exists", name);
        return nullptr;
    }
    snGamer* gamer = NewGamer(id, name, address, data);
    if (gamer == nullptr) {
        rage_DebugLog("Error allocating gamer for:%s", name);
        return nullptr;
    }
    gamer->m_pManager = this;
    if (!m_pRecordPool->HasFree()) {
        rage_DebugLog("Error allocating gamer record");
        DeleteGamer(gamer);
        return nullptr;
    }
    m_gamers.Insert(id, new (m_pRecordPool->Allocate()) snGamerRecord(gamer));
    return gamer;
}

void snSessionManager::RemoveGamer(snGamer* gamer) {
    snGamerRecord* record = m_gamers.Find(gamer->GetId());
    if (record != nullptr) {
        m_gamers.Remove(record);
        m_pRecordPool->Free(record);
    }
    DeleteGamer(gamer);
}

} // namespace rage
