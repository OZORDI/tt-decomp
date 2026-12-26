/**
 * sn_gamer_data.hpp — what the consoles tell each other about a gamer that joins a session
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>
#include <cstring>

#include "game/network/net_io_bit_buffer.hpp"
#include "rage/network/rl_gamer_id.hpp"
#include "rage/network/rl_session.hpp"

namespace rage {

/** Up to 64 bytes that the game adds to a request. The name is ours. Size 0x68 */
class snGamerData : public datBitBuffer {
public:
    static constexpr int kMaxBits = 0x200;

    snGamerData();                               // @ 0x823B3FD8
    snGamerData(const snGamerData& other);       // @ 0x823EC008
    snGamerData& operator=(const snGamerData& other);   // @ 0x823A9B98
    ~snGamerData() { Clear(); }

    /** Copies the bits of a buffer, which can be null. Inlined in the original. */
    void Set(const datBitBuffer* data);

private:
    uint8_t m_storage[kMaxBits / 8];             // +0x28
};

/** A gamer that joins, size 0xB0 */
struct snJoinInfo {
    /** `data` can be null. @ 0x823DD328 */
    void Set(const netGamerId& gamerId, uint64_t nonce, const rlPeerDescriptor& address, int32_t slotType,
             const datBitBuffer* data);
    bool Read(datBitBuffer& buffer);             // @ 0x823DD258, leaves the data out

    netGamerId    m_gamerId;       // +0x00
    uint64_t      m_nonce = 0;     // +0x18  that of the session
    rlPeerDescriptor m_address;       // +0x20
    int32_t       m_slotType = rlSession::kInvalidSlot;   // +0x44
    snGamerData   m_data;          // +0x48
};   // constructor @ 0x823E72A8

/** Leaves the data out. */
bool AppendJoinInfo(datBitBuffer& buffer, const snJoinInfo& info);   // @ 0x823E91F0

/** Answer of the host, size 0x90 */
struct snJoinReply {
    bool Write(datBitBuffer& buffer) const;      // @ 0x823EFB78
    bool Read(datBitBuffer& buffer);             // @ 0x823EFC50

    netGamerId  m_gamerId;           // +0x00
    uint64_t    m_nonce = 0;         // +0x18
    bool        m_isAccepted = false;   // +0x20
    snGamerData m_data;              // +0x24
    int32_t     m_slotType = rlSession::kInvalidSlot;     // +0x8C  only if accepted
};   // constructor @ 0x823DD440, assignment @ 0x823E0500

/** Writes the length in the header again after each value, as all functions of the messages. */
bool AppendGamerId(datBitBuffer& buffer, const netGamerId& id);   // @ 0x823F3E78
bool ReadGamerId(datBitBuffer& buffer, netGamerId& id);           // @ 0x823F3EE8

bool AppendGamerData(datBitBuffer& buffer, const snGamerData& data);   // @ 0x823E92A8
bool ReadGamerData(datBitBuffer& buffer, snGamerData& data);           // @ 0x823E9348

bool AppendConfig(datBitBuffer& buffer, const rlSession::Config& config);   // @ 0x823F3C88
bool ReadConfig(datBitBuffer& buffer, rlSession::Config& config);           // @ 0x823F3D80

} // namespace rage
