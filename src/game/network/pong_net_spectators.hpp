/**
 * pong_net_spectators.hpp — the spectators that a client sends the match to
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A player sends the match to up to four spectators and each of them to two more.
 */
#pragma once

#include <cstdint>

#include "game/network/pong_net_connections.hpp"

class Gamer;

namespace pongnet {

/** Connection to a gamer, kNoConnection if there is no gamer. Inlined in the original. */
inline int GetGamerConnection(Gamer* gamer) {
    return gamer != nullptr ? FindGamerConnection(gamer) : kNoConnection;
}

/** Part of SinglesNetworkClient (4 spectators) and SpectatorNetworkClient (2). */
template <int MaxSpectators>
class NetSpectators {
public:
    static constexpr int kMaxSpectators = MaxSpectators;
    static constexpr int kNotFound = -1;

    struct Entry {
        Gamer* m_pGamer = nullptr;       // +0x00
        bool  m_hasMatchData = false;    // +0x04  gets the messages of the match
    };

    int  Find(int connection) const;     // 4: @ 0x82397038, 2: @ 0x823CCF88
    /** Whether a spectator is connected and has the match data. Inlined in the original. */
    bool IsReady(int index) const;
    /** Connection to a spectator, kNoConnection unless it has the match data. Inlined in the original. */
    int  GetReadyConnection(int index) const;
    /** The last entry takes the place of the removed one. False if there is none. 4: @ 0x823970A8, 2: @ 0x823CCFF8 */
    bool Remove(int connection);
    /** Does nothing without a connection to the gamer. Inlined in the original. */
    void Add(Gamer* gamer);
    /** Sends to the spectators that have the match data. The original has a copy for every message class. */
    void SendToReady(PongNetMessage& message, int flags) const;

    Entry   m_entries[MaxSpectators];    // +0x00
    int32_t m_count = 0;                 // behind the entries
};

template <int MaxSpectators>
int NetSpectators<MaxSpectators>::Find(int connection) const {
    for (int i = 0; i < m_count; ++i) {
        if (GetGamerConnection(m_entries[i].m_pGamer) == connection) {
            return i;
        }
    }
    return kNotFound;
}

template <int MaxSpectators>
bool NetSpectators<MaxSpectators>::IsReady(int index) const {
    return GetReadyConnection(index) != kNoConnection;
}

template <int MaxSpectators>
int NetSpectators<MaxSpectators>::GetReadyConnection(int index) const {
    const int connection = GetGamerConnection(m_entries[index].m_pGamer);
    if (connection == kNoConnection) {
        return kNoConnection;
    }
    const int found = Find(connection);
    return found >= 0 && m_entries[found].m_hasMatchData ? connection : kNoConnection;
}

template <int MaxSpectators>
bool NetSpectators<MaxSpectators>::Remove(int connection) {
    const int index = connection != kNoConnection ? Find(connection) : kNotFound;
    if (index < 0) {
        return false;
    }
    m_entries[index] = {};
    --m_count;
    m_entries[index] = m_entries[m_count];
    return true;
}

template <int MaxSpectators>
void NetSpectators<MaxSpectators>::Add(Gamer* gamer) {
    const int connection = FindGamerConnection(gamer);
    if (connection != kNoConnection && Find(connection) < 0) {
        m_entries[m_count++] = Entry{gamer, false};
    }
}

template <int MaxSpectators>
void NetSpectators<MaxSpectators>::SendToReady(PongNetMessage& message, int flags) const {
    for (int i = 0; i < m_count; ++i) {
        const int connection = GetReadyConnection(i);
        if (connection != kNoConnection) {
            SendMessage(connection, message, flags);
        }
    }
}

} // namespace pongnet
