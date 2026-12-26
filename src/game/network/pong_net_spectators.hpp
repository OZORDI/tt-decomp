/**
 * pong_net_spectators.hpp — the spectators that a client sends the match to
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A player sends the match to up to four spectators and each of them to two more.
 */
#pragma once

#include <cstdint>
#include <cstring>

#include "game/network/pong_net_connections.hpp"

class Gamer;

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
    /** Whether this is the connection to a spectator that has the match data. Inlined in the original. */
    bool IsReady(int connection) const;
    /** The last entry takes the place of the removed one. False if there is none. 4: @ 0x823970A8, 2: @ 0x823CCFF8 */
    bool Remove(int connection);
    /** Does nothing without a connection to the gamer. Inlined in the original. */
    void Add(Gamer* gamer);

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
bool NetSpectators<MaxSpectators>::IsReady(int connection) const {
    if (connection == kNoConnection) {
        return false;
    }
    const int found = Find(connection);
    return found >= 0 && m_entries[found].m_hasMatchData;
}

template <int MaxSpectators>
bool NetSpectators<MaxSpectators>::Remove(int connection) {
    const int index = connection != kNoConnection ? Find(connection) : kNotFound;
    if (index < 0) {
        return false;
    }
    m_entries[index].m_pGamer = nullptr;
    m_entries[index].m_hasMatchData = false;
    --m_count;
    std::memcpy(&m_entries[index], &m_entries[m_count], sizeof(Entry));   // whole, with the bytes behind the flag
    return true;
}

template <int MaxSpectators>
void NetSpectators<MaxSpectators>::Add(Gamer* gamer) {
    const int connection = FindGamerConnection(gamer);
    if (connection != kNoConnection && Find(connection) < 0) {
        m_entries[m_count++] = Entry{gamer, false};
    }
}
