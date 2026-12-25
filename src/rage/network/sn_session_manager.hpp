/**
 * sn_session_manager.hpp — the sessions of the game and the gamers of other consoles
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/at_pool.hpp"
#include "rage/network/sn_connection_manager.hpp"
#include "rage/network/sn_gamer.hpp"
#include "rage/network/sn_session.hpp"

namespace rage {

/** A gamer of another console that is in at least one session, size 0x30. The name is ours. */
struct snGamerRecord {
    explicit snGamerRecord(snGamer* gamer) : m_pGamer(gamer) {}

    snGamer* m_pGamer;                              // +0x00
    MapLink<snGamerRecord, netGamerId> m_idLink;    // +0x08  the key at +0x18
};

/** rage::snSessionManager, vtable @ 0x82073E50, size 0x2E4 */
class snSessionManager {
public:
    static constexpr int kSessionCount = 2;

    virtual ~snSessionManager() { Shutdown(); }     // [0] @ 0x823EC0D8, inlined in the destructors of derived classes

    /** The sessions get their memory from the allocator. @ 0x823EC148 */
    void Init(sysMemAllocator* allocator, uint16_t port);
    void Shutdown();                                // @ 0x823EC378

    /** For every frame. Inlined in pongLiveManager::Update. */
    void Update(int time) {
        m_connections.UpdateAndSend();
        for (int i = 0; i < m_sessionCount; ++i) {
            m_pSessions[i].Update(time);
        }
    }

    snSession& GetSession(int index) { return m_pSessions[index]; }
    /** Null when there is no such session. Inlined in the original. */
    snSession* FindSession(int index) const {
        return index >= 0 && index < m_sessionCount ? &m_pSessions[index] : nullptr;
    }
    snConnectionManager& GetConnections() { return m_connections; }

    /** Null if there is no such gamer. @ 0x823EC438 */
    snGamer* FindGamer(const netGamerId& id) const;
    /** Null on failure. @ 0x823EC480 */
    snGamer* CreateRemoteGamer(const netGamerId& id, const char* name, const rlPeerDescriptor& address,
                               const netBitBuffer* data);
    void RemoveGamer(snGamer* gamer);               // inlined in 0x823ED098

protected:
    /** The game makes and deletes the gamers, which are of a class of its own. */
    virtual snGamer* NewGamer(const netGamerId& id, const char* name, const rlPeerDescriptor& address,
                              const netBitBuffer* data) = 0;   // [1]
    virtual void DeleteGamer(snGamer* gamer) = 0;              // [2]

private:
    using GamerMap = IntrusiveMap<snGamerRecord, netGamerId, &snGamerRecord::m_idLink>;

    snSession* m_pSessions = nullptr;               // +0x004
    int32_t m_sessionCount = 0;                     // +0x008
    snConnectionManager m_connections;              // +0x00C
    atPoolBase* m_pRecordPool = nullptr;            // +0x2CC
    GamerMap m_gamers;                              // +0x2D0
    sysMemAllocator* m_pAllocator = nullptr;          // +0x2DC
    uint8_t m_isInitialized : 1 = 0;                // +0x2E0  bit 7
};

} // namespace rage
