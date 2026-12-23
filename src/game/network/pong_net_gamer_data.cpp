/**
 * pong_net_gamer_data.cpp — the data that a gamer shows to the others
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_gamer_data.hpp"

#include "game/network/net_io_bit_buffer.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"

bool xam_F238_g(void* members, const void* name);   // @ 0x8236F238, looks for a name in a list

namespace pongnet {

namespace {

constexpr int kData = 0xA5C;
constexpr int kMaxSessionGamers = 32;

/** Marks the data as changed if the gamer takes part in a session. */
void MarkChanged(void* gamer) {
    constexpr int kIndex = 0x24;          // -1 for a gamer who is not signed in; a conclusion from the use
    constexpr int kIsShared = 0x1C7;
    constexpr int kChanges = 0x1C8;
    if (Field<int32_t>(gamer, kIndex) >= 0 && Field<uint8_t>(gamer, kIsShared) != 0) {
        Field<uint32_t>(gamer, kChanges) |= 1u;
    }
}

} // namespace

int32_t GetGamerValue(void* gamer, const netGamerValue& value) {
    auto& data = Field<rage::netBitBuffer>(gamer, kData);
    const int32_t readBit = data.m_readBit;
    data.m_readBit = value.m_bit;
    int32_t result = 0;
    data.ReadS32(&result, value.m_bitCount);
    data.m_readBit = readBit;
    return result;
}

void SetGamerValue(void* gamer, const netGamerValue& value, int32_t newValue) {
    auto& data = Field<rage::netBitBuffer>(gamer, kData);
    const int32_t writeBit = data.m_writeBit;
    data.m_writeBit = value.m_bit;
    data.WriteSigned(newValue, value.m_bitCount);
    data.m_writeBit = writeBit;
    MarkChanged(gamer);
}

/** GetSpectatorCount @ 0x823B4C30 | size: 0x54 */
int GetSpectatorCount(void* gamer) {
    return GetGamerValue(gamer, kSpectatorCount);
}

/** ClearSpectatorCount @ 0x823B4BA0 | size: 0x90 */
void ClearSpectatorCount(void* gamer) {
    auto& data = Field<rage::netBitBuffer>(gamer, kData);
    const int32_t writeBit = data.m_writeBit;
    data.m_writeBit = kSpectatorCount.m_bit;
    if (data.WriteUnsigned(0, 1)) {   // the sign
        data.WriteUnsigned(0, kSpectatorCount.m_bitCount - 1);
    }
    data.m_writeBit = writeBit;
    MarkChanged(gamer);
}

/** RemoveOneSpectator @ 0x8239B358 | size: 0xC4 */
void RemoveOneSpectator() {
    void* gamer = GetLocalGamer();
    SetGamerValue(gamer, kSpectatorCount, GetSpectatorCount(gamer) - 1);
}

// ── Gamers of the sessions ──────────────────────────────────────────────────

/** GetSessionGamer @ 0x823AD430 | size: 0x64 */
void* GetSessionGamer(int session, int index) {
    constexpr int kGamers = 0x1DBC0, kSessionStride = 0x94;
    if (static_cast<uint32_t>(index) >= kMaxSessionGamers) {
        return nullptr;
    }
    return Pointer(GetSessionManager(),
                   kGamers + session * kSessionStride + index * static_cast<int>(sizeof(uint32_t)));
}

/** FindSessionGamer @ 0x823AD498 | size: 0x8C */
void* FindSessionGamer(int session, int connection) {
    for (int i = 0; i < kMaxSessionGamers; ++i) {
        void* gamer = GetSessionGamer(session, i);
        if (gamer != nullptr && FindGamerConnection(gamer) == connection) {
            return gamer;
        }
    }
    return nullptr;
}

void* FindGamerWithConnection(int connection) {
    void* gamer = FindSessionGamer(1, connection);
    return gamer != nullptr ? gamer : FindSessionGamer(0, connection);
}

void* GetOpponentGamer() {
    constexpr int kOpponentIndex = 0x1F4B4;
    return GetSessionGamer(0, Field<int32_t>(GetSessionManager(), kOpponentIndex));
}

bool IsMatchSessionMember(void* gamer) {
    constexpr int kMembers = 0xE8;   // in a session
    constexpr int kName = 0x60;      // in a gamer
    // The original reads near address 0 without a session.
    void* session = GetSession(0);
    return session != nullptr &&
           xam_F238_g(&Field<uint8_t>(session, kMembers), &Field<uint8_t>(gamer, kName));
}

} // namespace pongnet
